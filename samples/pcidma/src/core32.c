/*
 * core32.c - the 32-bit core of the PCI and DMA sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Step 1 (OP_PROBE): find the card and identify it.  Nothing is written to the PCI configuration space, and the
 * card is not allowed to touch memory.
 * Step 2 (OP_DMATEST): the card is allowed to be a bus master for a moment.  The core builds the card's
 * initialization block and descriptor rings in a block of contiguous memory, sends one frame through the card's
 * internal loopback (nothing reaches any network) and checks the frame that the card stores back by DMA.  It polls;
 * no interrupt is used yet.
 */
#include "dma.h"
#include "ow32pci.h"

#define ERR_FAILED   1

/* the interrupt stack of the kit (kit/intr.asm), and what the handler and the test share */
OW32_INTERRUPT_STACK;
static volatile unsigned long irqIo;            /* the card's I/O base while its interrupt is enabled, else 0 */
static volatile unsigned long irqCalls, irqTint, irqRint, irqOther, irqCsr, irqAsked;

static ow32_spinlock lock;
static int started, ready, busy;

/* the block the card reads and writes by DMA (contiguous, resident, allocated at the first test) */
#define DMA_BYTES     0x2000
#define OFS_INIT      0x000             /* init block, 28 bytes, DWord aligned                          */
#define OFS_RXRING    0x040             /* two receive descriptors of 16 bytes                          */
#define OFS_TXRING    0x080             /* two transmit descriptors of 16 bytes                         */
#define OFS_TXBUF     0x100
#define OFS_RXBUF0    0x700
#define OFS_RXBUF1    0xD00
#define BUF_BYTES     0x600
static unsigned char *dmaLin;
static unsigned long dmaPhys;

static unsigned long PciRead(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg)
{
    unsigned long v;

    KernAcquireSpinLock(&lock);
    v = ow32_pci_read32(bus, dev, fn, reg);
    KernReleaseSpinLock(&lock);
    return v;
}

static int FindCard(struct ow32_dmaprobe *p)
{
    unsigned long bus, dev, fn, funcs, id;

    for (bus = 0; bus < 8; bus++) {
        for (dev = 0; dev < 32; dev++) {
            id = PciRead(bus, dev, 0, 0x00);
            if ((id & 0xFFFFUL) == 0xFFFFUL) continue;
            funcs = (PciRead(bus, dev, 0, 0x0C) & 0x00800000UL) ? 8 : 1;
            for (fn = 0; fn < funcs; fn++) {
                if (PciRead(bus, dev, fn, 0x00) != (PCNET_VENDOR | ((unsigned long)PCNET_DEVICE << 16))) continue;
                p->bus = bus; p->dev = dev; p->fn = fn;
                p->found = 1;
                return 1;
            }
        }
    }
    return 0;
}

static void PciWrite(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg, unsigned long value)
{
    KernAcquireSpinLock(&lock);
    ow32_pci_write32(bus, dev, fn, reg, value);
    KernReleaseSpinLock(&lock);
}

/* word I/O mode: register number into RAP, data through RDP */
static unsigned short ReadCsr(unsigned short io, unsigned short number)
{
    ow32_outw(io + IO_RAP, number);
    return ow32_inw(io + IO_RDP);
}

static void WriteCsr(unsigned short io, unsigned short number, unsigned short value)
{
    ow32_outw(io + IO_RAP, number);
    ow32_outw(io + IO_RDP, value);
}

static void WriteBcr(unsigned short io, unsigned short number, unsigned short value)
{
    ow32_outw(io + IO_RAP, number);
    ow32_outw(io + IO_BDP, value);
}

/* a read of port 80h takes about a microsecond on real hardware */
static void Delay(unsigned long n)
{
    while (n--) (void)ow32_inb(0x80);
}

