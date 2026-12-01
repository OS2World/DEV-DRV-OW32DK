# OW32DK sample: PCI configuration, bus-master DMA and a shared PCI interrupt

`OW32DMA.SYS` shows what a driver with a 32-bit core needs to run a real PCI device that moves data by itself:
find the device on the bus, let it become a bus master, give it contiguous memory that it reads and writes by DMA, and
handle its interrupt. The device is the **AMD PCnet-PCI II (Am79C970A)** network controller, which VirtualBox offers
as an adapter. The driver is **not a network driver**: it never connects to a network. It uses the card's *internal
loopback*, so every frame that it sends comes straight back into the card's own receiver, and checks that the card
stored the same bytes in memory.

It is a teaching sample for a spare device in a virtual machine. Do not load it on a computer whose PCnet card (or
a card with the same PCI id, `1022:2000`) is in use.

| Field | Details |
|---|---|
| Device | `OW32DMA$` (generic IOCtl, category `0xAB`) |
| Tested | 2026-12-01, ArcaOS 5.1.2 in VirtualBox 7.2 with one virtual processor, the card as the second adapter ("Am79C970A", **attached to an internal network**: see below). Never tried on real hardware or on several processors. |
| Register facts | AMD Am79C970A data sheet, publication 19436 (the descriptor and initialization block layouts, CSR0, CSR4, CSR15, BCR20, the loopback modes) |

## What it does, in three steps

| Step | IOCtl | What it shows |
|---|---|---|
| 1 | `0x01` | Find the card (PCI configuration reads), read its I/O base and interrupt line, read the address PROM and the chip identification (CSR88 and CSR89), reset it. The card is not allowed to touch memory. |
| 2 | `0x02` | Turn bus mastering on (a write to the PCI command register), build the initialization block and two descriptor rings in contiguous memory, send frames of 60 to 1514 bytes through the internal loopback and compare what the card stored. The 32-bit core **polls** the descriptors. |
| 3 | `0x03` | The same, but the core waits for the card's **interrupt**. The handler counts the transmit and receive interrupts. |

## How it is split

| File | Part | What it does |
|---|---|---|
| `src\dma16.c` | 16-bit | the IOCtl entry; for step 3 the order of `OP_IRQPREP`, `SetIRQ` and the test |
| `src\irq.asm` | 16-bit | the interrupt handler (calls `CALL32I`, then EOI) and the `SetIRQ` / `UnSetIRQ` DevHelp calls |
| `src\hdr.asm`, `src\tail.asm`, `src\drvinit.h` | 16-bit | device header, segment layout, INIT (same as the other samples) |
| `src\core32.c` | 32-bit | PCI access, the DMA block, the card's registers, descriptors, `core_interrupt` |
| `src\dma.h` | both | register bits, descriptor bits, the request structures |
| `test\dmatest.c` | ring 3 | runs the three steps (built with GCC 9; `compile_gcc.cmd`) |

## Things worth copying

- **DMA memory.** `KernVMAlloc(8192, OW32_VMA_FIXED | OW32_VMA_CONTIG, ...)` returns a resident, physically
  contiguous block and its physical address. The card gets physical addresses; the core reads and writes the same
  bytes through the linear address with `volatile` accesses. Hand a descriptor to the card by writing every other
  field first and the OWN bit last.
- **Bus mastering.** Set bit 2 of the PCI command register, and write the status half of that dword as ZEROs: writing
  ONEs to status bits clears them (`ow32_pci_write32` in `kit\ow32pci.h` says so). The test turns it on only while it
  runs, and puts the old value back.
- **Card register access** goes through two I/O ports (RAP selects the register, RDP reads or writes it). A register
  access at task time and an interrupt can interleave, so the handler **saves and restores RAP**.
- **The CSR0 trap.** The interrupt-enable bit of CSR0 (`IENA`) is an ordinary bit: *every* write to CSR0 must carry it,
  or the write turns the interrupt off. The first version of this sample wrote `TDMD` alone and never saw an
  interrupt, although `SetIRQ` had succeeded.
- **A shared PCI interrupt.** The line is level triggered and may be shared: `SetIRQ` with the shared flag, and the
  handler returns "not mine" (carry set) when the card has nothing pending. `core_interrupt` acknowledges the card by
  writing the flags it saw back as ONEs.
- **Order for interrupts.** The core saves the interrupt stack selector (`OW32_INTERRUPT_SETUP`) first, then the
  16-bit part registers the handler, and only then is the card allowed to interrupt. See "Interrupt time" in
  [doc\ARCHITECTURE.md](../../doc/ARCHITECTURE.md).
- **A stopped card.** The test always ends with STOP (which also turns the interrupt off), then restores the PCI
  command register.

## Install and test

Build from the project root (`compile_wat.cmd`); the driver is `bin\pcidma\ow32dma.sys`. Use a virtual machine
that has a PCnet adapter, and a snapshot before the first try.

1. `CONFIG.SYS`: add `DEVICE=C:\OW32\ow32dma.sys /V`, and reboot. Nothing touches the card until a program asks.
2. Build the test program (`samples\pcidma\test\compile_gcc.cmd`) and run `dmatest.exe`. An optional first argument
   is the station address that the card must report (12 hexadecimal digits).

The expected output ends with `3: the same with the card's interrupt`, `50 frames, 0 failed; interrupts handled: 50
(transmit 50, receive 50)` and `RESULT: all good (0 bad)`.

**The adapter must be attached to something.** If it is set to "Not attached" in VirtualBox, the transmit
completes but the card never receives its own frame, even in loopback (stage "descriptors never handed back", the
receive descriptor still owned by the card): the emulated chip treats an adapter without a network driver as having
no link and drops every received frame. Attach it to "Internal Network" (nothing else needs to be on it), and restart
the guest. A restored state or a network change also keeps the emulated cable down for a few seconds.

## Not tested, and not there

- Real hardware, and any other PCI card: the register facts are those of one device.
- Several processors: a task-time access to the card's registers can still be interrupted on another processor
  between the RAP and the RDP access. The sample would need a lock that the interrupt handler also respects.
- A handler that is unregistered: `SetIRQ` is called once and kept; the card is quiet (STOP) when no test runs.
- Interrupts for anything other than a completed transmit and receive; errors only count as "other".
- Real traffic: the card never transmits to the network, and receive uses a single buffer per frame.
- Memory above 4 GB and descriptors that chain several buffers.

## Sources and license

BSD 3-clause. The device facts come from the AMD data sheet named above. `irq.asm` follows the serial sample.
See [doc\PROVENANCE.md](../../doc/PROVENANCE.md).
