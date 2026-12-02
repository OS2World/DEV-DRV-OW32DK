# OW32DK sample: a network adapter with DMA and a PCI interrupt (AMD PCnet-PCI II)

`OW32PCN.SYS` is a real network adapter driver with a 32-bit core. It drives the **AMD PCnet-PCI II (Am79C970A)**
controller that VirtualBox offers as an adapter type. TCP/IP binds it like any other card; frames are sent and received
by the card through **DMA rings**, and the card's **PCI interrupt** announces them. It puts together what the other
samples show one at a time: the NDIS MAC (`samples\ndis`), PCI configuration, bus mastering and descriptor rings
(`samples\pcidma`), and a hardware interrupt (`samples\serial`).

It is a teaching sample, not a network driver for use. It is built with OW32DK and Open Watcom only. Register facts
come from AMD's data sheet *Am79C970A PCnet-PCI II*, publication 19436; the interface rules are those of the 3Com and
Microsoft LAN Manager *Network Driver Interface Specification 2.0.1*.

| Field | Details |
|---|---|
| Device | `OW32PCN$` |
| Tested | ArcaOS 5.1.2 virtual machine (VirtualBox), one processor, 2026-12-01: boots with TCP/IP bound; `ping` to the VirtualBox NAT gateway through the card, 20 pings each of 8, 100, 500, 1000 and 1472 data bytes without a loss, and six pings of 1472 bytes at the same time (540 requests, no loss); every frame was received by an interrupt. See "Not tested". |
| Interface rules | NDIS 2.0.1 |

## How it is split

| File | Part | What it does |
|---|---|---|
| `src\pcn16.c` | 16-bit | INIT and registration with `PROTMAN$`, the bind, the entry points the protocol calls, **every call into the protocol** |
| `src\hdr.asm` | 16-bit | device header; the table of entry points, filled in by the loader with kernel code selectors |
| `src\irq.asm` | 16-bit | the card's interrupt handler (calls `CALL32I`, then EOI) and the `SetIRQ` / `UnSetIRQ` DevHelp calls |
| `src\nictimer.asm` | 16-bit | a slow timer that only picks up frames the interrupt handler could not indicate |
| `src\core32.c` | 32-bit | PCI scan, the card's registers, the DMA block, the descriptor rings, the interrupt work |
| `src\pcn.h` | both | the mailbox, the operations, the counters |
| `src\pcnet.h` | 32-bit | the card's registers and descriptor bits |
| `src\ndis.h` | 16-bit | NDIS structures (from our NDISWDG sample) |
| `test\pcnstat.c` | ring 3 | shows the driver's counters |

## What happens

**Bind (task time).** TCP/IP binds the driver, normally during system start. In this order:

1. `OP_SETUP` (the core): find the card on the PCI bus, allocate 40 KB of resident contiguous memory
   (`KernVMAlloc` with `OW32_VMA_FIXED | OW32_VMA_CONTIG`), read the station address from the card's address PROM,
   load the card's initialization block, turn bus mastering on, and save the stack selector for interrupt time
   (`OW32_INTERRUPT_SETUP`). The card is initialized but **not started**.
2. `SetIRQ` (shared) for the card's line. If it fails, `OP_ABORT` stops the card and takes bus mastering away again.
3. `OP_START`: the card is started with its interrupt enabled. The order matters: the line is level triggered, and a
   card that interrupts before a handler is registered would keep the line asserted.

**The DMA block.** One block holds the initialization block, a receive ring of 16 descriptors with 16 buffers of
1536 bytes, and a transmit ring of 8 descriptors with 8 buffers. The card reads and writes them by DMA, so the
descriptors hold **physical** addresses. The core fills a descriptor and gives it to the card by setting the OWN bit
last; the card clears OWN when it is done.

**Transmit.** `TransmitChain` gathers the frame (immediate data and up to eight blocks; TCP/IP used physical
addresses) into the mailbox and calls `CALL32I(OP_TX)`. The core copies it into the next free transmit buffer, hands
the descriptor to the card and writes the card's "transmit demand" bit. The call returns `SUCCESS` at once because
the data has been copied. If all eight descriptors are still with the card, it returns `OUT_OF_RESOURCE`; this never
happened in the tests.

**Receive.** The card stores a frame in the next receive buffer and raises its interrupt. The handler in `irq.asm`
calls `CALL32I(OP_IRQ)`: the core reads CSR0, says "not mine" if the card has nothing pending (the line may be shared),
and otherwise acknowledges the flags. The handler then does the end of interrupt and calls `nicIrq`, which takes the
frames out of the core one at a time (`OP_RXNEXT` copies the frame, without its 4-byte checksum, out of the receive
buffer and gives the descriptor back to the card) and indicates each with `ReceiveLookahead`, then
`IndicationComplete`.

**The core never calls the protocol.** Everything crosses through the mailbox, as in the NDIS sample.

