# Release 0.24 (2026-12-07)

New kit files; nothing that existing drivers must change.

- `kit\ow32rt.h`, `kit\ow32rt.c`: a small C runtime for the 32-bit core (`ow32_mem*`, `ow32_str*`,
  `ow32_snprintf`).
- `kit\ow32seg.h`: the 16:16 address of data in the driver's data segment, from its flat address.
- `kit\timer.asm`, `kit\ow32timer.h`: a periodic timer that calls `core_interrupt`.
- `kit\ow32file.h`: read a file while a `DEVICE=` driver initializes.
- New sample `samples\kitsvc` (`OW32SVC.SYS`) that tests the four. Tested on 2026-12-07 in the ArcaOS 5.1.2
  virtual machine with one virtual processor; not on several processors or a real computer.
- All samples have version 0.24.

# Release 0.23 (2026-12-02)

There is no change to the kit that existing drivers must follow. New is one sample that is not a device driver: OpenGRADD.

- New sample `samples\gradd`: OpenGRADD, a GRADD display driver DLL (flat 32-bit, called by the video manager at ring 0), with console tests,
  a probe for the firmware framebuffer and an experimental logging filter. It ran the ArcaOS desktop on one real UEFI computer.
  It is built by `compile_wat.cmd` into `bin\gradd`. No change to the kit.
- All samples have version 0.23.

# Release 0.22 (2026-12-01)

There is no change to the kit that existing drivers must follow. The new samples show PCI bus mastering, DMA
and a shared PCI interrupt, and a network adapter that uses them.


- New sample `samples\pcidma`: `OW32DMA.SYS`, a PCI device driven from the 32-bit core. Bus mastering, contiguous
  DMA memory (`KernVMAlloc` with `OW32_VMA_CONTIG`), descriptor rings, and a shared PCI interrupt (`SetIRQ`,
  `CALL32I`, `core_interrupt`), with the PCnet card of a virtual machine in its internal loopback: nothing reaches a
  network. With `dmatest.exe` (three steps: identify, DMA polled, DMA with the interrupt).
- New sample `samples\pcnet`: `OW32PCN.SYS`, a network adapter driver (NDIS 2.0.1 MAC) for the same PCnet card, in normal mode: a receive ring of 16 and a transmit ring of 8 DMA buffers, the card's shared PCI interrupt (registered at the bind, before the card is started), and frames to and from the VirtualBox NAT gateway. With `pcnstat.exe`. Tested on 2026-12-01 in the virtual machine (one virtual processor, TCP/IP bound at boot): `ping` of 8 to 1472 bytes, six full-size pings at the same time (540 requests), no loss, all frames received by interrupt. Not tested on several processors or on a real card.
- Kit: `kit\ow32pci.h` gets `ow32_inw`, `ow32_outw` and `ow32_pci_write32`.
- Tested on 2026-12-01 in the ArcaOS 5.1.2 virtual machine (VirtualBox 7.2, one virtual processor): 227 frames of 60
  to 1514 bytes through the loopback by polling and 50 with the interrupt (50 transmit and 50 receive interrupts),
  the same in several runs in a row. Not tested on real hardware or on several processors.
- All samples have version 0.22.

# Release 0.21 (2026-12-01)

**If a driver built with OW32DK 0.20 or older uses `CALL32I`, change it and rebuild it:** it traps if the call comes
while the system is starting. Add `OW32_INTERRUPT_SETUP();` inside `core_dispatch`, in a request that runs before the
timer or interrupt handler is armed.

- **Fixed (kit):** `CALL32I` (`kit\intr.asm`) loaded `Dos32FlatDS` into SS. While the system starts, that selector has
  privilege level 3 and the load traps. It now loads the selector saved by the new `OW32_INTERRUPT_SETUP()`
  (`kit\ow32dk.h`), and does nothing and returns 0 if none was saved. `OW32_INTERRUPT_STACK` also defines the saved
  value. See "Interrupt time" in `ARCHITECTURE.md`. Found with the new network sample.
