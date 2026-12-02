# OW32DK sample: OpenGRADD, a GRADD display driver

`OGEXAMPL.DLL` is a **GRADD display driver** for ArcaOS/OS/2: the 32-bit DLL that the video manager (VMAN) loads to
find out what the display can do and to set a mode. Unlike the other samples of the kit it is **not a device driver**:
it has no 16-bit part and no thunk. It is a flat 32-bit DLL with one exported function, `HWEntry`, called by VMAN in
ring 0 as well as in ring 3. It is in the kit because it shows the rules that every 32-bit module called from the
kernel side has to follow, which are the rules of the kit's core.

What it does: it **adopts a linear framebuffer that the firmware has already set up** (UEFI machines) and tells VMAN
about it. It programs no video hardware, so it cannot change modes and it cannot leave a text mode. Drawing is done
by the system's software renderer (the driver answers `SIMULATE`).

It ran the ArcaOS desktop, with the right colours and a working mouse, on a real UEFI computer (Intel HD Graphics 520,
1920x1200, 32 bits per pixel). It has not been tried on any other computer.

| Part | Content |
|---|---|
| `src\og_core.c` | `HWEntry` dispatch, the mandatory commands, per-process bookkeeping, the optional start-up note and the call trace |
| `src\backend_example.c`, `og_fbconf.c` | the backend: one mode from `SET OPENGRADD_FB=...` |
| `src\og_vman.c`, `og_pci.c` | VMAN helper calls (register convention) and PCI through `OEMHLP$` |
| `src\gradd_example.c` | the exported entry |
| `src\gradd_filter.c`, `og_r0.asm`, `og_log.c` | a logging **filter** GRADD, **experimental**: it works in the console tests but stops a real system, see below |
| `test\ogtest.c` | console tests (they never change the display); `test\fbprobe.c`: reads the framebuffer address of the machine; `test\vmandbg.c` |

## Build

From the project root with Open Watcom 2: `compile_wat.cmd`. It builds `bin\gradd\ogexampl.dll` (the driver),
`ogfail.dll` (the same driver with an INIT that fails, for tests), `ogfilter.dll` (the experimental filter),
`ogtest.exe` and `fbprobe.exe`.

## Use it (read this first)

**Do not put this driver in place of the working display driver of a machine you cannot recover from the keyboard.**
It cannot leave a text mode and a mistake leaves a black screen. Always keep a copy of `CONFIG.SYS` and the way back.

1. Find the framebuffer: `bin\gradd\fbprobe.exe -i` lists the display controller and, on Intel, prints a suggested
   `SET OPENGRADD_FB` line. On a firmware-set mode the address, size and stride are those of the running desktop.
2. Copy `ogexampl.dll` to a directory on the `LIBPATH` (for example `C:\OS2\DLL`).
3. Back up `CONFIG.SYS`. Add, before the `SET C1=` line of the video block:

   ```
   SET OPENGRADD_FB=phys,width,height,bpp,stride[,format]
   SET OPENGRADD_FB=0xA0000000,1920,1200,32,7680,BGR4
   ```

   and change the chain to `SET C1=OGEXAMPL`. `bpp` is 15, 16, 24 or 32. The `format` is one of `R555`, `R565`,
   `BGR3`, `RGB3`, `BGR4`, `RGB4`; the default for 32 bits is `RGB4`, and **an Intel framebuffer needs `BGR4`**
   (blue and red swapped otherwise: the default desktop looks brown instead of blue).
4. Optional: `SET OPENGRADD_LOG=C:\OGGRADD.LOG` writes a short start-up note, `SET OPENGRADD_TRACE=C:\OGTRACE.LOG`
   rewrites a short trace of the last calls while the system runs (useful after a freeze).
5. Reboot. Way back: `copy` your saved `CONFIG.SYS` over `C:\CONFIG.SYS` and reboot.

If the setting is missing or invalid, INIT fails and VMAN uses what is left of the chain.

## Console tests

`samples\gradd\test\runtests.cmd C:\full\path\of\the\project\root` runs everything with a missing, a bad and a good
setting. Nothing is written to the display or to the hardware. The `dll` tests expect the 1024x768x32 setting that
the script sets.

## What the sample taught about 32-bit code that is called by the kernel side

These were found by running it on a real computer; the details are in this repository's history and in the OpenGRADD
notes. They hold for any 32-bit module that VMAN, or the kernel, calls at ring 0:

- **The calls come from interrupt and from any process.** VMAN calls `HWEntry` for the pointer, in the mouse interrupt,
  on a small stack that is not flat (`SS` is not `DS`), in whatever process happens to run. No `Dos` call is allowed there
  and no address of a stack variable may be passed on.
- **The DLL's own data page may not be mapped in that process.** Reading the module's static data from such a call faulted
  (page fault, `CR2` inside the data object) on the first mouse move. Locking the module's pages (`VHLockMem`), making the objects
  resident and preloaded, linking them non-shared and putting the data in the code object did not cure it. The driver therefore
  answers the commands that arrive that way (pointer and drawing commands) **from constants, before it reads any data**.
  Commands that need state (`INIT`, `INITPROC`, `QUERYCAPS`, ...) arrive in ordinary process context.
- **`INITPROC` comes once per process and `TERMPROC` does not come for processes that ended.** A table of per-process data
  that is only freed by `TERMPROC` fills up and the system stops when `INITPROC` starts to fail. The table here recycles
  its entries.
- **`REQUESTHW`** may be answered with `UNSUPPORTED` by a driver that has no accelerator.
- **The pixel format** of a UEFI framebuffer is usually little-endian XRGB, which is `BGR4` in the notation of the interface.

## What it does not do

- It sets no modes, has no hardware cursor and no acceleration. It does not use write-combining for the framebuffer
  (the interface of `VHSetMTRR` is not known), so software drawing into the uncached aperture is slow.
- It needs a framebuffer that something else has set up. It does not work in a virtual machine that starts in a text
  mode or on a BIOS-only computer.
- **The filter does not work in a real chain.** Every time it was put in front of a working driver the system stopped
  (`60001, 5049`); the cause is most probably the data page problem above, which a pass-through filter cannot avoid because it
  must keep the address of the next driver somewhere. It is kept as the record of the experiment.
- Only one computer was tried.

## Provenance

BSD 3-clause. Written for this project; what was read and what was taken from two permitted reference projects (ideas
only, no code) is in the OpenGRADD section of [`doc\PROVENANCE.md`](../../doc/PROVENANCE.md). A checklist for an
independent review is in [`REVIEW-CHECKLIST.md`](REVIEW-CHECKLIST.md).