## Things that are easy to get wrong

- **IENA is an ordinary bit.** Every write to CSR0 must carry it, or the write switches the card's interrupt off.
- **RAP is shared.** Task time code and the interrupt handler both select registers through RAP; the handler saves
  and restores it. All calls into the core after the start go through `CALL32I`, which runs one caller at a time with
  interrupts off, so no lock of our own is needed.
- **The owner bit last.** Fill in the whole descriptor, then set OWN.
- **A drain can collide with the next interrupt.** A new interrupt may arrive while a frame is being indicated. The
  indication loop runs once at a time; the interrupt that finds it busy leaves the frame in the ring, and the loop (or,
  at the latest, the slow timer) takes it. `pcnstat` shows how often the handler found the loop busy (it did a few
  times in the tests, and the timer never had to deliver a frame).
- **Boot time.** The bind happens during system start, before the card is started. See "Interrupt time" in
  [doc/ARCHITECTURE.md](../../doc/ARCHITECTURE.md).

## Install

Build from the project root (`compile_wat.cmd`); the driver is `bin\pcnet\ow32pcn.sys`. **A network driver that fails
can stop the boot, and its setup edits the file that holds your network settings.** Use a virtual machine, take a
snapshot, back up both files, and be sure you can reach a command prompt with Alt+F1 at boot.

1. Give the virtual machine a spare adapter of type **PCnet-PCI II (Am79C970A)**. Do not use the adapter that
   carries your network.
2. Back up `CONFIG.SYS` and `\IBMCOM\PROTOCOL.INI`.
3. Copy `ow32pcn.sys` to `C:\OW32`.
4. `CONFIG.SYS`: add `DEVICE=C:\OW32\ow32pcn.sys /V` after the `PROTMAN.OS2` line.
5. `PROTOCOL.INI`: add this section

   ```text
   [OW32PCN_NIF]

      DriverName = OW32PCN$
   ```

   and add `OW32PCN_NIF` at the **end** of the `Bindings` line of `[TCPIP_NIF]`, after your real card, so that the
   real card stays `lan0`. For example `Bindings = MMLEM_NIF,OW32PCN_NIF`.
6. Reboot.

To undo it, restore the two backups. If the section is missing the driver prints a message at boot and does not stay
loaded; OS/2 then stops at `SYS1201 ... was not installed` and waits for Enter (seen in the tests). If no PCnet card is found the driver stays loaded but the bind fails (this case was not tried).

## Test

**Give the adapter a wire with someone on it.** In VirtualBox the adapter must be attached to something: with
"Not attached" the card sends but never receives (the emulated chip sees no link and drops every received frame,
see `samples\pcidma`). The simplest neighbour is VirtualBox's own **NAT**: its gateway answers ARP and ping. If the
machine's first adapter is also on NAT, give the second one its own network so that the two do not use the same
addresses (the virtual machine must be off for this): `VBoxManage modifyvm "<name>" --nic2 nat --natnet2 10.0.3.0/24`.
Then the gateway is `10.0.3.2`.

```text
ifconfig lan1 10.0.3.15 netmask 255.255.255.0
ping 10.0.3.2 1472 20
arp -a
cd samples\pcnet\test
compile_gcc.cmd        (builds pcnstat.exe with GCC 9)
pcnstat.exe            (the driver's counters)
```

`ping` sizes up to 1472 bytes work. The address set by `ifconfig` is gone after a reboot. When `ping` is started from
a ssh session it needs `ETC=C:/MPTN/ETC` in its environment.

`pcnstat` should show the same number of frames received by the card as indicated by the driver, no bad frames, no
ring-full count and no error flags, and receive frames counted under "from the interrupt".

## Not tested, and not there

- **Several processors.** The core relies on `CALL32I` serializing its callers; one virtual processor was used. No
  computer with a PCnet card and four processors was available.
- **A real PCnet card.** The register facts are those of the data sheet; only the VirtualBox emulation was tried.
- `TransferData`: TCP/IP always took the data from the lookahead buffer, so this path never ran (as in the NDIS sample).
- Long and fragmented traffic: `ping` sizes above 1472 (fragments), TCP, UDP streams. Only ARP and ICMP echo went
  through the card.
- A full transmit ring (`OUT_OF_RESOURCE`) and a full receive ring (the card's MISS flag): the counters stayed at zero.
- Frames split over several buffers, station address changes (refused), multicast (the filter stays empty), and
  promiscuous mode.
- Link changes (cable out, in), the card's error interrupts, and unloading the driver (it cannot be unloaded).
- Memory above 4 GB: the descriptors hold 32-bit addresses.

## Sources and license

BSD 3-clause. INIT, the registration and the bind follow our `NDISWDG` sample; the card code follows our PCI and DMA
sample. See [doc/PROVENANCE.md](../../doc/PROVENANCE.md).