- The character device, serial and notification samples call the new setup.
- New sample `samples\ndis`: `OW32NIC.SYS`, a network adapter driver (NDIS 2.0.1 MAC) with a 32-bit core and no
  hardware: TCP/IP binds it as a second interface, and a pretend neighbour answers ARP and `ping`. With `nicstat.exe`.
- Character device sample: new check `sscheck.exe` (do all processors run `CALL32` calls on one stack selector?).
- Documented: several requests and shared data on a disk, and the buffers of file system control calls.
- All samples have version 0.21.

Tested on 2026-12-01.

**Virtual machine** (ArcaOS 5.1.2 in VirtualBox, one virtual processor), all nine sample drivers loaded and TCP/IP bound
to the network sample: `sscheck`, `pddtest`, `timertest`, `smptest`, `pcitest vbox`, `idctest`, `ramtest`, `fsc32`,
`bigtest32`, `usbtest` (without its USB device: no transfer was repeated), `ntftest`, `sertest` (about 96,000 hardware
interrupts) and `ping` through the network sample. (An earlier build with test code showed `Dos32FlatDS` at privilege
level 3 each time TCP/IP bound during system start.)

**A computer with four logical processors** (Wi-Fi as its network), with the character device, notification and network
samples:

- `sscheck`: about 111,000 and, after the other tests, 1.8 million `CALL32` calls on all four processors, all on stack
  selector 1550h.
- `pddtest`, `timertest`, `smptest` (about 183,000 task-time `CALL32I` calls on four processors while the timer made
  159 on the first one) and `ntftest`: passed. No call had to wait for the interrupt stack, so the waiting path of its
  lock is still untested.
- Network sample: three starts in a row with TCP/IP bound during system start, `ping` through it after each; on the
  first of them 8 to 1472 data bytes and 200 pings of 1472 bytes without a loss. The computer's real network kept
  working.
- Not run there: hardware interrupts (the serial sample would take over `COM1`) and the other samples.

While testing, the virtual machine also stopped several times with a trap in the audio driver `UNIAUD16`. A control run
showed that the published 0.20 serial driver triggers the same trap, and it happened once with no OW32DK change
installed. It did not return after changes to the machine's `CONFIG.SYS`; the cause is not known.

# Release 0.20 (2026-11-26)

Tested on the VM (one virtual processor) with all eight sample drivers loaded (the USB sample without its dongle: no
USB transfer was repeated), and on a computer with four logical processors with the character device and the waiting and
notification samples only.

- New sample `samples\notify`: `OW32NTF.SYS` with `ntftest.exe`. Reads that wait (`ProcBlock`) until the timer
  handler wakes them (`ProcRun`), with a time limit and a clean end when the program is killed; and notification
  through the program's shared event semaphore, posted from a context hook. Tested on the VM (one processor, five
  runs in a row, with the other seven sample drivers loaded) and on a computer with four logical processors (the test
  and a 3-minute run with one reader). A wake-up lost between processors was not provoked.
- `kit\intr.asm`: a lock now guards the interrupt stack, so that two processors cannot use it at once. It needs
  `OW32_INTERRUPT_STACK` from the current `ow32dk.h` (it also defines the lock and a counter of waits).
- First interrupt-time calls on a real computer (four logical processors): the timer test passed. A new stage in
  `smptest.exe` lets task-time calls compete with the timer; no call had to wait for the stack, so the waiting path of
  the lock is untested.

# Release 0.19 (2026-11-26)

**Rebuild drivers made with OW32DK 0.18 or older:** they have the bug described below.

Tested on the VM (one virtual processor) with all seven sample drivers loaded (the USB sample without its dongle: no
USB transfer was repeated), and on a computer with four logical processors with the character device sample only
(driver, probe and PCI tests).

- **Fixed (kit):** all requests of a driver shared one call record, and the core worked on it directly. While a
  request waits inside a driver another one can enter and fill the record again, so a core could go on with another
  request's arguments. `CALL32` now gives every call its own copy. **Rebuild drivers made with 0.18 or older.**
- Fixed (character device sample): its one-time setup could run twice, and could wait between `PhysToVirt` and the
  use of the mapped address. Fixed (RAM disk sample): two first requests could each create the disk.
