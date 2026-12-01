# OW32DK sample: network adapter driver (NDIS 2.0.1 MAC)

`OW32NIC.SYS` is a network adapter driver with a 32-bit core, **without any hardware**. TCP/IP binds it like a real
card and sees a second interface. On the other side of its pretend wire there is one neighbour, made by the core: it
answers ARP requests for `10.99.99.2` and ICMP echo requests sent to it. So `ping` works through the whole TCP/IP
stack, and you can read and change a complete send and receive path without risking a real network card.

It is a teaching sample, not a network driver for use. It is built with OW32DK and Open Watcom only.

| Field | Details |
|---|---|
| Device | `OW32NIC$` |
| Tested | ArcaOS 5.1.2 virtual machine (VirtualBox), one processor, 2026-12-01: three boots in a row with TCP/IP bound; `ping` with 8 to 1472 data bytes (a full 1514-byte frame), 200 pings of 1472 bytes without a loss. The same day on a computer with four logical processors, with the sample as the third adapter (`lan2`): three starts and the same pings. See "Not tested". |
| Interface rules | 3Com/Microsoft LAN Manager Network Driver Interface Specification 2.0.1 |

## How it is split

| File | Part | What it does |
|---|---|---|
| `src\nic16.c` | 16-bit | INIT and registration with `PROTMAN$`, the bind, the entry points the protocol calls, and **every call into the protocol** |
| `src\hdr.asm` | 16-bit | device header; the table of entry points, filled in by the loader with kernel code selectors |
| `src\nictimer.asm` | 16-bit | the timer handler that stands in for the card's interrupt |
| `src\core32.c` | 32-bit | the pretend wire: ARP, ICMP echo, the receive queue, counters |
| `src\nic.h` | both | the mailbox, the operations, the counters |
| `src\ndis.h` | 16-bit | NDIS structures (from our NDISWDG sample, with the buffer descriptors added) |

**The core never calls the protocol.** It only queues what has arrived; the 16-bit part takes it out and indicates it
after the core has returned. The protocol may then send from inside the indication.

**Passing frames.** `CALL32I` takes only an operation number. The 16-bit part puts the frame into a *mailbox* in its
data segment, under a small lock with interrupts off, and then calls. The core finds the mailbox through a flat address
that it saves once, at task time, when the protocol binds, so nothing has to be converted at interrupt time.

**Sending.** `TransmitChain` gathers the frame (immediate data and up to eight blocks) into the mailbox, calls
`CALL32I(OP_TX)` and returns `SUCCESS`: the data has been copied, so there is no `TransmitConfirm`. On the test
system TCP/IP described the blocks with **physical** addresses; the driver maps them with `PhysToVirt`, with
interrupts off. Blocks with GDT pointers are accepted too.

**Receiving.** The timer handler takes frames from the core and calls `ReceiveLookahead` with the whole frame as
lookahead, then `IndicationComplete`. `TransferData` copies from the same buffer.

**The interrupt stack rule.** The protocol can bind during system start, and the timer runs from that moment.
`OW32_INTERRUPT_SETUP()` therefore runs in the core during the bind, before the timer is armed. See "Interrupt time"
in [doc/ARCHITECTURE.md](../../doc/ARCHITECTURE.md).

## Install

Build from the project root (`compile_wat.cmd`); the driver is `bin\ndis\ow32nic.sys`. **A network driver that fails
can stop the boot, and its setup edits the file that holds your network settings.** Back up both files first, and be
sure you can reach a command prompt with Alt+F1 at boot.

1. Back up `CONFIG.SYS` and `\IBMCOM\PROTOCOL.INI`.
2. Copy `ow32nic.sys` to `C:\OW32`.
3. `CONFIG.SYS`: add `DEVICE=C:\OW32\ow32nic.sys /V` after the `PROTMAN.OS2` line (`/V` shows the version).
4. `PROTOCOL.INI`: add this section

   ```text
   [OW32NIC_NIF]

      DriverName = OW32NIC$
   ```

   and add `OW32NIC_NIF` at the **end** of the `Bindings` line of `[TCPIP_NIF]`, after your real card, so that the
   real card stays `lan0`. For example `Bindings = MMLEM_NIF,OW32NIC_NIF`.
5. Reboot.

To undo it, restore the two backups. If the section is missing the driver prints a message at boot and does not stay
loaded.

## Test

With a real card as `lan0`, the sample is `lan1`. Use an address range that your network does not use:

```text
ifconfig lan1 10.99.99.1 netmask 255.255.255.0
ping 10.99.99.2 56 5
arp -a
cd samples\ndis\test
compile_gcc.cmd        (builds nicstat.exe with GCC 9)
nicstat.exe            (the driver's counters)
```

`ping` sizes up to 1472 bytes work. Larger ones are split into fragments, which the pretend neighbour does not put
together, so they get no answer. The address set by `ifconfig` is gone after a reboot. Replies take about 30 ms
because they wait for the next timer tick.

## Not tested, and not there

- `TransferData`: TCP/IP always took the data from the lookahead buffer in these tests, so this path never ran.
- `ReceiveChain` is not used. There is no hardware, no interrupt line and no DMA.
- Only ARP and ping traffic was sent through the adapter.
- Several processors: one computer with four logical processors only (three starts with TCP/IP bound, `ping`).
- GDT pointers in transmit blocks: TCP/IP used physical addresses only.
- Station address changes, multicast lists and statistics requests are accepted or refused without effect.
- The driver cannot be unloaded, and its timer is never removed.

## Towards a real adapter

Replace `core32.c` with the card's registers and rings, and `nictimer.asm` with the card's interrupt handler (see
`samples\serial` for `SetIRQ` and `EOI`). Ideas for the receive path and the interrupt handler can be found in
`DRV-NET-MT7922` by Sigurd Fastenrath (BSD 2-clause); no code of it is used here.

## Sources and license

BSD 3-clause. INIT, the registration and the bind follow our `NDISWDG` sample. See
[doc/PROVENANCE.md](../../doc/PROVENANCE.md).
