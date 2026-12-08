# OW32DK architecture and rules

## One module, two worlds

The kernel calls a physical device driver through 16-bit interfaces: the device header, the strategy routine and its
request packets. An OW32DK driver keeps that boundary in 16-bit code and does its work in a flat 32-bit core. It is
linked as one LX physical device driver (`wlink format os2 lx phys`, `option mixed1632`) with three objects:

| Object | Content |
|---|---|
| 1: 16-bit data (`DGROUP`) | the device header at offset 0, the 16-bit data, the call record, state shared with the core |
| 2: 16-bit code (`_TEXT`) | the strategy entry, the request handling, DevHelp calls, `CALL32` |
| 3: 32-bit code (`_TEXT32`) | the core (C, with its constants) and the 32-bit half of the thunk |
| 4: 32-bit data (`C32_GROUP`) | the writable globals of the core, if it has any |

The 32-bit code object stays in memory after initialization (shown on the VM: the first request after boot runs it).

A file system (`samples\ifs`) is built the same way: its `FS_*` entry points are the 16-bit boundary.

## CALL32

```text
unsigned long far pascal CALL32(unsigned short op, void far *pcall);
```

Run only in ring 0. It:

1. saves the registers and takes `pcall` and `op` from its frame (the frame has `push ebp` = 4 bytes: bp+0 saved EBP,
   bp+4 far return address, bp+8 `pcall`, bp+12 `op`);
2. far-jumps into the kernel's flat code segment through `Dos32FlatCS` (DOSCALLS ordinal 369);
3. loads `Dos32FlatDS` (370) into DS and ES, **then** calls `KernThunkStackTo32` (KEE 41): the stack is now flat;
4. converts `pcall` with `KernSelToFlat` (KEE 66), **copies the 32-byte record onto its stack** and calls
   `core_dispatch(op, copy)` (see "Several requests at once"). What the core writes into the record is not seen by
   the 16-bit side: results go back through the return value or through pointers in the record;
5. calls `KernThunkStackTo16` (KEE 40), far-jumps back, and returns the result in DX:AX.

## Rules

Each of these cost a trap or a hang, or was found before one.

1. **Never enter the core at initialization time.** The `INIT` request of a device driver (and `FS_INIT` of a file
   system) runs in ring 3; the flat code segment cannot be entered there.
2. **Use `Dos32FlatCS` for the far jump.** A 16:32 far pointer that the loader fixes up to the 32-bit object does not
   give a usable code selector.
3. **DS must be flat before `KernThunkStackTo32`.** The kernel's thunk code addresses memory through DS.
4. **Turn far pointers into 16:16 values with a FAR cast.** `*(unsigned long __far *)&(request->data)`. A near cast
   silently drops the segment and reads through DS; the first test run trapped on exactly this. Use `OW32_FP`.
5. **Build the core with `wcc386 -zc -nd=C32`.** `-zc` puts the constants into the code segment. `-nd=C32` gives the
   core's writable data (initialized and zeroed globals) a group of its own, so the linker makes it a separate 32-bit
   data object: it stays in memory after initialization, keeps its initial values and is not limited to 64 KB (tested
   with 80 KB). Without `-nd` the 32-bit data lands in the 16-bit data object behind the end-of-resident marker, and
   the kernel would discard it. Check the map: the core's data must be in `C32_GROUP`, in an object of its own.
6. **Keep the call record in the data segment,** not on the stack (the 16-bit code is built with `-zu`, SS != DS).
7. **The stack of the core is small** (the thunk stack): no large local arrays, no deep recursion.
8. **Link order:** the object with the device header first, so the header is at offset 0 of the first object; the
   object with the end markers last, with the data marker in a segment of its own.
9. KEE imports have a leading underscore for the C side (`_KernCopyOut`) and none for assembler
   (`KernThunkStackTo32`).
10. **A driver that uses `CALL32I` runs `OW32_INTERRUPT_SETUP()` first,** in `core_dispatch` (so through `CALL32`, at
    task time), before it arms the timer or interrupt handler. Without it `CALL32I` does nothing and returns 0. A
    hardware interrupt that is not claimed for that reason may repeat for ever.

## Several requests at once

**Do not assume that a driver handles one request at a time.** What the probes of the character device sample
(`smptest.exe`) showed, on a VM with one processor and on a computer with four logical processors:

