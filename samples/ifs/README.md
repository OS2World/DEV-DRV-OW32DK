# OW32DK sample: file system with a 32-bit core

`SAMPLE32.IFS` registers the file system `SAMPLE32`. It is attached to a drive letter with `DosFSAttach` (no disk
needed) and serves one fabricated file, `BIG.BIN`, **6000 MB** long. It shows the reason to have a 32-bit core in a
file system: **files over 4 GB can be seeked, read and written with full 64-bit offsets**, which a 16-bit IFS cannot do
on the current ArcaOS kernel.

The 16-bit counterpart is [DEV-SAMPLE-DRV-FILESYS-WatcomIFS](https://github.com/OS2World/DEV-SAMPLE-DRV-FILESYS-WatcomIFS).

The data of `BIG.BIN` is generated: byte *o* is byte (*o* & 7) of the 64-bit number (*o* & ~7), so a reader can check
that the whole 64-bit offset reached the driver. Writes are accepted and discarded (position and size follow them).

Build from the project root (`compile_wat.cmd`); the driver is `bin\ifs\sample32.ifs`.

## Install

1. Back up `CONFIG.SYS`.
2. Copy `sample32.ifs` somewhere (for example `C:\OW32`).
3. Add `IFS=C:\OW32\SAMPLE32.IFS [parameters]` and reboot.

## Parameters and boot messages

Quiet by default, every line starts with `SAMPLE32: `. `/V` version and build date, `/Q` no messages, `/W` wait for a
key, `/AA` beep.

## Test

```text
cd samples\ifs\test
compile_gcc.cmd        (builds bigtest32.exe and fsc32.exe with GCC 9; log: compile_gcc.log)
run_tests.cmd          (log: run_tests.log; needs drive letter Y: free)
```

`fsc32.exe` calls `DosFSCtl` function `0x8001`: the return code `1246` (`0x04DE`) means the 32-bit core ran.
`bigtest32.exe` attaches a drive and checks `DosQueryFSInfo`, `DosQueryPathInfo`, `DosFindFirst` / `DosFindNext` (four
record levels), `DosOpenL`, `DosQueryFileInfo`, seeks at 2, 4, 5 and 6 GB (absolute, relative, from the end,
negative), reads with a pattern check (including a read cut short at the end of the file) and a write at 5 GB. The
last line is `RESULT: all good (0 bad)` when everything passed.

## What is implemented

| Entry point | Where | What it does |
|---|---|---|
| `FS32_ATTRIBUTE` (= `FS_ATTRIBUTE`) | data | remote-style file system (`FSA_REMOTE`) that understands files over 2 GB (`FSA_LARGEFILE`); exporting it makes the kernel use the 32-bit entry points |
| `FS32_CHGFILEPTRL`, `FS32_READ`, `FS32_WRITE` | 32-bit core | native: flat pointers, 64-bit offsets |
| `FS32_READFILEATCACHE`, `FS32_RETURNFILECACHE` | 32-bit core | "not supported" (the kernel falls back to read and write) |
| `FS_FILEINFO`, `FS_PATHINFO`, `FS_FSINFO`, `FS_FINDFIRST` | 16-bit stub, work in the 32-bit core | information and directory calls through `CALL32` |
| `FS_ATTACH`, `FS_OPENCREATE`, `FS_CLOSE`, `FS_FINDNEXT`, `FS_FINDFROMNAME`, `FS_FINDCLOSE`, `FS_FSCTL` (0x8001) | 16-bit | attach and open the one file; the directory has one entry; the self-test |
| all other `FS_*` | 16-bit | "not supported" (a few notifications such as `FS_SHUTDOWN` succeed) |

## Known issues

- One fabricated file and a one-entry root directory. No create, delete, rename or directories; no real storage.
- `FS_MPSAFEFLAGS2` is not exported. This sample has not been tested with several requests at once, and the 32-bit core
  does no locking: see "Several requests at once" in `doc\ARCHITECTURE.md`.
- `FS_INIT` runs in ring 3, so there is no 32-bit initialization at boot.
