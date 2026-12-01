/*
 * core32.c - the 32-bit core of the OW32DK serial port sample: the 16550 UART and its interrupt.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Registers as in the 16550 UART data sheet.  The buffers are shared by task-time requests and the interrupt: task
 * time holds a spinlock, which keeps interrupts off on its processor; core_interrupt runs with interrupts off.
 * That protects them on ONE processor only.
 */
#include "serial.h"
#include "ow32pci.h"

#define ERR_FAILED   1

/* UART registers, offsets from UART_BASE */
#define RBR 0       /* receive buffer (read), transmit holding (write); divisor low when DLAB  */
#define IER 1       /* interrupt enable; divisor high when DLAB                                */
#define IIR 2       /* interrupt identification (read); FIFO control (write)                   */
#define LCR 3
#define MCR 4
#define LSR 5
#define MSR 6

#define IER_RX      0x01
#define IER_TX      0x02
#define IER_LINE    0x04
#define MCR_DTR     0x01
#define MCR_RTS     0x02
#define MCR_OUT2    0x08        /* on PCs: lets the interrupt reach the interrupt controller        */
#define MCR_LOOP    0x10
#define LSR_DATA    0x01
#define LSR_OVERRUN 0x02
#define LSR_THRE    0x20

#define In(r)        ow32_inb((unsigned short)(UART_BASE + (r)))
#define Out(r, v)    ow32_outb((unsigned short)(UART_BASE + (r)), (unsigned char)(v))

#define RING         8192
/* The handler works while events keep moving data (in loopback the chip can go on for a long time); it gives up
   only after many events in a row that move nothing, or an implausibly long run. */
#define MAX_IDLE     32
#define MAX_EVENTS   20000

OW32_INTERRUPT_STACK;

static ow32_spinlock spin;
static int ready;
static unsigned char tx[RING], rx[RING];
static unsigned long txHead, txTail, rxHead, rxTail;    /* head: next free; tail: next to take */
static struct ow32_serstats st;
static int txBurst = 16;                /* bytes per "transmitter empty" interrupt */

static unsigned long Used(unsigned long head, unsigned long tail)
{
    return (head - tail) & (RING - 1);
}

static void DrainRx(void)
{
    unsigned char lsr, b;
    int n = 0;

    while (n++ < 64 && ((lsr = In(LSR)) & LSR_DATA)) {
        if (lsr & LSR_OVERRUN) st.overruns++;
        b = In(RBR);
        st.rxBytes++;
        if (Used(rxHead, rxTail) < RING - 1) {
            rx[rxHead] = b;
            rxHead = (rxHead + 1) & (RING - 1);
        } else {
            st.dropped++;
        }
    }
}

/* up to one FIFO (16 bytes) into the empty transmitter; switch the transmit interrupt off when nothing is left */
static void FillTx(void)
{
    int n;

    for (n = 0; n < txBurst && txTail != txHead; n++) {
        Out(RBR, tx[txTail]);
        txTail = (txTail + 1) & (RING - 1);
        st.txBytes++;
    }
    if (txTail == txHead)
        Out(IER, In(IER) & ~IER_TX);
}

unsigned long core_interrupt(unsigned long op)
{
    unsigned char iir, lsr;
    int events, idle = 0, mine = 0;
    unsigned long moved;

    if (op != OP_UART_IRQ) return 0;
    st.irqs++;
    for (events = 0; events < MAX_EVENTS; events++) {
        iir = In(IIR);
        if (iir & 1)                    /* bit 0 set: nothing pending */
            return mine;
        mine = 1;
        moved = st.rxBytes + st.txBytes;
        switch (iir & 0x0E) {
        case 0x06:                      /* line status */
            lsr = In(LSR);
            if (lsr & LSR_OVERRUN) st.overruns++;
            st.lineIrqs++;
            break;
        case 0x04:                      /* received data */
        case 0x0C:                      /* received data waiting (FIFO timeout) */
            st.rxIrqs++;
            DrainRx();
            break;
        case 0x02:                      /* transmitter empty */
            st.txIrqs++;
            FillTx();
            break;
        default:                        /* modem status */
            (void)In(MSR);
            break;
        }
        if (st.rxBytes + st.txBytes != moved)
            idle = 0;
        else if (++idle >= MAX_IDLE)
            break;
    }
    Out(IER, 0);                        /* a stuck condition: never loop forever at interrupt time */
    st.storms++;
    return mine;
}

