# OW32DK sample: RAM disk (block device driver)

`OW32RAM.SYS` adds a drive letter that holds an 8 MB FAT disk in memory. It is empty after every restart.

The 16-bit part (`ram16.c`) handles the block device requests; the 32-bit core (`core32.c`) owns the disk: on the
first disk request it allocates 8 MB of fixed kernel memory (not possible at startup, which runs in ring 3), formats
it as FAT12 with 4 KB clusters and the label `OW32RAM`, and then copies sectors.

| Request | What happens |
|---|---|
| INIT | returns one unit and its BIOS parameter block; with `/V` prints the drive letter |
| media check | "changed" once, then "unchanged" |
| build BPB | the core sets up the disk |
| read, write | the physical buffer address is mapped with `PhysToVirt` (`kit\physvirt.asm`) in windows of 32 KB, each copied by the core |
| generic IOCtl, category `08h`, function `63h` | the device parameters (the BPB, 512 cylinders, fixed disk) |
| generic IOCtl, category `A6h`, function 1 (on a DASD handle) | counters: read and write requests and sectors that went through the driver |
| removable media | not removable |
| open, close, reset media, logical drive map, shutdown | accepted |

Build from the project root (`compile_wat.cmd`); the driver is `bin\ramdisk\ow32ram.sys`.

## Install

1. Back up `CONFIG.SYS` and know how to restore it: a bad disk driver can stop the boot.
2. Copy `ow32ram.sys` somewhere (for example `C:\OW32`).
3. Add `DEVICE=C:\OW32\OW32RAM.SYS [/V /Q /W /AA]` and reboot. The new drive takes the next free letter for block
   devices (on the test VM it became `U:`); check that nothing else expects that letter.

## Test

```text
cd samples\ramdisk\test
compile_gcc.cmd        (builds ramtest.exe with GCC 9; log: compile_gcc.log)
run_tests.cmd          (log: run_tests.log)
```

`ramtest.exe` finds the drive by its label and checks the file system (FAT) and its geometry, the device parameters and
a raw 64 KB read of the first sectors. Three times it writes one 4 MB file and 24 smaller files in a new directory
(in pieces of 200 KB, larger than one `PhysToVirt` window), reads them back, and deletes them and checks the free
space (the last round stays on the disk). It then compares the driver's counters with the data written, so it is clear
that the data went through the driver and not only the file system cache, and runs `CHKDSK`. It removes what an
earlier run left on the disk. The last line is `RESULT: all good (0 bad)` when everything passed.

## Known limits

- Fixed size of 8 MB; no parameter for it yet.
- One request at a time (the kernel calls the strategy routine serially); no locking.
- The memory is never freed.
- Tested on the VM only (one virtual CPU). `CHKDSK` was run without `/F`.
