# OW32DK - Open Watcom 32-bit Driver Kit for OS/2 and ArcaOS

A small, open kit for writing OS/2 drivers with a **32-bit core**, using only **Open Watcom 2**. No IBM DDK, no
third-party driver kit and no extra libraries are needed to build it.

A driver built with it is one mixed module: a thin 16-bit part, because the kernel still calls drivers through
16-bit interfaces, and a flat 32-bit C core. The kit supplies the transition between them.

| Field | Details |
|---|---|
| Version | 0.24 (calls into and out of the 32-bit core, also from device and timer interrupts; writable globals, kernel memory and locks; PCI configuration, bus mastering, DMA and a shared PCI interrupt; twelve samples: character device, file system, RAM disk, serial port, driver-to-driver calls, waiting and notification, USB client, network adapter (pretend), PCI and DMA, network adapter (PCnet card), OpenGRADD, a GRADD display driver (not a device driver), and the kit services (a small C runtime for the core, 16:16 addresses of data, a timer, reading a file at start-up). **Drivers made with 0.20 or older that use interrupt-time calls must be changed and rebuilt,** and all drivers made with 0.18 or older: see [doc/CHANGES.md](doc/CHANGES.md). |
| Status | Early. The samples work and pass their tests. See "What the kit does not do yet". |
| Tested on | 2026-12-01. ArcaOS 5.1.2 virtual machine (VirtualBox), kernel 14.204 SMP on one virtual CPU: all samples. A real computer with four logical processors: the character device, waiting and notification, and network adapter samples, including the network sample starting with TCP/IP bound. No hardware interrupt has been tried on a real computer. The PCI and DMA sample and the PCnet network sample were tried only on the emulated PCnet card of the virtual machine, with one virtual CPU. OpenGRADD ran the ArcaOS desktop on one real UEFI computer (Intel HD Graphics 520); on other computers it was not tried. The kit services sample was tried only in the virtual machine, with one virtual CPU. |
| License | BSD 3-clause, see [LICENSE](LICENSE). It can be used in GPL and in other drivers. |
| Authors | OS2World (2026) |
| Original source | New work; parts of the samples start from our own BSD samples `NDISWDG` and `DEV-SAMPLE-DRV-FILESYS-WatcomIFS`. See [doc/PROVENANCE.md](doc/PROVENANCE.md). |
| Build tools | Open Watcom 2.0 (`wcc`, `wcc386`, `wasm`, `wlink`, `wmake`). GCC 9 for OS/2 only for the test programs. |

## What is in the kit

| Path | Content |
|---|---|
| `kit\thunk.asm` | `CALL32`: from 16-bit ring 0 code into the 32-bit core and back |
| `kit\down.asm` | `ow32_call16`: from the core down into 16-bit code (for DevHelp calls) and back |
| `kit\physvirt.asm` | DevHelp `PhysToVirt` for the 16-bit part |
| `kit\ow32pci.h` | I/O ports and reading PCI configuration space from the core |
| `kit\intr.asm` | `CALL32I`: from an interrupt-time handler into the core, on a private stack |
| `kit\ow32dk.h` | the call record, `CALL32` for the 16-bit side, the entry of the core and the kernel (KEE) services for the 32-bit side: user memory, kernel memory, spinlocks and mutexes |
| [`samples\pdd\`](samples/pdd/README.md) | `OW32PDD.SYS`, a character device (`OW32DK$`) whose read, write and two control requests are done by the 32-bit core |
| [`samples\ramdisk\`](samples/ramdisk/README.md) | `OW32RAM.SYS`, a RAM disk: a block device driver with an 8 MB FAT disk held by the 32-bit core |
| [`samples\serial\`](samples/serial/README.md) | `OW32SER.SYS`, a test driver for the COM1 UART with a real hardware interrupt handled by the 32-bit core |
| [`samples\idc\`](samples/idc/README.md) | `OW32IDCP.SYS` and `OW32IDCC.SYS`: driver-to-driver calls (`AttachDD`), also between the two 32-bit cores |
| [`samples\notify\`](samples/notify/README.md) | `OW32NTF.SYS`: reads that wait until an interrupt wakes them (`ProcBlock`, `ProcRun`), and notification through the program's event semaphore (a context hook posts it) |
| [`samples\usb\`](samples/usb/README.md) | `OW32USB.SYS`, a USB client driver: registers with the USB system, follows one device and reads its descriptor; the 32-bit core decodes it |
| [`samples\ifs\`](samples/ifs/README.md) | `SAMPLE32.IFS`, a file system with a 32-bit core that serves a 6000 MB file: 64-bit seeks, reads and writes over 4 GB, directory and information calls |
| [`samples\ndis\`](samples/ndis/README.md) | `OW32NIC.SYS`, a network adapter driver (NDIS 2.0.1 MAC) with no hardware: TCP/IP binds it as a second interface and `ping` is answered by a pretend neighbour in the 32-bit core |
| [`samples\pcidma\`](samples/pcidma/README.md) | `OW32DMA.SYS`: a PCI device driven from the 32-bit core: bus mastering, contiguous DMA memory, descriptor rings and a shared PCI interrupt, with the PCnet card of a virtual machine in its internal loopback |
| [`samples\pcnet\`](samples/pcnet/README.md) | `OW32PCN.SYS`: a real network adapter driver (NDIS 2.0.1 MAC) for the PCnet-PCI II card of a virtual machine: frames by DMA rings, the card's PCI interrupt, `ping` through the card |
| [`samples\kitsvc\`](samples/kitsvc/README.md) | `OW32SVC.SYS`: the kit services: a small C runtime for the core, flat addresses back to 16:16, a periodic timer, and reading a file at `INIT` |
| [`samples\gradd\`](samples/gradd/README.md) | `OGEXAMPL.DLL`: **OpenGRADD**, a GRADD display driver (a flat 32-bit DLL called by the video manager, not a device driver). It adopts the framebuffer that UEFI firmware has already set up, tells the video manager about it and lets the system draw. Shows the rules for 32-bit code that the kernel side calls at ring 0. Tried on one real UEFI computer; an experimental logging filter is included and does not work in a real chain |
| `doc\` | architecture and rules, provenance, changes |

## Using the kit in a driver

16-bit side (the strategy routine or another ring 0 entry):

```c
static struct ow32_call cb;                 /* in the data segment, not on the stack */

cb.a[0] = OW32_FP(request->data);           /* a far pointer as a 16:16 value */
cb.a[1] = request->dataLen;
rc = CALL32(MY_OPERATION, (struct ow32_call __far *)&cb);
```

32-bit side:

```c
unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    void *user = OW32_FLAT(c->a[0]);        /* 16:16 -> flat */
    ...
    return KernCopyOut(user, &result, sizeof result);
}
```

Read [doc/ARCHITECTURE.md](doc/ARCHITECTURE.md) before writing a driver: it lists the rules, most of which were
learned from a trap.

## Build

**What the build machine needs.** An ArcaOS or OS/2 machine with:

- **Open Watcom 2.0 in `C:\WATCOM`**, with `wcc`, `wcc386`, `wasm`, `wlink` and `wmake` in `BINP`, and `BINW` and `EDDAT`
  (the OS/2-hosted build). This is all that the drivers and OpenGRADD (including its `ogtest.exe` and `fbprobe.exe`) need.
  The 16-bit headers used by the file system sample (`%WATCOM%\h\os21x`) come with Open Watcom. If Open Watcom is
  somewhere else, change `set WATCOM=` in `compile_wat.cmd` and `WATCOM =` in `Makefile.wat`.
- **GCC 9 for OS/2 (kLIBC) in `C:\usr`**, only for the test programs of the other samples (`pddtest`, `pcnstat`,
  `dmatest` and so on). Each `samples\<name>\test` folder has a `compile_gcc.cmd`. It links with Open Watcom's linker
  (`EMXOMFLD_TYPE=WLINK`, `EMXOMFLD_LINKER=wl.exe`, `EMXOMFLD_PRELINK=0`, `-Zomf`), so Open Watcom is needed for it too.
- No IBM DDK, no third-party driver kit and no other library or tool.

To run a driver you also need a test machine, preferably an ArcaOS 5.x virtual machine with a snapshot. The PCI and DMA
sample and the PCnet network sample need the PCnet-PCI II (Am79C970A) card that VirtualBox offers, and the USB sample
needs a USB device to move data. Each sample's README says what else it needs. Built and tested on ArcaOS 5.1.2 with
Open Watcom 2 and GCC 9.

From the project root on ArcaOS:

```text
compile_wat.cmd
```

It sets the Watcom environment, runs `wmake -f Makefile.wat`, builds the samples (one folder under `bin\`
for each), prints `OK:` with their sizes (or `FAILED:`) and writes `compile.log`.
`compile_wat.cmd clean` removes the build output.

Installing, parameters and tests are described in each sample's README. Back up `CONFIG.SYS` before installing any of
them: a bad driver can stop the boot (reset, Alt+F1, copy the backup over `C:\CONFIG.SYS`).

## What the kit does not do yet

- **Most kernel driver services (DevHlp) from 32-bit code.** The core can call 16-bit code (`kit\down.asm`);
  DevHelp `VirtToLin` and a waiting `ProcBlock` (also with several requests waiting) work that way. At interrupt
  time the samples call `ProcRun` and `ArmCtxHook` from 16-bit code; calling down from the core at interrupt time is
  not possible with this kit. Most other services are untried.
- **Spinlock contention.** The mutex has been tested with requests competing for it; the spinlock never was.
- **Most hardware features.** One non-shared ISA interrupt works (`samples\serial`), PCI configuration space can
  be read and its command register written, device registers can be read (`kit\ow32pci.h`, `KernVMAlloc` with
  `OW32_VMA_PHYS`). Bus-master DMA with contiguous memory and a shared PCI interrupt work with one virtual PCI device
  in VirtualBox (`samples\pcidma`), and carry real network traffic (`samples\pcnet`); no real PCI device was tried, and memory-mapped device registers were only read.
- **Interrupts on several processors.** A lock guards the single interrupt stack, but no test made two processors
  want it at once, so the lock's waiting path has not run. No hardware interrupt was tried on several processors. The stack
  selector rule of 0.21 held on one computer with four logical processors; check others with `sscheck.exe`.
- **Real network hardware.** The PCnet network sample drives the card that VirtualBox emulates; no real network card was tried, and neither was a computer with several processors.
- **Samples with several callers at once.** Only the character device sample's probes were tested that way. The
  other samples do little or no locking of their own shared data; see "Several requests at once" in
  [doc/ARCHITECTURE.md](doc/ARCHITECTURE.md).
- **USB beyond the basics.** The USB sample does one standard control transfer; configuring a device and bulk,
  interrupt and isochronous transfers are not tried.
- **Initialization in 32-bit code.** The `INIT` request runs in ring 3; the core cannot be entered from it.

## Links

- [doc/ARCHITECTURE.md](doc/ARCHITECTURE.md), [doc/CHANGES.md](doc/CHANGES.md), [doc/PROVENANCE.md](doc/PROVENANCE.md)

## Changelog

- 0.24 (2026-12-07): new kit services: `ow32rt` (small C runtime for the core), `ow32seg.h` (flat address to 16:16), a timer (`timer.asm`), reading a file at `INIT` (`ow32file.h`); sample `samples\kitsvc`.
- 0.23 (2026-12-02): OpenGRADD sample (`samples\gradd`): a GRADD display driver DLL that adopts the firmware framebuffer, with console tests and an experimental logging filter. No change to the kit.
- 0.22 (2026-12-01): PCI and DMA sample (bus mastering, descriptor rings, shared PCI interrupt) and a network adapter sample for the PCnet card; `ow32_pci_write32`, `ow32_inw`, `ow32_outw`.
- 0.21 (2026-12-01): fixed: an interrupt-time call during system start trapped (`OW32_INTERRUPT_SETUP` is new and required); network adapter sample.
- 0.20 (2026-11-26): waiting and notification sample; a lock for the interrupt stack.
- 0.19 (2026-11-26): fixed: a request could see another request's arguments after a wait; first tests with several processors on a real computer.
- 0.18 (2026-11-26): driver-to-driver (IDC) sample and USB client sample.
- 0.17 (2026-11-25): serial port sample with a real hardware interrupt; byte port I/O in the kit.
- 0.16 (2026-11-25): RAM disk sample (block device driver); `PhysToVirt` moved into the kit.
- 0.15 (2026-11-25): `kit\ow32pci.h`, reading PCI configuration space and device registers from the core.
- 0.14 (2026-11-25): `kit\intr.asm`, calls into the 32-bit core at interrupt time; timer test.
- 0.13 (2026-11-25): `kit\down.asm`, calls from the 32-bit core down into 16-bit code (DevHelp).
- 0.12 (2026-11-25): writable globals in the 32-bit core; kernel memory, spinlocks and mutexes from the core.
- 0.11 (2026-11-25): the file system sample moved into the kit (`samples\ifs`) and uses the shared thunk and header.
- 0.10 (2026-11-25): first release: the thunk, the header and the character device sample.
