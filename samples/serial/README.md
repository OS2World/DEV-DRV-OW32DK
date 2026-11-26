# OW32DK sample: serial port with hardware interrupts

`OW32SER.SYS` is a **test driver** for the 16550 UART of `COM1` (port `3F8h`, interrupt 4). It shows a real hardware
interrupt handled by a 32-bit core. It is not a serial driver for use: do not load it where `COM.SYS` or another driver
uses the port. It claims the interrupt only while the device `OW32SER$` is opened with the open request below, never at
boot.

## How it works

- `irq.asm`: DevHelp `SetIRQ` (not shared), the 16-bit interrupt handler, `EOI`, `UnSetIRQ`. The handler saves all
  registers, calls the core with `CALL32I` (`kit\intr.asm`), and if the core says the UART caused the interrupt it
  acknowledges it (`EOI`) and returns with carry clear, otherwise with carry set.
- `core32.c`: programs the chip (115200 baud, 8N1), handles "data received", "transmitter empty", line and modem
  status events until the chip has nothing pending, and keeps 8 KB send and receive buffers. If many events in a row
  move no data, it switches the chip's interrupts off rather than loop for ever at interrupt time.
- Task-time access to the buffers and the chip is under a spinlock; the handler runs with interrupts off. That is
  enough on **one processor** only.

## Requests (generic IOCtl, category `A7h`)

| Function | Parameter | Data | Meaning |
|---|---|---|---|
| 1 | one byte of flags: 1 = UART loopback, 2 = FIFOs off, 4 = one byte per transmit interrupt | none | claim the interrupt and open the chip |
| 2 | none | none | close the chip and release the interrupt (also done on the last close of the device) |
| 3 | the bytes to send | a ULONG: bytes queued | send |
| 4 | a ULONG: bytes returned | buffer | receive what has arrived (does not wait) |
| 5 | none | counters | interrupt and byte counters |

## Test

```text
cd samples\serial\test
compile_gcc.cmd
run_tests.cmd
```

`sertest.exe` first shows what each loopback setup returns, then: 3000 bytes through the loopback with the FIFOs off;
200 rounds of 500 bytes, closing and reopening the port every 20 rounds; 4000 bytes sent with the FIFOs on while the
port is not connected, counting one transmit interrupt for each 16 bytes; and a check that no interrupt arrives after
the port is closed. The last line is `RESULT: all good (0 bad)` when everything passed.

## What the VM showed

On the VirtualBox test VM (about 98,000 interrupts): all data correct with the FIFOs off; **with the FIFOs on, the
loopback returned wrong data** (extra zero bytes, and at 16 bytes per interrupt some bytes missing). The receive code
reads while the chip reports data waiting, as usual, so this is most likely the emulated UART; it has not been checked
on real hardware. Sending with the FIFOs on worked. A few interrupts were not claimed (the chip had nothing pending).

## Not done

One user at a time: the send and receive requests use one temporary buffer each, which a second request can change
while the first waits. No waiting (the test polls), no modem control, no line settings, no shared interrupt, no hardware flow control, not
tested on real hardware or several processors.
