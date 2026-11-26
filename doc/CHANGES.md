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
