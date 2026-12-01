/*
 * core32.c - the 32-bit core of the OW32DK PCnet network sample: the AMD PCnet-PCI II controller, with DMA rings.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * Register facts: AMD's Am79C970A data sheet (publication 19436).  The card code follows our PCI and DMA sample.
 *
 * The core finds the card on the PCI bus, gives it a block of contiguous memory with a receive ring of 16 buffers and
 * a transmit ring of 8 buffers, and starts it in normal mode.  The card then writes received frames into the receive
 * buffers by DMA and reads frames to send from the transmit buffers.
 *
 * The core never calls the protocol.  It copies a received frame into the mailbox (OP_RXNEXT) and the 16-bit part
 * indicates it.  A transmit copies the frame from the mailbox into a transmit buffer and tells the card to look
 * (OP_TX).  Everything the card's interrupt and the protocol's calls do arrives through CALL32I, which runs one
 * caller at a time with interrupts off, so the rings and the card's registers need no lock of their own.
 */
#include "ow32dk.h"
#include "ow32pci.h"
#include "pcn.h"
#include "pcnet.h"

#define ERR_FAILED   1

OW32_INTERRUPT_STACK;

#define NRX          16                 /* receive descriptors (a power of two; the init block says log2)   */
#define NTX          8
#define RX_LOG2      4
#define TX_LOG2      3
#define BUF_BYTES    0x600              /* every buffer holds 1536 bytes                                    */

/* the block the card reads and writes by DMA (contiguous, resident) */
#define OFS_INIT     0x0000             /* init block, 28 bytes                                             */
#define OFS_RXRING   0x0100             /* NRX descriptors of 16 bytes                                      */
#define OFS_TXRING   0x0200             /* NTX descriptors of 16 bytes                                      */
#define OFS_RXBUF    0x1000
#define OFS_TXBUF    (OFS_RXBUF + NRX * BUF_BYTES)
#define DMA_BYTES    (OFS_TXBUF + NTX * BUF_BYTES)

#define W32(base, ofs)  (*(volatile unsigned long *)((base) + (ofs)))

static struct pcn_mailbox *mail;            /* flat address, set once at task time                          */
static struct pcn_stats32 st;
static ow32_spinlock lock;                  /* the PCI configuration ports only                             */
static unsigned char *dmaLin;
static unsigned long dmaPhys;
static unsigned short io;                   /* the card's I/O base                                          */
static unsigned long pciBus, pciDev, pciFn, pciCommand;
static volatile unsigned long running;      /* the card has been started                                    */
static unsigned long rxNext;                /* the next receive descriptor to look at (counts up)           */
static unsigned long txHead, txTail;        /* next transmit descriptor to fill / to reclaim (count up)     */

static void Copy(unsigned char *to, const unsigned char *from, unsigned long n)
{
    while (n--)
        *to++ = *from++;
}

static unsigned long PciRead(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg)
{
    unsigned long v;

    KernAcquireSpinLock(&lock);
    v = ow32_pci_read32(bus, dev, fn, reg);
    KernReleaseSpinLock(&lock);
    return v;
}

static void PciWrite(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg, unsigned long value)
{
    KernAcquireSpinLock(&lock);
    ow32_pci_write32(bus, dev, fn, reg, value);
    KernReleaseSpinLock(&lock);
}

static int FindCard(void)
{
    unsigned long bus, dev, fn, funcs, id;

    for (bus = 0; bus < 8; bus++) {
        for (dev = 0; dev < 32; dev++) {
            id = PciRead(bus, dev, 0, 0x00);
            if ((id & 0xFFFFUL) == 0xFFFFUL) continue;
            funcs = (PciRead(bus, dev, 0, 0x0C) & 0x00800000UL) ? 8 : 1;
            for (fn = 0; fn < funcs; fn++) {
                if (PciRead(bus, dev, fn, 0x00) != (PCNET_VENDOR | ((unsigned long)PCNET_DEVICE << 16))) continue;
                pciBus = bus; pciDev = dev; pciFn = fn;
                return 1;
            }
        }
    }
    return 0;
}

