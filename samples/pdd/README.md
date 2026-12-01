# OW32DK sample: character device driver

`OW32PDD.SYS` registers the character device `OW32DK$`. The 16-bit part handles the request packets; the 32-bit core
does the work.

| Request | What the core does |
|---|---|
| read | returns the text `Hello from the OW32DK 32-bit core.` (cut to the size asked for) |
| write | counts the bytes and adds them up (checksum) |
| generic IOCtl, category `0xA6`, function 1 | returns a signature, the pointer size (4), the counters and values from the core's own 32-bit globals (a call counter, an initialized value and the check of an 80 KB array) and the state of its kernel memory and locks (1 MB block, spinlock counter, mutex) and the result of calls down into 16-bit code (an echo, and DevHelp `VirtToLin` compared with `KernSelToFlat`) |
| generic IOCtl, category `0xA6`, functions 3, 4, 5 | arm a timer handler (3: 16-bit counting only; 4: also calling the 32-bit core at interrupt time) and disarm it (5) |
| generic IOCtl, category `0xA6`, function 6 | the timer counters |
| generic IOCtl, category `0xA6`, function 7 | a PCI scan (up to 32 devices on buses 0 to 7), read only |
| generic IOCtl, category `0xA6`, functions 8, 9 | the capability and version registers of the AHCI (8) or xHCI (9) controller, mapped and read only |
| generic IOCtl, category `0xA6`, function 2 | returns the parameter text in upper case (up to 128 bytes) |

Build from the project root (`compile_wat.cmd`); the driver is `bin\pdd\ow32pdd.sys`.

## Install

1. Back up `CONFIG.SYS`.
2. Copy `ow32pdd.sys` somewhere (for example `C:\OW32`).
3. Add `DEVICE=C:\OW32\OW32PDD.SYS [parameters]` and reboot.

## Parameters and boot messages

Messages follow the EDM2 "Suggestion for OS/2 and eComStation Drivers Arguments": quiet by default, every line starts
with `OW32PDD: `.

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

`pddtest.exe` opens `OW32DK$`, asks for information (a pointer size of 4 shows that the answer comes from 32-bit
code), converts a text to upper case, reads the message of the core (whole and 5 bytes), writes 4000 bytes and compares
the checksum the core computed, and then runs 2000 rounds of a read and an IOCtl. The last line is
`RESULT: all good (0 bad)` when everything passed.

`timertest.exe` (also built by `compile_gcc.cmd`) tests interrupt-time calls: the timer handler in 16-bit code only,
then calling the core, then the same while reads and IOCtls keep the core busy for 5 seconds; it always disarms the
timer. It needs about 15 seconds.

`sscheck.exe [seconds]` (also built by `compile_gcc.cmd`) checks that every processor runs `CALL32` calls on the same
stack selector, which `CALL32I` relies on (see "Interrupt time" in `doc\ARCHITECTURE.md`). It makes task-time calls
only, so on a computer with several processors run it **before** `timertest.exe` or `smptest.exe`. It ends with
`RESULT: all good`, `INCOMPLETE` (the calls did not reach every processor) or `BAD` (do not run the other two).

`smptest.exe [seconds]` calls probe requests (IOCtl functions `0Ah` to `12h`, which never use a request's data as an
address) from several threads, two for each processor: how many requests are inside the core at once and on which
processors; a counter under a spinlock and under a mutex; whether another request enters while one waits; that each
call keeps its own arguments across a wait; a mutex held across a wait; and the interrupt-time entry used by the threads while the
timer handler uses it too. See "Several requests at once" in
`doc\ARCHITECTURE.md` for what it showed.

`pcitest.exe [vbox]` prints the PCI scan and the AHCI and xHCI registers, checks them, and repeats map, read and
unmap 300 times. With `vbox` it also expects the devices of the VirtualBox test machine (adjust or leave out on other
hardware).