- New: `smptest.exe` with probe requests in the character device sample. First test on a real computer (four logical
  processors), for this sample only.

# Release 0.18 (2026-11-26)

Tested in the same VM (one virtual CPU), with all seven sample drivers loaded at once. Not tested on real hardware (the
USB dongle was a real one, passed through to the VM).

- New sample `samples\usb`: `OW32USB.SYS`, a USB client driver (a class driver of the OS/2 USB system) with
  `usbtest.exe`. On the VM, with a real USB dongle passed through: registration at "initialization complete" and by
  IOCtl, the device accepted by its ids, connected, disconnected and connected again while running, and its device
  descriptor read 200 times correctly after each connection. Only standard read requests are sent to the device.
- New sample `samples\idc`: driver-to-driver calls with DevHelp `AttachDD` (2Ah). A provider with an IDC entry and a
  client that calls it from 16-bit code and, nested, from its own 32-bit core. On the VM: `AttachDD` of a missing
  driver refused, correct results on both paths, 3000 mixed rounds (more than 9000 calls into the provider).

# Release 0.17 (2026-11-25)

Tested in the same VM (one virtual CPU), with all four sample drivers loaded at once. Not tested on real hardware.

- New sample `samples\serial`: `OW32SER.SYS`, a test driver for the 16550 of COM1 using a real hardware interrupt
  (DevHelp `SetIRQ` / `EOI` / `UnSetIRQ`, `CALL32I` into the core), with `sertest.exe`. On the VM: about 98,000
  interrupts, loopback data correct with the FIFOs off, 200 rounds with reopening, 4000 bytes sent with FIFOs on, no
  interrupts after close. With FIFOs on the VirtualBox UART loopback returned wrong data (shown by the test, not
  scored).
- `kit\ow32pci.h`: byte port I/O (`ow32_inb`, `ow32_outb`); `ow32_pci_read32` is `static __inline`.

# Release 0.16 (2026-11-25)

Tested in the same VM (one virtual CPU), with all three samples loaded at once. Not tested on real hardware.

- New sample `samples\ramdisk`: `OW32RAM.SYS`, an 8 MB FAT RAM disk (block device driver) with the disk owned by the
  32-bit core. `ramtest.exe`: file system, device parameters, raw read, three rounds of writing and verifying about
  5 MB, the driver's own counters against the data written, and `CHKDSK`. All passed on the VM.
- `PhysToVirt` moved into the kit as `kit\physvirt.asm`, used by the character device and the RAM disk samples.

# Release 0.15 (2026-11-25)

Tested in the same VM (one virtual CPU), with both samples loaded at once. Not tested on real hardware.