static unsigned long Open(unsigned long flags)
{
    if (!ready) {
        if (KernAllocSpinLock(&spin)) return ERR_FAILED;
        ready = 1;
    }
    KernAcquireSpinLock(&spin);
    Out(IER, 0);
    Out(LCR, 0x80);                     /* divisor latch */
    Out(RBR, 1);                        /* 115200 baud */
    Out(IER, 0);
    Out(LCR, 0x03);                     /* 8 data bits, no parity, 1 stop bit */
    Out(IIR, (flags & OPEN_NO_FIFO) ? 0x00 : 0x07);    /* FIFOs on and cleared, receive trigger 1 byte */
    txBurst = (flags & (OPEN_NO_FIFO | OPEN_ONE_BYTE)) ? 1 : 16;
    Out(MCR, MCR_DTR | MCR_RTS | MCR_OUT2 | ((flags & OPEN_LOOPBACK) ? MCR_LOOP : 0));
    (void)In(LSR); (void)In(RBR); (void)In(IIR); (void)In(MSR);
    txHead = txTail = rxHead = rxTail = 0;
    Out(IER, IER_RX | IER_LINE);
    KernReleaseSpinLock(&spin);
    return 0;
}

static unsigned long Close(void)
{
    if (!ready) return 0;
    KernAcquireSpinLock(&spin);
    Out(IER, 0);
    Out(MCR, 0);
    KernReleaseSpinLock(&spin);
    return 0;
}

static unsigned long Send(struct ow32_call *c)
{
    static unsigned char tmp[RING];
    unsigned long n = c->a[1], i, queued = 0;

    if (!ready || n >= RING) return ERR_FAILED;
    if (KernCopyIn(tmp, OW32_FLAT(c->a[0]), n)) return ERR_FAILED;
    KernAcquireSpinLock(&spin);
    for (i = 0; i < n && Used(txHead, txTail) < RING - 1; i++) {
        tx[txHead] = tmp[i];
        txHead = (txHead + 1) & (RING - 1);
        queued++;
    }
    if (queued)
        Out(IER, In(IER) | IER_TX);     /* an empty transmitter raises the interrupt at once */
    KernReleaseSpinLock(&spin);
    return KernCopyOut(OW32_FLAT(c->a[2]), &queued, 4) ? ERR_FAILED : 0;
}

static unsigned long Receive(struct ow32_call *c)
{
    static unsigned char tmp[RING];
    unsigned long max = c->a[1], n = 0;

    if (!ready) return ERR_FAILED;
    if (max > RING) max = RING;
    KernAcquireSpinLock(&spin);
    while (n < max && rxTail != rxHead) {
        tmp[n++] = rx[rxTail];
        rxTail = (rxTail + 1) & (RING - 1);
    }
    KernReleaseSpinLock(&spin);
    if (n && KernCopyOut(OW32_FLAT(c->a[0]), tmp, n)) return ERR_FAILED;
    return KernCopyOut(OW32_FLAT(c->a[2]), &n, 4) ? ERR_FAILED : 0;
}

static unsigned long Stats(struct ow32_call *c)
{
    struct ow32_serstats out;

    if (c->a[1] < sizeof out) return ERR_FAILED;
    out = st;
    out.txQueued = Used(txHead, txTail);
    out.s16 = *(struct ow32_ser16 *)OW32_FLAT(c->a[2]);
    return KernCopyOut(OW32_FLAT(c->a[0]), &out, sizeof out) ? ERR_FAILED : 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    switch (op) {
    case OP_ISETUP:  OW32_INTERRUPT_SETUP(); return 0;
    case OP_OPEN:    return Open(pcall->a[0]);
    case OP_CLOSE:   return Close();
    case OP_SEND:    return Send(pcall);
    case OP_RECEIVE: return Receive(pcall);
    case OP_STATS:   return Stats(pcall);
    }
    return ERR_FAILED;
}