static unsigned long Probe(struct ow32_call *c)
{
    static struct ow32_dmaprobe p;
    unsigned long i, bar;
    unsigned short io;

    if (c->a[1] < sizeof p) return ERR_FAILED;
    for (i = 0; i < sizeof p / 4; i++) ((unsigned long *)&p)[i] = 0;
    if (FindCard(&p)) {
        p.classRev = PciRead(p.bus, p.dev, p.fn, 0x08);
        p.command = PciRead(p.bus, p.dev, p.fn, 0x04) & 0xFFFFUL;
        bar = PciRead(p.bus, p.dev, p.fn, 0x10);
        i = PciRead(p.bus, p.dev, p.fn, 0x3C);
        p.irqLine = i & 0xFF;
        p.irqPin = (i >> 8) & 0xFF;
        p.ioBase = bar & ~3UL;
        p.ioUsable = (bar & 1) && (p.command & 1) && p.ioBase != 0 && p.ioBase < 0xFFE0UL;
        if (p.ioUsable) {
            io = (unsigned short)p.ioBase;
            for (i = 0; i < 16; i++)
                ((unsigned char *)p.aprom)[i] = ow32_inb(io + IO_APROM + i);
            (void)ow32_inw(io + IO_RESET);          /* software reset: the chip stops, word I/O mode */
            for (i = 0; i < 100; i++)
                (void)ow32_inb(0x80);               /* the reset takes about a microsecond */
            p.csr0 = ReadCsr(io, 0);
            p.csr88 = ReadCsr(io, 88);
            p.csr89 = ReadCsr(io, 89);
            p.partId = ((p.csr89 & 0x0FFFUL) << 4) | (p.csr88 >> 12);
            p.version = p.csr89 >> 12;
        }
    }
    return KernCopyOut(OW32_FLAT(c->a[0]), &p, sizeof p) ? ERR_FAILED : 0;
}

#define W32(base, ofs)  (*(volatile unsigned long *)((base) + (ofs)))

/* The part that runs with the card allowed to use the bus.  Returns the stage that failed, ST_OK if none. */
static unsigned long Exercise(struct ow32_dmatest *t, unsigned short io, const unsigned char *mac, int irqMode)
{
    unsigned char *tx = dmaLin + OFS_TXRING, *rx = dmaLin + OFS_RXRING;
    unsigned char *frame = dmaLin + OFS_TXBUF, *got = dmaLin + OFS_RXBUF0;
    unsigned long i, len = t->frameLen;

    /* the card reads and writes through 32-bit structures: "SWSTYLE 2" */
    WriteBcr(io, 20, BCR20_SWSTYLE2);
    WriteCsr(io, 4, ReadCsr(io, 4) | CSR4_APAD_XMT);

    /* initialization block: mode, ring sizes (log2 of two entries = 1), station address, no multicast, rings */
    W32(dmaLin, OFS_INIT + 0x00) = (t->mode ? t->mode : MODE_LOOPBACK) | (1UL << 20) | (1UL << 28);
    W32(dmaLin, OFS_INIT + 0x04) = mac[0] | ((unsigned long)mac[1] << 8) | ((unsigned long)mac[2] << 16) |
                                   ((unsigned long)mac[3] << 24);
    W32(dmaLin, OFS_INIT + 0x08) = mac[4] | ((unsigned long)mac[5] << 8);
    W32(dmaLin, OFS_INIT + 0x0C) = 0;
    W32(dmaLin, OFS_INIT + 0x10) = 0;
    W32(dmaLin, OFS_INIT + 0x14) = dmaPhys + OFS_RXRING;
    W32(dmaLin, OFS_INIT + 0x18) = dmaPhys + OFS_TXRING;

    /* receive ring: both descriptors belong to the card, each with a 1536-byte buffer */
    for (i = 0; i < 2; i++) {
        W32(rx, i * 16 + 0x00) = dmaPhys + (i ? OFS_RXBUF1 : OFS_RXBUF0);
        W32(rx, i * 16 + 0x08) = 0;
        W32(rx, i * 16 + 0x0C) = 0;
        W32(rx, i * 16 + 0x04) = MD1_OWN | MD1_ONES | ((0UL - BUF_BYTES) & MD1_BCNT);
    }
    for (i = 0; i < 8; i++) W32(tx, i * 4) = 0;             /* transmit ring: nothing to send yet */

    /* the frame: to ourselves, from a made-up address, an experimental EtherType, counting data */
    for (i = 0; i < 6; i++) { frame[i] = mac[i]; frame[6 + i] = (unsigned char)(i == 5 ? 0xDD : mac[i]); }
    frame[11] = 0xDD;
    frame[12] = 0x88; frame[13] = 0xB5;
    for (i = 14; i < len; i++) frame[i] = (unsigned char)(t->seed + i * 7);
    for (i = 0; i < len; i++) got[i] = 0xEE;                /* so a frame that never arrived cannot match */
    W32(dmaLin, OFS_RXBUF1) = 0xEEEEEEEEUL;

    WriteCsr(io, 1, (unsigned short)(dmaPhys + OFS_INIT));
    WriteCsr(io, 2, (unsigned short)((dmaPhys + OFS_INIT) >> 16));
    WriteCsr(io, 0, CSR0_INIT);
    for (i = 0; i < 20000; i++) {
        if (ReadCsr(io, 0) & CSR0_IDON) break;
        Delay(10);
    }
    t->csrInit = ReadCsr(io, 0);
    if (!(t->csrInit & CSR0_IDON)) return ST_INIT_TIMEOUT;
    WriteCsr(io, 0, CSR0_IDON);                             /* write ONE to clear */
    if (irqMode) {
        irqCalls = irqTint = irqRint = irqOther = irqCsr = irqAsked = 0;
        irqIo = io;                                         /* the handler works for this card from now on */
        WriteCsr(io, 0, CSR0_STRT | CSR0_IENA);             /* start, and let the card interrupt */
    } else
        WriteCsr(io, 0, CSR0_STRT);

    /* hand the frame to the card: everything else first, OWN last */
    W32(tx, 0x00) = dmaPhys + OFS_TXBUF;
    W32(tx, 0x08) = 0;
    W32(tx, 0x04) = MD1_OWN | TMD1_ADD_FCS | MD1_STP | MD1_ENP | MD1_ONES | ((0UL - len) & MD1_BCNT);
    WriteCsr(io, 0, CSR0_TDMD | (irqMode ? CSR0_IENA : 0));      /* IENA is a plain bit: every write must carry it */
    for (i = 0; i < 200000; i++) {
        if (!(W32(tx, 0x04) & MD1_OWN) && !(W32(rx, 0x04) & MD1_OWN)) break;
        Delay(2);
    }
    if (irqMode)                                            /* the interrupts follow the descriptors closely */
        for (i = 0; i < 200000 && !(irqTint && irqRint); i++) Delay(2);
    t->polls = i;
    t->csrRun = ReadCsr(io, 0);
    t->csr4 = ReadCsr(io, 4);
    t->csr15 = ReadCsr(io, 15);
    t->csr58 = ReadCsr(io, 58);
    t->rdra = ReadCsr(io, 24) | ((unsigned long)ReadCsr(io, 25) << 16);
    t->crda = ReadCsr(io, 28) | ((unsigned long)ReadCsr(io, 29) << 16);
    t->crba = ReadCsr(io, 18) | ((unsigned long)ReadCsr(io, 19) << 16);
    t->txStatus = W32(tx, 0x04);
    t->txStatus2 = W32(tx, 0x08);
    t->rxStatus = W32(rx, 0x04);
    t->rx1Status = W32(rx, 0x14);
    t->rxWord0 = W32(dmaLin, OFS_RXBUF0);
    t->rxWord1 = W32(dmaLin, OFS_RXBUF1);
    t->rxCount = W32(rx, 0x08) & 0xFFF;
    if ((t->txStatus | t->rxStatus) & MD1_OWN) return ST_DMA_TIMEOUT;

    t->diffAt = 0xFFFFFFFFUL;
    for (i = 0; i < len; i++)
        if (got[i] != frame[i]) { t->diffAt = i; break; }
    if (((t->txStatus | t->rxStatus) & MD1_ERR) || t->rxCount != len + 4 || t->diffAt != 0xFFFFFFFFUL)
        return ST_COMPARE;
    if (irqMode && !(irqTint && irqRint)) return ST_NO_IRQ;
    return ST_OK;
}