| Question | Observed |
|---|---|
| Which processors run the driver? | all four |
| Were two requests ever running inside it at the same instant (no waiting involved)? | no: at most one, in about 110,000 calls made by 8 threads |
| While a request **waits** inside the driver, can another one enter? | **yes**: with 8 threads, others entered during 1103 of 1256 waits, and 8 were waiting at once |

The second row is what was observed with these character device requests on these systems. It is not a documented
guarantee, and it says nothing about interrupt handlers or other kinds of drivers. The third row is certain: anything
that can wait lets other requests in. That includes mutexes, `ProcBlock`, and presumably memory allocation and copying
to or from pageable user memory (those two were not tested for it).

Before 0.19, all requests shared one call record in the 16-bit data segment, and the core got a pointer to it. After a
wait the record could hold another request's arguments: in the probe, 1100 of 1256 requests saw theirs change.

- **The call record is safe now:** `CALL32` gives each call its own copy before anything can wait. Fill the record
  and call `CALL32` directly, with nothing in between that can wait.
- **Everything else that is shared is the driver's job:** static buffers and variables in both halves. Use the
  stack (it is small), a mutex, or one buffer per request.
- **A buffer per request does not protect data that requests share on a disk or device.** Two requests read the same
  disk block, each into its own buffer; each changes a different entry in it; each writes the whole block back. The
  second write undoes the first change, although no memory was shared. Hold a lock (a mutex) over the whole read,
  change and write, including the time spent waiting, and have every path that changes that data take the same lock.
  Seen in our exFAT file system (16-bit code, which waits for the disk in the same way): threads creating and replacing
  files in one folder lost each other's folder entries, so disk space was never freed. Each file still read back
  correctly, so only a check of the whole disk showed it.
- **One-time setup:** mark it as started before the first thing that can wait, or allocate into local variables and
  publish only if no other request has done so meanwhile (the RAM disk sample).
- **`PhysToVirt`:** its result is temporary. Nothing may wait between the call and the use of the address, so do any
  allocation in an earlier `CALL32` (the character device sample).
- A mutex held across a wait kept other requests out correctly, with 8 requests competing for it. A spinlock must
  never be held across a wait. The spinlock was never contended in these tests.

## CALL16: from the core down to 16-bit code

DevHelp services (and other 16-bit kernel interfaces) can only be called from 16-bit code. A driver that links
`kit\down.asm` gets:

```text
core (32 bit):   unsigned long ow32_call16(unsigned long op, unsigned long arg);
driver (16 bit): unsigned long __cdecl ow32_down(unsigned short op, unsigned long arg);
```

`ow32_call16` saves the registers on the flat stack, calls `KernThunkStackTo16` (the same stack, now through its 16-bit
alias), far-jumps into 16-bit code, loads the driver's data segment and calls `ow32_down`. The result is moved to ESI,
which the thunk routines leave alone; a far jump through `Dos32FlatCS` goes back, DS and ES are loaded with
`Dos32FlatDS` **before** `KernThunkStackTo32`, and the registers are restored.

