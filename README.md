# OW32DK - Open Watcom 32-bit Driver Kit for OS/2 and ArcaOS

A small, open kit for writing OS/2 drivers with a **32-bit core**, using only **Open Watcom 2**. No IBM DDK, no
third-party driver kit and no extra libraries are needed to build it.

A driver built with it is one mixed module: a thin 16-bit part, because the kernel still calls drivers through
16-bit interfaces, and a flat 32-bit C core. The kit supplies the transition between them.

| Field | Details |
|---|---|
| Version | 0.10 (first step: the thunk and one sample) |
| Status | Early. The character device sample works. See "What the kit does not do yet". |
| Tested on | ArcaOS 5.1.2 virtual machine (VirtualBox), kernel 14.204 SMP running on one virtual CPU, 2026-11-25. No real hardware. |
| License | BSD 3-clause, see [LICENSE](LICENSE). It can be used in GPL and in other drivers. |
| Authors | OS2World (2026) |
| Original source | New work; the 16-bit device header and message code of the sample start from the BSD sample `NDISWDG`. See [doc/PROVENANCE.md](doc/PROVENANCE.md). |
| Build tools | Open Watcom 2.0 (`wcc`, `wcc386`, `wasm`, `wlink`, `wmake`). GCC 9 for OS/2 only for the test program. |

## What is in the kit

| Path | Content |
|---|---|
| `kit\thunk.asm` | `CALL32`: from 16-bit ring 0 code into the 32-bit core and back |
| `kit\ow32dk.h` | the call record, `CALL32` for the 16-bit side, the entry of the core and the kernel (KEE) services for the 32-bit side |
| `samples\pdd\` | `OW32PDD.SYS`, a character device (`OW32DK$`) whose read, write and two control requests are done by the 32-bit core |
| `doc\` | architecture and rules, provenance, changes |

A file system sample that uses the same technique, with files over 4 GB, is in
[DEV-SAMPLE-DRV-FILESYS-WatcomIFS32](https://github.com/OS2World/DEV-SAMPLE-DRV-FILESYS-WatcomIFS32).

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

From the project root on ArcaOS:

```text
compile_wat.cmd
```

It sets the Watcom environment, runs `wmake -f Makefile.wat`, prints `OK: bin\pdd\ow32pdd.sys` with its size (or
`FAILED:`) and writes `compile.log`. `compile_wat.cmd clean` removes the build output.

## Install the sample

1. Back up `CONFIG.SYS` and know how to restore it: a bad driver can stop the boot (reset, Alt+F1, copy the backup
   over `C:\CONFIG.SYS`).
2. Copy `bin\pdd\ow32pdd.sys` somewhere (for example `C:\OW32`).
3. Add `DEVICE=C:\OW32\OW32PDD.SYS [parameters]` to `CONFIG.SYS` and reboot.

## Parameters and boot messages of the sample

Boot messages follow the EDM2 "Suggestion for OS/2 and eComStation Drivers Arguments": quiet by default, every line
starts with `OW32PDD: `.

| Parameter | Effect |
|---|---|
| `/V` | print the version and build date |
| `/Q` | no messages at all |
| `/W` | wait for a key after the messages |
| `/AA` | beep when the driver loaded |

Only `/V` was run on the VM.

## Test

```text
cd samples\pdd\test
compile_gcc.cmd        (builds pddtest.exe with GCC 9; log: compile_gcc.log)
run_tests.cmd          (log: run_tests.log)
```

`pddtest.exe` opens `OW32DK$`, asks for information (the answer shows a pointer size of 4, so it comes from 32-bit
code), converts a text to upper case through an IOCtl, reads the message of the core (whole and 5 bytes), writes 4000
bytes and compares the checksum the core computed, and then runs 2000 rounds of a read and an IOCtl. The last line is
`RESULT: all good (0 bad)` when everything passed.

## What the kit does not do yet

- **Writable global variables in the 32-bit core.** Data segments of the 32-bit compiler would not stay in memory
  after initialization. Constants work (`wcc386 -zc` puts them in the code segment); keep state in the 16-bit data
  segment and pass its address, as the sample does.
- **Kernel driver services (DevHlp) from 32-bit code**, memory allocation and locks. The sample's only DevHelp call,
  `PhysToVirt`, is made in 16-bit code.
- **Interrupts, PCI and memory-mapped hardware.** Not tried.
- **Several callers at once.** The sample keeps one call record and does no locking. It was tested from one program
  on one virtual CPU.
- **Initialization in 32-bit code.** The `INIT` request runs in ring 3; the core cannot be entered from it.

## Links

- [doc/ARCHITECTURE.md](doc/ARCHITECTURE.md), [doc/CHANGES.md](doc/CHANGES.md), [doc/PROVENANCE.md](doc/PROVENANCE.md)

## Changelog

- 0.10 (2026-11-25): first release: the thunk, the header and the character device sample.