static unsigned long DmaTest(struct ow32_call *c)
{
    static struct ow32_dmatest t;
    static struct ow32_dmaprobe p;
    unsigned long i, bar, cmd, stage, was;
    unsigned short io;
    unsigned char mac[6];
    void *lin, *phys;

    if (c->a[1] < sizeof t || KernCopyIn(&t, OW32_FLAT(c->a[0]), sizeof t)) return ERR_FAILED;
    KernAcquireSpinLock(&lock);
    was = busy;
    busy = 1;
    KernReleaseSpinLock(&lock);
    if (was) return ERR_FAILED;                 /* a second test at the same time: the first one owns the card */

    t.stage = ST_BAD_ARG;
    t.physBase = t.csrInit = t.csrEnd = t.txStatus = t.txStatus2 = t.rxStatus = t.rxCount = t.masterWas = t.polls = 0;
    t.csrRun = t.csr4 = t.csr15 = t.csr58 = t.rdra = t.crda = t.crba = t.rx1Status = t.rxWord0 = t.rxWord1 = t.pciCmd = t.irqLine = t.irqRc = t.useIrq = 0;
    t.irqCalls = t.irqTint = t.irqRint = t.irqOther = t.irqCsr = t.irqAsked = 0;
    t.diffAt = 0xFFFFFFFFUL;
    for (i = 0; i < sizeof p / 4; i++) ((unsigned long *)&p)[i] = 0;
    if (t.frameLen < TEST_MIN_FRAME || t.frameLen > TEST_MAX_FRAME) goto out;
    t.stage = ST_NO_CARD;
    if (!FindCard(&p)) goto out;
    cmd = PciRead(p.bus, p.dev, p.fn, 0x04) & 0xFFFFUL;
    bar = PciRead(p.bus, p.dev, p.fn, 0x10);
    t.stage = ST_NO_IO;
    if (!(bar & 1) || !(cmd & PCI_CMD_IO) || (bar & ~3UL) == 0 || (bar & ~3UL) >= 0xFFE0UL) goto out;
    io = (unsigned short)(bar & ~3UL);
    t.stage = ST_ALLOC;
    if (!dmaLin) {
        if (KernVMAlloc(DMA_BYTES, OW32_VMA_FIXED | OW32_VMA_CONTIG, &lin, &phys, 0)) goto out;
        dmaLin = lin;
        dmaPhys = (unsigned long)phys;
    }
    t.physBase = dmaPhys;
    for (i = 0; i < DMA_BYTES / 4; i++) ((volatile unsigned long *)dmaLin)[i] = 0;

    (void)ow32_inw(io + IO_RESET);              /* a clean card: stopped, word I/O mode */
    Delay(100);
    for (i = 0; i < 6; i++) mac[i] = ow32_inb(io + IO_APROM + i);
    t.masterWas = (cmd & PCI_CMD_MASTER) ? 1 : 0;
    PciWrite(p.bus, p.dev, p.fn, 0x04, (cmd | PCI_CMD_MASTER) & 0xFFFFUL);   /* status half written as ZEROs */
    t.pciCmd = PciRead(p.bus, p.dev, p.fn, 0x04) & 0xFFFFUL;
    stage = Exercise(&t, io, mac, c->a[2] != 0);
    WriteCsr(io, 0, CSR0_STOP);                 /* the card stops using memory (and interrupting) */
    irqIo = 0;
    t.irqLine = PciRead(p.bus, p.dev, p.fn, 0x3C) & 0xFF;
    t.irqRc = c->a[3];
    t.useIrq = c->a[2] != 0;
    t.irqCalls = irqCalls; t.irqTint = irqTint; t.irqRint = irqRint; t.irqOther = irqOther; t.irqCsr = irqCsr; t.irqAsked = irqAsked;
    t.csrEnd = ReadCsr(io, 0);
    PciWrite(p.bus, p.dev, p.fn, 0x04, cmd);
    (void)ow32_inw(io + IO_RESET);
    t.stage = stage;
out:
    KernAcquireSpinLock(&lock);
    busy = 0;
    KernReleaseSpinLock(&lock);
    return KernCopyOut(OW32_FLAT(c->a[0]), &t, sizeof t) ? ERR_FAILED : 0;
}

