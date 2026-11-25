# Provenance of OW32DK

OW32DK is new work by OS2World (2026) under the BSD 3-clause license in [LICENSE](../LICENSE). No code from a
third-party driver kit is included, linked or needed to build it.

## Code that starts from our own BSD code

| File | Start |
|---|---|
| `samples\pdd\src\hdr.asm`, `tail.asm` | `hdr.asm` and `tail.asm` of `DEV-SAMPLE-DRV-NET-NDISWDG` (BSD 3-clause, Martin Iturbide) |
| message and parameter code and the INIT request layout in `samples\pdd\src\pdd16.c` | `init.c` and `ndis.h` of the same project |
| `kit\thunk.asm` | the thunk of `DEV-SAMPLE-DRV-FILESYS-WatcomIFS32` (this project's authors) |

## Interface facts and where they came from

| Source | License | What was used |
|---|---|---|
| OS/2 Physical Device Driver Reference (IBM, public documentation) | documentation | the request packets (read, write, generic IOCtl, open, close) and the register interface of `PhysToVirt`. They were written from knowledge of that reference and then confirmed by the tests on the VM; no text or sample code of it was copied. |
| VBoxSF, the OS/2 shared-folder file system of VirtualBox | MIT | that a 32-bit core is entered with `KernThunkStackTo32` / `KernThunkStackTo16` and that 16:16 pointers are converted with `KernSelToFlat` (read for the file system sample; `thunk.asm` is written independently) |
| Netlabs ext2 file system driver, comments | GPL v2 | that initialization runs in ring 3 and where `Dos32FlatCS` / `Dos32FlatDS` come from; facts only |
| `impkee.def` of the LXAPI32 kit | GPL v2 or later | ordinal numbers and names of the KEE functions |
| link makefiles (`tools\*.drv`) of `DRV-NET-Multimac`, seen shortly before the kit was started, while checking whether those drivers are 32-bit | GPL | they confirm that a mixed 16/32-bit device driver is linked as `format os2 lx phys` with `option mixed1632`, which the exFAT and sample file systems already used; no code was copied |

Everything else was found by experiment on the VM (see `ARCHITECTURE.md`).

## The Drv32 and Drv16 kits

No file, header or library of David Azarewicz's Drv32 or Drv16 kits is included, linked or needed, and their sources
were not consulted while this code was written. For honesty about the history: earlier work sessions of this project
had read parts of the Drv32 kit to assess it, and on 2026-11-25 its license text was read again. This project
therefore does not claim a formal two-team clean room with respect to Drv32.