/* word I/O mode: register number into RAP, data through RDP.  Task time code and the interrupt both use RAP, so
   the interrupt side keeps RAP as it was (see Interrupt). */
static unsigned short ReadCsr(unsigned short number)
{
    ow32_outw(io + IO_RAP, number);
    return ow32_inw(io + IO_RDP);
}

static void WriteCsr(unsigned short number, unsigned short value)
{
    ow32_outw(io + IO_RAP, number);
    ow32_outw(io + IO_RDP, value);
}

static void WriteBcr(unsigned short number, unsigned short value)
{
    ow32_outw(io + IO_RAP, number);
    ow32_outw(io + IO_BDP, value);
}

/* a read of port 80h takes about a microsecond on real hardware */
static void Delay(unsigned long n)
{
    while (n--) (void)ow32_inb(0x80);
}

static unsigned char *RxDesc(unsigned long i) { return dmaLin + OFS_RXRING + (i & (NRX - 1)) * 16; }
static unsigned char *TxDesc(unsigned long i) { return dmaLin + OFS_TXRING + (i & (NTX - 1)) * 16; }
static unsigned char *TxBuf(unsigned long i)  { return dmaLin + OFS_TXBUF + (i & (NTX - 1)) * BUF_BYTES; }
static unsigned char *RxBuf(unsigned long i)  { return dmaLin + OFS_RXBUF + (i & (NRX - 1)) * BUF_BYTES; }

/* give a receive descriptor (back) to the card */
static void RxGive(unsigned long i)
{
    W32(RxDesc(i), 0x04) = MD1_OWN | MD1_ONES | ((0UL - BUF_BYTES) & MD1_BCNT);
}

/* Task time: find the card, give it its memory, load its initialization block.  It is left stopped (initialized but
   not started) and with bus mastering on: starting it is OP_START, after the interrupt handler is registered. */