/* Step 3, task time: find the card and tell the kit which stack selector the interrupt handler may load.
   This must happen BEFORE the 16-bit part registers its handler with SetIRQ. */
static unsigned long IrqPrep(void)
{
    static struct ow32_dmaprobe p;
    unsigned long i;

    for (i = 0; i < sizeof p / 4; i++) ((unsigned long *)&p)[i] = 0;
    if (!FindCard(&p)) return 0xFFFFFFFFUL;
    OW32_INTERRUPT_SETUP();
    return PciRead(p.bus, p.dev, p.fn, 0x3C) & 0xFF;
}

/* Interrupt time, on the kit's private stack, interrupts off.  The interrupt line may be shared: say "not mine"
   (0) when the card has no interrupt pending.  Task-time code uses RAP and RDP too, so keep RAP as it was. */
unsigned long core_interrupt(unsigned long op)
{
    unsigned short io = (unsigned short)irqIo, rap;
    unsigned long csr;

    if (op != OP_IRQ || io == 0) return 0;
    irqAsked++;
    rap = ow32_inw(io + IO_RAP);
    ow32_outw(io + IO_RAP, 0);
    csr = ow32_inw(io + IO_RDP);
    if (!(csr & CSR0_INTR)) {
        ow32_outw(io + IO_RAP, rap);
        return 0;
    }
    ow32_outw(io + IO_RDP, (unsigned short)((csr & CSR0_FLAGS) | CSR0_IENA));   /* ONEs clear the flags */
    irqCalls++;
    if (csr & CSR0_TINT) irqTint++;
    if (csr & CSR0_RINT) irqRint++;
    if (csr & (CSR0_FLAGS & ~(CSR0_TINT | CSR0_RINT))) irqOther++;
    irqCsr = csr;
    ow32_outw(io + IO_RAP, rap);
    return 1;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    if (!started) {
        started = 1;
        if (!KernAllocSpinLock(&lock)) ready = 1;
    }
    if (!ready) return ERR_FAILED;
    switch (op) {
    case OP_PROBE:   return Probe(c);
    case OP_DMATEST: return DmaTest(c);
    case OP_IRQPREP: return IrqPrep();
    }
    return ERR_FAILED;
}