- Call it only from the core, while it runs inside `CALL32`.
- `ow32_down` runs with SS != DS on the thunk stack: keep it small and build it with `-zu`.
- Pointers cross as 16:16 values that the 16-bit side already knows (for example a field of the call record or of the
  driver's data). For anything in the driver's data segment, `kit\ow32seg.h` computes it from a flat address.
- Tested only with DevHelp `VirtToLin`. A DevHelp that blocks, and any call at interrupt time, is untested.

## Interrupt time: CALL32I

A driver that links `kit\intr.asm` can call from a 16-bit interrupt-time handler into the core:

```text
16-bit handler:  CALL32I(op);            (far pascal)
core (32 bit):   unsigned long core_interrupt(unsigned long op);
core, once:      OW32_INTERRUPT_STACK;
core, first:     OW32_INTERRUPT_SETUP();    (inside core_dispatch, before the handler is armed)
```

### Which stack selector (new in 0.21)

Up to 0.20 `CALL32I` loaded `Dos32FlatDS` into SS. **That traps while the system is starting** (trap 000D, error
code 0160, in `intr.asm` on `mov ss`). Reading the descriptor table from a driver showed why:

| Selector (kernel 14.204 SMP) | when TCP/IP bound, during system start | after the start |
|---|---|---|
| `Dos32FlatDS` (0160h) | data, flat, **privilege level 3** | data, flat, privilege level 0 |
| SS during a `CALL32` call (1550h there) | data, flat, privilege level 0 | the same |

The processor accepts only a selector of its own privilege level in SS. Loading `Dos32FlatDS` into DS and ES works
at both times. The earlier samples armed their handlers only when a program asked, long after the start, so they never
met it; a network or disk driver is called while the system starts.

So the core saves the selector that `KernThunkStackTo32` gave a `CALL32` call (`OW32_INTERRUPT_SETUP`), and
`CALL32I` loads that one. It is saved on one processor and used on any, which assumes that all processors use the same
selector. `samples\pdd\test\sscheck.exe` checks this with task-time calls only; run it on a new kind of computer or
kernel before arming anything. On 2026-12-01 it passed on one virtual processor and on a computer with four logical
processors (1550h on all of them).

At interrupt time the processor is not on a program's kernel stack, so `CALL32I` does **not** use
`KernThunkStackTo32`. It disables interrupts, enters the flat code segment, takes the stack lock, remembers SS:ESP,
switches to the core's
private flat stack (`mov ss` then `mov esp`, which the processor keeps together), calls `core_interrupt`, switches
back to exactly the same SS:ESP, returns to 16-bit code and restores the flags. The selector it loads into SS is the one
described above.

- `core_interrupt` runs with interrupts off on a 4 KB stack: keep it short, never block, no `KernVMAlloc`, no mutex,
  no `CALL32` or `ow32_call16`.
- The handler itself saves and restores all registers (`pushad`, DS, ES, FS, GS) and loads its data segment.
- **One private stack, guarded by a lock.** Disabling interrupts keeps calls on the same processor away; the lock
  keeps other processors away (a processor that finds it taken spins). So `core_interrupt` runs on one processor at a
  time. `ow32_istack_waits` counts the calls that had to spin. Do not use `CALL32I` while holding a spinlock that
  `core_interrupt` also takes.
- Arm handlers from a running request, not at boot, while developing: a trap then needs only a reset.
- Tested with a DevHelp timer handler (`SetTimer`, function 1Dh), also on a computer with four logical processors,
  and with a hardware interrupt on the VM (see "Hardware interrupts"). Shared lines are untested.

**What several processors showed** (`smptest.exe`, stage 7, computer with four logical processors): 8 threads used
`CALL32I` at task time, on all four processors, about 365,000 times in 10 seconds, one call after another, while the
timer handler used it too. All 317 timer calls ran on one processor (APIC id 0), and **no call ever found the stack
taken**. With the task-time calls filling nearly all of the time, many meetings would be expected if the timer could
run while another processor was inside the driver; so it looks as if the system kept them apart. That is an
observation about this driver and this computer, not a guarantee, and a hardware interrupt was not tried there. It
also means that **the spinning path of the lock has never run.**

## Waiting for something and telling a program

`samples\notify` shows both usual ways; its README has the details.

- **Wait in the driver** with `ProcBlock` and wake with `ProcRun` (allowed at interrupt time). Check the condition with
  interrupts off, wait in a loop, check again after every wake-up, return at once when the wait is interrupted, and
  give each wait a time limit, because interrupts off does not hold back another processor.
- **Post a semaphore** from a context hook (`AllocateCtxHook` at `INIT`, `ArmCtxHook` in the interrupt handler):
  `PostEventSem` is not allowed at interrupt time. The hook handler is called far.
- These calls are made from 16-bit code. The core only keeps the data: with `CALL32I` at interrupt time and `CALL32`
  at task time.
- While one read waits, other requests enter the driver ("Several requests at once").

## Block device drivers

`samples\ramdisk` shows the block device form (OS/2 Physical Device Driver Reference):

- The header has bit 15 clear and holds the number of units instead of a name. The sample uses attributes `2180h`:
  the BPB decides the media (bit 13) and the header has a capability strip (level 3).
- `INIT` returns the number of units and a far pointer to an array of near pointers to their BPBs; its packet gives
  the drive number of the first unit. The BPB array and BPB must stay valid after startup.
- Read and write give a physical address, a sector number and a sector count. Map it with `PhysToVirt`
  (`kit\physvirt.asm`) in windows below 64 KB (the sample uses 32 KB).
- The file system asks for the device parameters with the generic IOCtl, category `08h`, function `63h`. Its data
  pointer is used directly in 16-bit code (the sample makes no `VerifyAccess` call).
- A device's own generic IOCtl category (here `A6h`) reaches the driver through a DASD handle of its drive.
- Allocate large memory on the first request: `INIT` runs in ring 3.

## PCI and device registers

- **Configuration space:** `kit\ow32pci.h` reads it from the core with configuration mechanism #1 (ports `0xCF8` and
  `0xCFC`). Do each access while holding a spinlock (interrupts off); the previous address value is restored. Other
  drivers do not use your lock, so on several processors an access could still collide with theirs.
  `ow32_pci_write32` writes it (the PCI sample uses it to turn bus mastering on and off): status bits are cleared by
  writing ONEs, so write the status half of the command dword as ZEROs. Do not size BARs by writing them in a running
  system.