static unsigned long Setup(struct ow32_call *c)
{
    unsigned long i, bar, cmd, line;
    unsigned char mac[6];
    void *lin, *phys;

    if (mail != 0)
        return ERR_FAILED;                  /* one bind only                                                */
    if (KernAllocSpinLock(&lock))
        return ERR_FAILED;
    mail = (struct pcn_mailbox *)OW32_FLAT(c->a[0]);
    if (mail == 0)
        return ERR_FAILED;
    if (!FindCard()) { mail = 0; return OPERR_NO_CARD; }
    cmd = PciRead(pciBus, pciDev, pciFn, 0x04) & 0xFFFFUL;
    bar = PciRead(pciBus, pciDev, pciFn, 0x10);
    if (!(bar & 1) || !(cmd & PCI_CMD_IO) || (bar & ~3UL) == 0 || (bar & ~3UL) >= 0xFFE0UL) {
        mail = 0;
        return OPERR_NO_IO;
    }
    io = (unsigned short)(bar & ~3UL);
    pciCommand = cmd;
    if (KernVMAlloc(DMA_BYTES, OW32_VMA_FIXED | OW32_VMA_CONTIG, &lin, &phys, 0)) { mail = 0; return OPERR_NO_MEMORY; }
    dmaLin = lin;
    dmaPhys = (unsigned long)phys;
    for (i = 0; i < DMA_BYTES / 4; i++) ((volatile unsigned long *)dmaLin)[i] = 0;

    (void)ow32_inw(io + IO_RESET);          /* a clean card: stopped, word I/O mode                          */
    Delay(100);
    for (i = 0; i < 6; i++) mac[i] = ow32_inb(io + IO_APROM + i);
    for (i = 0; i < 6; i++) mail->mac[i] = mac[i];

    /* the card reads and writes through 32-bit structures: "SWSTYLE 2"; pad short transmit frames; PCI burst mode */
    WriteBcr(20, BCR20_SWSTYLE2);
    WriteCsr(4, ReadCsr(4) | CSR4_APAD_XMT | CSR4_DMAPLUS);

    /* initialization block: normal mode, ring sizes (log2), station address, no multicast, ring addresses */
    W32(dmaLin, OFS_INIT + 0x00) = 0UL | ((unsigned long)RX_LOG2 << 20) | ((unsigned long)TX_LOG2 << 28);
    W32(dmaLin, OFS_INIT + 0x04) = mac[0] | ((unsigned long)mac[1] << 8) | ((unsigned long)mac[2] << 16) |
                                   ((unsigned long)mac[3] << 24);
    W32(dmaLin, OFS_INIT + 0x08) = mac[4] | ((unsigned long)mac[5] << 8);
    W32(dmaLin, OFS_INIT + 0x0C) = 0;       /* logical address filter: no multicast                          */
    W32(dmaLin, OFS_INIT + 0x10) = 0;
    W32(dmaLin, OFS_INIT + 0x14) = dmaPhys + OFS_RXRING;
    W32(dmaLin, OFS_INIT + 0x18) = dmaPhys + OFS_TXRING;
    for (i = 0; i < NRX; i++) {
        W32(RxDesc(i), 0x00) = dmaPhys + OFS_RXBUF + i * BUF_BYTES;
        W32(RxDesc(i), 0x08) = 0;
        W32(RxDesc(i), 0x0C) = 0;
        RxGive(i);
    }
    for (i = 0; i < NTX; i++)
        W32(TxDesc(i), 0x00) = dmaPhys + OFS_TXBUF + i * BUF_BYTES;
    rxNext = txHead = txTail = 0;

    PciWrite(pciBus, pciDev, pciFn, 0x04, (cmd | PCI_CMD_MASTER) & 0xFFFFUL);    /* status half written as ZEROs */
    WriteCsr(1, (unsigned short)(dmaPhys + OFS_INIT));
    WriteCsr(2, (unsigned short)((dmaPhys + OFS_INIT) >> 16));
    WriteCsr(0, CSR0_INIT);
    for (i = 0; i < 20000; i++) {
        if (ReadCsr(0) & CSR0_IDON) break;
        Delay(10);
    }
    if (!(ReadCsr(0) & CSR0_IDON)) {
        WriteCsr(0, CSR0_STOP);
        PciWrite(pciBus, pciDev, pciFn, 0x04, cmd);
        mail = 0;
        return OPERR_NO_INIT;
    }
    WriteCsr(0, CSR0_IDON);                 /* write ONE to clear                                            */

    /* the kit must know the stack selector for interrupt time BEFORE the 16-bit part registers its handler */
    OW32_INTERRUPT_SETUP();
    line = PciRead(pciBus, pciDev, pciFn, 0x3C) & 0xFF;
    mail->irq = (unsigned short)line;
    return 0;
}

/* Task time: the bind failed after Setup.  Stop the card and take bus mastering away again. */
static unsigned long Abort(void)
{
    if (mail == 0 || running)
        return ERR_FAILED;
    WriteCsr(0, CSR0_STOP);
    PciWrite(pciBus, pciDev, pciFn, 0x04, pciCommand);
    (void)ow32_inw(io + IO_RESET);
    mail = 0;
    return 0;
}

static void TxReclaim(void)
{
    unsigned long s;

    while (txTail != txHead) {
        s = W32(TxDesc(txTail), 0x04);
        if (s & MD1_OWN)
            break;
        st.txDone++;
        if (s & MD1_ERR)
            st.txErrors++;
        txTail++;
    }
}

/* Interrupt time (and task time) through CALL32I: interrupts off, one caller at a time.  Task time code uses RAP and
   RDP too, but only before the card is started, so the card's own interrupt only has to keep RAP as it was. */
