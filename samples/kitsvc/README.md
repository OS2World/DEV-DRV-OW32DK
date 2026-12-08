# OW32DK sample: the kit services

`OW32SVC.SYS` shows the four services that the kit gives besides the calls themselves, and tests them.

| Service | Files in `kit\` | What it is |
|---|---|---|
| A small C runtime for the core | `ow32rt.h`, `ow32rt.c` | `ow32_mem*`, `ow32_str*`, `ow32_snprintf` / `ow32_vsnprintf` |
| Flat address back to 16:16 | `ow32seg.h` | for anything in the driver's 16-bit data segment |
| A periodic timer | `timer.asm`, `ow32timer.h` | calls `core_interrupt(op)` every n timer ticks |
| Reading a file at INIT | `ow32file.h` | for `DEVICE=` drivers |

| Field | Details |
|---|---|
| Device | `OW32SVC$` |
| Tested | ArcaOS 5.1.2 virtual machine (VirtualBox), one processor, 2026-12-07: `svctest` four times, `rttest` 29 checks |

## The rules of each service

**C runtime.** Add `kit\ow32rt.c` as one more 32-bit object, compiled with the core's flags plus `-i=$(WATCOM)\h`
(for `stdarg.h`). The names start with `ow32_`. No globals and no kernel calls, so task time and interrupt time are both
fine. Not for a program's memory: use `KernCopyIn` / `KernCopyOut`. `ow32_snprintf` knows `%d %i %u %x %X %p %s %c %%`,
`-`, `0`, a width, a precision for `%s`, `*`, `l` and `h`. No floating point and no 64-bit numbers.

**16:16 addresses.** `ow32_dseg_init` once with any 16:16 address in the data segment, then `ow32_to16(&d, p, cb)`.
It returns 0 for anything that is not completely inside that segment. It does not work for the core's own variables,
for `KernVMAlloc` memory or for a program's buffers.

**Timer.** Link `kit\timer.asm` and `kit\intr.asm`; define `OW32_INTERRUPT_STACK` and `core_interrupt`. Run
`OW32_INTERRUPT_SETUP()` in a `CALL32` request, then `OW32TIMERSTART(op, ticks)` from the 16-bit part;
`OW32TIMERSTOP()` removes it. One timer per driver. The handler runs at interrupt time with interrupts off: keep it
short. In the test machine a tick was about 32 ms (62 calls in 2 seconds).

**File at INIT.** `ow32_read_file(path, buffer, size, &got)` from the INIT request only. Use a full path, and put the
`DEVICE=` line where that drive is already accessible. The core cannot be entered at INIT: pass the data to it in a
later request. Base device drivers (`BASEDEV=`, `IFS=`) cannot use it.

## Install

Build from the project root (`compile_wat.cmd`); the driver is `bin\kitsvc\ow32svc.sys`. Back up `CONFIG.SYS`, copy
the driver to `C:\OW32` and add, **on a line of its own** (look whether your file ends with a line break):

```text
DEVICE=C:\OW32\ow32svc.sys /F:C:\OW32\data.txt /V
```

`/F:` names the file to read (the first 1024 bytes are kept). Reboot. To undo it, restore the backup.

## Test

```text
cd samples\kitsvc\test
compile_gcc.cmd                  (builds rttest.exe and svctest.exe with GCC 9)
rttest.exe                       (the runtime against the C library; needs no driver)
svctest.exe C:\OW32\data.txt     (needs the driver; name the file given with /F:)
```

`rttest` compiles `kit\ow32rt.c` with GCC; the driver uses the same source compiled by Open Watcom.

## Not tested

- Several processors, and a real computer.
- A file that is missing or on a drive that is not accessible yet (the error code is kept and `svctest` reports a
  difference).
- Changing the timer's period while it runs, and stopping it while a call is under way on another processor.
- `ow32_snprintf` inside the driver was used with one format; the other formats were checked only in `rttest`.