- **Device registers:** `KernVMAlloc(size, OW32_VMA_PHYS, &lin, &physVar, 0)` maps the physical address in
  `physVar` (page aligned; add the offset inside the page yourself). Access them through a `volatile` pointer. Free the
  mapping with `KernVMFree`. It may block: task time only.
- **Memory BARs:** bit 0 clear; bits 1 and 2 = `10b` means a 64-bit BAR, whose upper half is in the next one.
- **Reading is not always harmless:** some device registers change state when read. The sample reads only fixed
  capability and version registers, so it can look at devices that other drivers are using.
- **Bus mastering and DMA** (`samples\pcidma`): `KernVMAlloc(size, OW32_VMA_FIXED | OW32_VMA_CONTIG, &lin, &phys, 0)`
  gives a resident contiguous block and its physical address, which is what the device needs. Set bit 2 of the PCI
  command register to let the device master the bus. Hand a descriptor to the device by writing the other fields
  first and the OWN bit last, and use `volatile` accesses.
- **A network adapter on rings** (`samples\pcnet`): register the interrupt handler (`SetIRQ`) before the card is allowed to interrupt, because a level triggered line that nobody acknowledges is never released. The handler asks the core to acknowledge the card, does the end of interrupt, and only then indicates frames to the protocol; a second interrupt can arrive during the indication, so the indication loop runs once at a time and a slow timer collects what it left.
- **Registers behind an index port** (RAP and RDP of the sample's card): a task-time access and an interrupt can
  interleave, so an interrupt handler saves and restores the index. A bit such as the interrupt enable of CSR0 is
  part of every write to that register: leaving it out turns the interrupt off.
- **A shared PCI interrupt:** `SetIRQ` with the shared flag, level triggered, so the handler must say "not mine" when
  its device has nothing pending, and must clear the device's flags or the line stays asserted. Follow the order
  in "Interrupt time": the core saves the stack selector, then the handler is registered, then the device may interrupt.
- Tested on one virtual PCI device (the PCnet card of VirtualBox) on one processor. Real PCI hardware, memory-mapped
  registers that are written, and several processors are untested.

## Hardware interrupts

`samples\serial` shows a device interrupt (OS/2 Physical Device Driver Reference):

- `SetIRQ` (1Bh: AX handler offset, BX IRQ, DH shared flag) from task time, **before** the device is allowed to
  interrupt; `UnSetIRQ` (1Ch: BX) after the device is quiet.
- The handler is a 16-bit far routine. It saves the registers, calls `CALL32I`, and returns with carry **clear** when
  the interrupt was its device's, after `EOI` (31h: AL IRQ), or with carry **set** when it was not.
- In `core_interrupt`, work while the device reports something pending, but never loop for ever: give up (and switch the
  device's interrupts off) after many passes in a row that make no progress. A plain limit on the number of events is
  wrong: a fast or emulated device can legitimately keep going.
- Everything the handler and the task-time code share needs protection; on one processor a spinlock at task time is
  enough because the handler runs with interrupts off.
- Tested with one non-shared ISA interrupt on a one-processor VM. Shared interrupts, level-triggered PCI interrupts,
  `RegisterStackUsage`, and several processors are untested.

## Driver-to-driver calls (IDC)

`samples\idc` shows both sides (OS/2 Physical Device Driver Reference):

- The provider sets header attribute bit 14 and puts the offset of its IDC entry in the header.
- The client calls DevHelp `AttachDD` (2Ah: BX offset of the provider's device name, DI offset of a 12-byte table;
  carry if not found or no IDC entry). The table holds the entry's offset and code selector and the provider's data
  selector (offsets 6, 8, 10). Attach on first use, then the order of loading does not matter.
- The calling convention is the drivers' own (the sample's is in `samples\idc\idc.h`). The caller must load DS with
  the provider's data selector, and the entry must keep the registers it promises to keep.
- A 32-bit core can reach another driver's core through `ow32_call16` and an IDC call; the second `CALL32` runs nested
  inside the first. That worked on the VM.

## USB client drivers

`samples\usb` is a class driver of the OS/2 USB system. It is inter-device-driver communication in both directions:
the driver calls `USBD$`, and `USBD$` calls the driver's IDC entry. The calling convention and the structure packing
are in the sample's README. Points for the 32-bit core:

- The callbacks run in the USB system's context. The sample does not enter the core from them: it stores the data in
  the 16-bit data segment, and the core reads it later, in an IOCtl. Entering the core from a callback is untried.
- Registration needs ring 0, so it is done at "initialization complete" (strategy command 1Fh, requested with bit 4
  of the capability bits in a level 3 header), not in `INIT`.

## Memory and locks

The core calls the kernel's 32-bit services (KEE) directly; `kit\ow32dk.h` declares them and the link imports them
from `KEE` by ordinal: `KernVMAlloc` 60, `KernVMFree` 61, `KernAllocSpinLock` 10, `KernAcquireSpinLock` 12,
`KernReleaseSpinLock` 13, `KernAllocMutexLock` 20, `KernRequestExclusiveMutex` 25, `KernReleaseExclusiveMutex` 26.

- **Set them up on the first request,** not at `INIT` (ring 3). The sample marks the setup as started first (see "Several requests at once");
  so two first requests cannot race; a driver whose calls can run in parallel needs its own guard.
- `KernVMAlloc(size, OW32_VMA_FIXED, &lin, &phys, 0)` returns resident memory; 1 MB was tested. It may block, so call it
  only in task time.
- A spinlock must be held only briefly, and nothing that can block may run while it is held. A mutex may block: task
  time only.
- Free functions for locks exist but do nothing on this kernel family (according to the public-domain `kee.h`), so the
  kit does not declare them. The sample keeps its block and locks for as long as the driver is loaded.

## Talking to user memory

| Request | What the packet gives | How the sample reaches it |
|---|---|---|
| generic IOCtl | 16:16 virtual addresses | `KernSelToFlat` in the core, then `KernCopyIn` / `KernCopyOut` |
| read, write | the **physical** address of the buffer | `PhysToVirt` in 16-bit code (`devhlp.asm`), then `KernSelToFlat` in the core; the address is valid until the strategy routine returns or the driver blocks |

## File systems: the 32-bit entry points

On ArcaOS (kernel 14.204) a 16-bit file system gets only 32-bit file offsets: `DosSetFilePtrL` reaches it through the
old 32-bit `FS_CHGFILEPTR`, and the upper bits are lost. A file system that exports `FS32_ATTRIBUTE` (the same value
as `FS_ATTRIBUTE`) is called through the `FS32_*` entries instead, directly in the 32-bit code, with flat pointers and
64-bit offsets; no thunk is involved. It must then also provide `FS32_READ` and `FS32_WRITE`: if they are missing the
kernel jumps to address 0 and the system traps. The cache entries (`FS32_READFILEATCACHE`, `FS32_RETURNFILECACHE`) are
not required.

- The `FS32_*` entries use the system linkage (arguments on the stack, the caller removes them): in C use cdecl
  (`-ecc`) and export `FS32_X=_FS32_X`.
- Offsets in the packed kernel part of the open file (`sffsi`), confirmed on the VM: 18 `sfi_size` (32 bit, clamp it
  to 4 GB - 1), 22 `sfi_position` (clamp), 42 and 46 `sfi_sizel` (64 bit), 50 and 54 `sfi_positionl`.
- `FS_FINDFIRST` fills the same records as 16-bit file systems (levels 1, 2, 11, 12). When the kernel passes the flag
  `FIND_POSITION`, every record starts with a 4-byte position; without it the name shifts by four bytes.
- **Check the buffers of every control call you add to `FS_FSCTL`.** Any program can call it with `DosFSCtl` (by the
  name of the file system), with any function number, and without a buffer or with one that is too short. Before a
  function uses a parameter or data buffer, check that the length covers everything it will read or write, and that
  the caller may access that memory (in 16-bit code with `FSH_PROBEBUF`; in the 32-bit core move the data with
  `KernCopyIn` / `KernCopyOut` and test their result). In our exFAT file system, a private function called without a
  parameter buffer read through a null pointer and stopped the system (trap 000D). The one function of the sample
  (0x8001) uses no buffer.

## Next steps for the kit

More DevHelp services through `CALL16`, then shared PCI interrupts, writing to PCI devices and DMA, memory-mapped registers
and interrupts. Entering 32-bit code from an interrupt is untested and is the largest open question.