- `kit\ow32pci.h`: I/O ports (`ow32_inl`, `ow32_outl`) and reading PCI configuration space (mechanism #1) from the
  core. `OW32_VMA_PHYS`: map device registers with `KernVMAlloc`.
- Device driver sample: a PCI scan and the capability and version registers of the AHCI and xHCI controllers (read
  only), with `test\pcitest.c`. On the VM it found the nine emulated devices, including those expected from the VM
  settings; AHCI version 1.1, xHCI 1.0; 300 rounds of scan, map, read and unmap.

# Release 0.14 (2026-11-25)

Tested in the same VM (one virtual CPU), with both samples loaded at once. Not tested on real hardware.

- `kit\intr.asm`: `CALL32I(op)` enters the 32-bit core at INTERRUPT time on a private flat stack of the core
  (`OW32_INTERRUPT_STACK`), with interrupts disabled, and returns to exactly the interrupted SS:ESP. It does not use
  `KernThunkStackTo32`.
- Device driver sample: a timer handler (`timer.asm`, DevHelp `SetTimer` / `ResetTimer`), armed and disarmed only by
  new IOCtls, and `test\timertest.c`: 16-bit counting only, then calls into the core, then the same while about four
  million rounds of reads and IOCtls keep the core busy. On the VM all 248 interrupt-time calls ran on the private
  stack with interrupts off.

# Release 0.13 (2026-11-25)

Tested in the same VM (one virtual CPU), with both samples loaded at once. Not tested on real hardware.

- `kit\down.asm`: `ow32_call16(op, arg)` goes from the 32-bit core down into 16-bit code, where the driver's
  `ow32_down(op, arg)` can make DevHelp calls, and returns its result. The device driver sample tests it: an echo and
  DevHelp `VirtToLin` (new in `devhlp.asm`), whose result must equal `KernSelToFlat` of the same address; checked on
  the VM over 1008 calls down.

# Release 0.12 (2026-11-25)

Tested in the same VM (one virtual CPU), with both samples loaded at once. Not tested on real hardware.

- Writable globals in the 32-bit core work: build it with `wcc386 -zc -nd=C32`, which puts its data in a separate
  32-bit data object that stays resident. The device driver sample has a zeroed counter, an initialized one and an
  80 KB array that the test checks (initial value kept, counts across calls, pattern kept over 4000 calls).
- Kernel memory and locks from the core: `kit\ow32dk.h` declares `KernVMAlloc` / `KernVMFree`, the spinlock and the
  mutex functions. The device driver sample allocates them on its first request: a 1 MB fixed block (pattern checked
  while holding a mutex) and a counter under a spinlock that must equal the call counter.
- Both samples are now built with `-nd=C32`.

# Release 0.11 (2026-11-25)

The file system sample joins the kit. Tested in the same VM, with both samples loaded at once.

| File | What |
|---|---|
| `samples\ifs\src\` | `SAMPLE32.IFS`, until now the separate (unpublished) project `DEV-SAMPLE-DRV-FILESYS-WatcomIFS32` 0.10. `sample.c` and `core32.c` now use `kit\ow32dk.h` (`struct ow32_call`, `OW32_FP`, `OW32_FLAT`) and the shared `kit\thunk.asm` instead of their own copies; the operation codes are in the new `ifs32.h`. The core is now built with `-zc`, as the kit rules ask. Version 0.11. |
| `samples\ifs\test\` | `bigtest32.c`, `fsc32.c` and their scripts, unchanged |
| `samples\pdd\README.md`, `samples\ifs\README.md` | each sample has its own README; the root README describes the kit |
| `Makefile.wat`, `compile_wat.cmd` | build both samples (`bin\pdd\`, `bin\ifs\`) |

# Release 0.10 (2026-11-25)

First release of OW32DK: the 16-bit to 32-bit transition and one sample. Tested in the ArcaOS 5.1.2 virtual machine
(kernel 14.204 SMP, one virtual CPU). Not tested on real hardware.

Assembler: Open Watcom `wasm`.

| File | What |
|---|---|
| `kit\thunk.asm` | `CALL32(op, pcall)` |
| `kit\ow32dk.h` | `struct ow32_call`, `OW32_FP`, and for the core `core_dispatch`, `KernCopyIn`, `KernCopyOut`, `KernSelToFlat`, `OW32_FLAT` |
| `samples\pdd\src\hdr.asm` | device header (`OW32DK$`) and strategy entry |
| `samples\pdd\src\pdd16.c` | the 16-bit strategy routine: INIT (ring 3, boot messages), open, close, flush, read, write, generic IOCtl |
| `samples\pdd\src\devhlp.asm` | `PhysToVirt` |
| `samples\pdd\src\tail.asm` | end-of-resident markers |
| `samples\pdd\src\core32.c` | the 32-bit core: read, write with checksum, information, upper case |
| `samples\pdd\src\pdd.h`, `version.h` | shared definitions, version |
| `samples\pdd\test\` | `pddtest.c`, `compile_gcc.cmd`, `run_tests.cmd` |
| `Makefile.wat`, `compile_wat.cmd` | build of the samples (`bin\pdd\ow32pdd.sys`, about 3 KB) |

Found on the way:

- The first test run trapped (general protection in the 16-bit code): a macro cast the address of a field of the
  request packet to a near pointer. `OW32_FP` now casts to a far pointer.
- Before the first run: the 32-bit core's constants had been placed past the end-of-resident marker. The core is now
  built with `wcc386 -zc`.
