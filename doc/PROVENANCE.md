# Provenance of OW32DK

OW32DK is new work by OS2World (2026) under the BSD 3-clause license in [LICENSE](../LICENSE). No code from a
third-party driver kit is included, linked or needed to build it.

## Code that starts from our own BSD code

| File | Start |
|---|---|
| `samples\idc\drvinit.h`, the headers `prov.asm` and `clhdr.asm`, `tail.asm` | the other samples and `NDISWDG` (BSD 3-clause) |
| `samples\notify\src\hdr.asm`, `drvinit.h`, `tail.asm` | the other samples (BSD 3-clause) |
| `samples\usb\src\drvinit.h`, `tail.asm` | the same files of the IDC sample |
| `samples\ramdisk\src\hdr.asm`, `tail.asm`, the message and parameter code in `ram16.c` | the character device sample and `NDISWDG` (BSD 3-clause) |
| `samples\pdd\src\hdr.asm`, `tail.asm` | `hdr.asm` and `tail.asm` of `DEV-SAMPLE-DRV-NET-NDISWDG` (BSD 3-clause, Martin Iturbide) |
| message and parameter code and the INIT request layout in `samples\pdd\src\pdd16.c` | `init.c` and `ndis.h` of the same project |
| `samples\ndis\src\`: `ndis.h`; INIT, the `PROTOCOL.INI` parsing and the Protocol Manager call in `nic16.c`, and its bind | `ndis.h`, `init.c` and `ndis.c` of `NDISWDG` (BSD 3-clause, Martin Iturbide); the buffer descriptors and request codes added to `ndis.h` are from the specification |
| `samples\ndis\src\hdr.asm`, `tail.asm`, `nictimer.asm` | `hdr.asm` of `NDISWDG`; `tail.asm` and `timer.asm` of the other samples (BSD 3-clause) |
| `kit\thunk.asm` | the thunk written for the file system sample (this project's authors) |
| `samples\ifs\src\` | the 16-bit sample `DEV-SAMPLE-DRV-FILESYS-WatcomIFS` (BSD 3-clause): `sample.c`, `bootmsg.*`, `version.h`, `fsd.h` (its clean-room header, with `FSA_LARGEFILE` added), `sample_exports.lnk`; `core32.c` is new. The sample was first developed as `DEV-SAMPLE-DRV-FILESYS-WatcomIFS32` (not published) and moved here for 0.11. |

## Interface facts and where they came from

| Source | License | What was used |
|---|---|---|
| 3Com/Microsoft LAN Manager Network Driver Interface Specification 2.0.1 (public specification) | specification | the interface of the network sample: tables, buffer descriptors, primitives, general requests, the bind. IBM's LAN documents and the DDK's network sources and headers were not used. |
| `DRV-NET-MT7922` by Sigurd Fastenrath | BSD 2-clause | read while planning the network sample, for design ideas: lookahead copied into the 16-bit data segment, indicating only while no lock is held, a lock taken with `XCHG`. **No code of it is copied.** Its network interface code is inside the Drv32 kit, which is not in that repository and was not read. |
| RFC 826, 791, 792 and 1071 (public) | documentation | ARP, IPv4, ICMP and the checksum in the network sample's core |
| the descriptor table of the running test system, read by a temporary test build | experiment | that `Dos32FlatDS` has privilege level 3 while the system starts |
| OS/2 Physical Device Driver Reference (IBM, public documentation) | documentation | the request packets (read, write, generic IOCtl, open, close) and the register interface of `PhysToVirt`. They were written from knowledge of that reference and then confirmed by the tests on the VM; no text or sample code of it was copied. |
| VBoxSF, the OS/2 shared-folder file system of VirtualBox (`VBoxSF.def`, `VBoxSFA.asm`, `VBoxSFFile.cpp`) | MIT | that a 32-bit IFS keeps the 16-bit `FS_*` entries and thunks into 32-bit code with `KernThunkStackTo32` / `KernThunkStackTo16`, converting 16:16 pointers with `KernSelToFlat`; which `FS32_*` entries it exports; that `FS_ATTRIBUTE` and `FS32_ATTRIBUTE` are one value. `thunk.asm` is written independently. |
| Arca Noae FAT32 sources and the exFAT driver of OS2World | GPL / LGPL | that unfinished `FS32_*` stubs make a driver unusable once `FS32_ATTRIBUTE` is exported; the names and field order of the find records (`FILEFNDBUF3` and friends) |
| Netlabs ext2 file system driver, comments | GPL v2 | that initialization runs in ring 3 and where `Dos32FlatCS` / `Dos32FlatDS` come from; facts only |
| `impkee.def` of the LXAPI32 kit | GPL v2 or later | ordinal numbers and names of the KEE functions |
| `DEVHLP32.H` and `lxmemory.c` of the LXAPI32 kit | GPL (the LXAPI32 kit) | the register interface of DevHelp `VirtToLin` (function 5Bh: AX selector, ESI offset, EAX linear), as also described in the OS/2 Physical Device Driver Reference; facts only |
| `DEVHLP32.H` of the LXAPI32 kit and the DevHelp wrapper header of our audio driver sample (`wdevhelp.h`); the OS/2 Physical Device Driver Reference | GPL / see that sample; documentation | the numbers and register interface of DevHelp `SetTimer` (1Dh) and `ResetTimer` (1Eh): the handler offset in AX; facts only |
| PCI Local Bus and AHCI / xHCI specifications (public) | documentation | configuration mechanism #1, the header layout and BAR types, the fixed capability and version registers |
| `lxmemory.c` of the LXAPI32 kit | GPL (the LXAPI32 kit) | that a VMAlloc with the `PHYS` flag takes the physical address through the address argument; fact only |
| OS/2 Physical Device Driver Reference (the text of the documentation in the IBM DDK 2004) | documentation | block device drivers: the header, the `INIT`, media check, build BPB and read/write request packets, the device parameters IOCtl. Only the documentation was read; no DDK source code or header file was used. |
| OS/2 Physical Device Driver Reference (documentation text of the IBM DDK 2004) and the DevHelp wrapper header of our audio driver sample (`wdevhelp.h`) | documentation / see that sample | the rules and numbers of `SetIRQ` (1Bh), `UnSetIRQ` (1Ch), `EOI` (31h) and the interrupt handler convention; facts only |
| OS/2 Physical Device Driver Reference (documentation text of the IBM DDK 2004) | documentation | the register interface of DevHelp `ProcBlock` (function 4), used by the probes; facts only |
| Intel and AMD instruction set manuals (public) | documentation | `LOCK XADD`, `LOCK CMPXCHG`, `CPUID` and `PAUSE` in the probes |
| OS/2 Physical Device Driver Reference (documentation text of the IBM DDK 2004) | documentation | `ProcBlock`, `ProcRun`, `OpenEventSem`, `PostEventSem`, `CloseEventSem`, `AllocateCtxHook`, `ArmCtxHook`: numbers, registers, rules and the table of the contexts each may be called in; the open and close request; the status "character I/O interrupted". That the context hook handler is called far was found by experiment. Facts only. |
| 16550 UART data sheet (public) | documentation | the UART registers |
| OS/2 Physical Device Driver Reference (documentation text of the IBM DDK 2004) | documentation | inter-device-driver communication: the header bit and entry offset, `AttachDD` and its table; facts only |
| IBM "Basic USB Device Driver Stack for OS/2 Warp - Programmer's Reference" 1.1 (a document in the IBM DDK 2004 download; it states no license of its own) | documentation | the IDC categories, functions and status values, the registration, accept or reject, detach, completion and transfer request calls and the field tables of their structures; facts only. The USB header files and sources of the DDK were not read; the structures in the sample are written from the tables. |
| our own USB Wi-Fi drivers (`DRV-NET-RTLUSBWifi`: `rt_lib.asm`, `rt_usb.c`) | GPL v2 | what the reference does not say: how the argument is passed in calls to and from `USBD$`, which DS the call needs, that a rejection with 0119h had been used, and that a driver must not call the USB system while a device is being offered. The code that does the calls and callbacks was read for these facts; none was copied. The USB sample was written afterwards by the same session, so this is not a two-team clean room with respect to those drivers. |
| USB 2.0 specification (public) | documentation | the setup packet, `GET_DESCRIPTOR` and the device, configuration, interface and endpoint descriptors |
| `kee.h` and the `VMDHA_*` values in `DEVHLP32.H` of the LXAPI32 kit | `kee.h`: released to the public domain (its own header) | signatures of `KernVMAlloc`, the spinlock and mutex functions, the lock types, the memory flag values; the note that the lock "free" functions do nothing. The declarations in `ow32dk.h` are written for the kit. |
| link makefiles (`tools\*.drv`) of `DRV-NET-Multimac`, seen shortly before the kit was started, while checking whether those drivers are 32-bit | GPL | they confirm that a mixed 16/32-bit device driver is linked as `format os2 lx phys` with `option mixed1632`, which the exFAT and sample file systems already used; no code was copied |
| AMD *Am79C970A PCnet-PCI II* data sheet, publication 19436 (public) | documentation | the PCI sample: the I/O register map and word I/O mode, CSR0/1/2/4/15/58, BCR20, the initialization block, the receive and transmit descriptors of "SWSTYLE 2", the loopback modes; facts only. No code of the VirtualBox emulation of this chip is used. Its source (GPL, VirtualBox 5.2.44) was read once, only to find out why received frames were dropped while the adapter was not attached to a network; the driver follows the data sheet. |
| PCI Local Bus Specification (public) | documentation | the PCI sample: configuration mechanism #1, the command and status registers (status bits are cleared by writing ONEs), bus mastering |
| `samples\pcnet\src\*`, `samples\pcnet\test\*` | our NDIS sample (`samples\ndis`) and our PCI and DMA sample (`samples\pcidma`), same authors (BSD 3-clause); the card facts are those of the AMD data sheet listed above; no other driver's code was used |
| `samples\pcidma\src\irq.asm`, `hdr.asm`, `tail.asm`, `drvinit.h` | the serial sample, the character device sample and `NDISWDG` (BSD 3-clause) |

IBM Toolkit or DDK headers were not used for the file system sample: `fsd.h` is clean-room, and the 64-bit open-file
offsets and record details were confirmed by experiment.

Everything else was found by experiment on the VM (see `ARCHITECTURE.md`).

## OpenGRADD sample (`samples\gradd`)

New work (BSD 3-clause, "OpenGRADD contributors" in the file headers). Developed under clean-room rules: the implementer
wrote from an interface specification and from its own measurements on running systems (`OG_` names, Open Watcom's `os2.h`, no IBM
Toolkit or DDK header or text). Open Watcom headers and libraries, the output of its own test programs and its own listings were the
only other inputs.

Two other projects were permitted by the owner as references later, and parts of them were read (the project is therefore no
longer clean-room with respect to them): a framebuffer GRADD of another author (BSD 3-clause, relicensed from GPLv2+ by that
author, as relayed by the owner; its author could not be reached for written confirmation) and the BSD 3-clause GRADD filter
`DRV-VIDEO-GRADD-sssbbacc` (its folder of IBM DDK headers was not read). **Only ideas were taken, no code:** linker flags
for the objects, locking the module's pages once at start-up, keeping logging off the hot paths, the register calling
convention for the VMAN helpers (also measured here), and how a filter keeps the next entry of the chain. A line-by-line comparison
of all sources, tests and the makefile (lines of 28 or more characters) against both projects, made on 2026-12-01, finds one shared
line, a standard assembler segment directive. A low-memory table scan in the probe program `fbprobe`, which was derived from the first project, was removed.

| Source | License | What was used |
|---|---|---|
| OpenGRADD interface specification, written separately by the owner's specification writer from public documents and measurements | the owner's; not part of this repository (yet) | the commands, structures and return codes of the interface; the helper functions of VMAN |
| the framebuffer GRADD and the BSD 3-clause filter named above | BSD 3-clause (the first by relayed permission) | ideas only, see above |
| Intel's public display documentation for the plane registers (general knowledge; used in `fbprobe -i` to read pipe A) | documentation | the register offsets of the primary plane |
| measurements on one real UEFI computer and on a virtual machine | | everything else: the behaviour at ring 0, the process table, the pixel format |

A checklist for an independent reviewer who has not seen those two projects is in `samples\gradd\REVIEW-CHECKLIST.md`.

## Kit services (`kit\ow32rt.c`, `ow32seg.h`, `timer.asm`, `ow32file.h`)

New code. The runtime functions follow the behaviour of the C standard functions of the same name, checked
against the C library of GCC. DevHelp `TickCount` (33h) and `ResetTimer` (1Eh) are as described in IBM's
Physical Device Driver Reference; `DosOpen`, `DosRead` and `DosClose` are the 16-bit OS/2 calls permitted at
driver initialization.

## The Drv32 and Drv16 kits

No file, header or library of David Azarewicz's Drv32 or Drv16 kits is included, linked or needed, and their sources
were not consulted while this code was written. For honesty about the history: earlier work sessions of this project
had read parts of the Drv32 kit to assess it, and on 2026-11-25 its license text was read again. This project
therefore does not claim a formal two-team clean room with respect to Drv32.