unsigned long core_interrupt(unsigned long op)
{
    unsigned long len, status, v;
    unsigned short rap, csr;

    if (mail == 0)
        return 0;
    switch (op) {
    case OP_START:
        if (running) return 1;
        running = 1;
        WriteCsr(0, CSR0_STRT | CSR0_IENA);
        return 1;

    case OP_TX:
        if (!running) return 0;
        len = mail->txLen;
        if (len < 14 || len > NIC_MAX_FRAME) return 0;
        TxReclaim();
        if (txHead - txTail >= NTX) {       /* every transmit descriptor is still with the card              */
            st.txFull++;
            return 0;
        }
        Copy(TxBuf(txHead), mail->tx, len);
        W32(TxDesc(txHead), 0x08) = 0;
        W32(TxDesc(txHead), 0x04) = MD1_OWN | TMD1_ADD_FCS | MD1_STP | MD1_ENP | MD1_ONES |
                                    ((0UL - len) & MD1_BCNT);      /* OWN last: it hands the buffer over   */
        txHead++;
        st.txFrames++;
        if (len > st.longest) st.longest = len;
        rap = ow32_inw(io + IO_RAP);
        WriteCsr(0, CSR0_TDMD | CSR0_IENA); /* IENA is a plain bit: every write to CSR0 must carry it        */
        ow32_outw(io + IO_RAP, rap);
        return 1;

    case OP_RXNEXT:
        while (running) {
            status = W32(RxDesc(rxNext), 0x04);
            if (status & MD1_OWN)
                return 0;                   /* the card has not filled it yet: the ring is empty             */
            len = W32(RxDesc(rxNext), 0x08) & 0xFFF;                /* the frame and its 4-byte FCS         */
            if ((status & MD1_ERR) || (status & (MD1_STP | MD1_ENP)) != (MD1_STP | MD1_ENP) ||
                len < 14 + 4 || len - 4 > NIC_MAX_FRAME) {
                st.rxErrors++;
                RxGive(rxNext);
                rxNext++;
                continue;
            }
            len -= 4;
            Copy(mail->rx, RxBuf(rxNext), len);
            RxGive(rxNext);                 /* the buffer goes back to the card at once                      */
            rxNext++;
            mail->rxLen = (unsigned short)len;
            st.rxFrames++;
            return len;
        }
        return 0;

    case OP_IRQ:
        /* The line is level triggered and may be shared: say "not mine" when the card has nothing pending. */
        if (!running) return 0;
        rap = ow32_inw(io + IO_RAP);
        ow32_outw(io + IO_RAP, 0);
        csr = ow32_inw(io + IO_RDP);
        if (!(csr & CSR0_INTR)) {
            ow32_outw(io + IO_RAP, rap);
            return 0;
        }
        ow32_outw(io + IO_RDP, (unsigned short)((csr & CSR0_FLAGS) | CSR0_IENA));    /* ONEs clear the flags   */
        if (ow32_inw(io + IO_RDP) & CSR0_INTR) {    /* a cause outside CSR0's flags (CSR4): clear it too     */
            ow32_outw(io + IO_RAP, 4);
            v = ow32_inw(io + IO_RDP);
            ow32_outw(io + IO_RDP, (unsigned short)v);
        }
        st.interrupts++;
        st.lastCsr0 = csr;
        if (csr & CSR0_TINT) { st.intTint++; TxReclaim(); }
        if (csr & CSR0_RINT) st.intRint++;
        if (csr & (CSR0_FLAGS & ~(CSR0_TINT | CSR0_RINT | CSR0_IDON))) st.intOther++;
        if (csr & CSR0_MISS) st.intMiss++;
        ow32_outw(io + IO_RAP, rap);
        return 1;
    }
    return 0;
}

/* Task time through CALL32. */
unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    static struct pcn_status out;           /* the core's stack is small                                    */
    const unsigned char *s16;

    switch (op) {
    case OP_SETUP:
        return Setup(c);
    case OP_ABORT:
        return Abort();
    case OP_GETSTATS:
        if (c->a[1] < sizeof out)
            return ERR_FAILED;
        s16 = (const unsigned char *)OW32_FLAT(c->a[2]);
        out.size = sizeof out;
        Copy((unsigned char *)&out.s16, s16, sizeof out.s16);
        Copy((unsigned char *)&out.s32, (const unsigned char *)&st, sizeof out.s32);
        return KernCopyOut(OW32_FLAT(c->a[0]), &out, sizeof out) ? ERR_FAILED : 0;
    }
    return ERR_FAILED;
}
