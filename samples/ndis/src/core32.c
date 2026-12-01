/*
 * core32.c - the 32-bit core of the OW32DK network sample: a pretend wire with one neighbour on it.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * There is no hardware.  Every frame the protocol sends arrives here.  The neighbour answers two things, an ARP
 * request for its address and an ICMP echo request sent to it, and puts the answer in the receive queue.  That is
 * enough for "ping" to work through the whole TCP/IP stack.  A real adapter replaces this file.
 *
 * Frame formats: ARP (RFC 826), IPv4 (RFC 791), ICMP (RFC 792), checksum (RFC 1071).
 *
 * The core never calls the protocol: it only fills its queue.  The 16-bit part takes frames out and indicates them.
 */
#include "ow32dk.h"
#include "nic.h"

#define ERR_FAILED  1
#define RXQ         8               /* frames in the receive queue (a power of two)                        */
#define MIN_FRAME   60

OW32_INTERRUPT_STACK;

static struct nic_mailbox *mail;            /* flat address, set once at task time                          */
static struct nic_stats32 st;
static unsigned char queue[RXQ][NIC_MAX_FRAME];
static unsigned long queueLen[RXQ];
static unsigned long head, tail;            /* head: next free, tail: next to take; they only count up      */

static const unsigned char peerMac[6] = { 0x02, 0x4F, 0x57, 0x33, 0x32, 0x02 };    /* locally administered */
static const unsigned char peerIp[4]  = { PEER_IP0, PEER_IP1, PEER_IP2, PEER_IP3 };

static void Copy(unsigned char *to, const unsigned char *from, unsigned long n)
{
    while (n--)
        *to++ = *from++;
}

static int Same(const unsigned char *a, const unsigned char *b, unsigned long n)
{
    while (n--)
        if (*a++ != *b++)
            return 0;
    return 1;
}

static unsigned long Get16(const unsigned char *p)
{
    return ((unsigned long)p[0] << 8) | p[1];
}

static void Put16(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)(v >> 8);
    p[1] = (unsigned char)v;
}

static unsigned short Checksum(const unsigned char *p, unsigned long n)
{
    unsigned long sum = 0;

    while (n > 1) {
        sum += Get16(p);
        p += 2;
        n -= 2;
    }
    if (n)
        sum += (unsigned long)p[0] << 8;
    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);
    return (unsigned short)~sum;
}

/* a free slot of the receive queue, or 0 when it is full */
static unsigned char *Slot(void)
{
    if (head - tail >= RXQ) {
        st.dropped++;
        return 0;
    }
    return queue[head & (RXQ - 1)];
}

static void Queue(unsigned long len)
{
    unsigned char *f = queue[head & (RXQ - 1)];

    while (len < MIN_FRAME)                 /* the real wire pads short frames                              */
        f[len++] = 0;
    queueLen[head & (RXQ - 1)] = len;
    head++;
}

/* ARP request "who has <peer address>?"  ->  reply with the neighbour's station address */
static int Arp(const unsigned char *f, unsigned long len)
{
    const unsigned char *a = f + 14;
    unsigned char *r;

    if (len < 42 || Get16(f + 12) != 0x0806)
        return 0;
    if (Get16(a) != 1 || Get16(a + 2) != 0x0800 || a[4] != 6 || a[5] != 4 || Get16(a + 6) != 1)
        return 0;
    if (!Same(a + 24, peerIp, 4))
        return 0;
    st.arpRequests++;
    r = Slot();
    if (r != 0) {
        Copy(r, a + 8, 6);                  /* to the asker                                                 */
        Copy(r + 6, peerMac, 6);
        Put16(r + 12, 0x0806);
        Copy(r + 14, a, 6);                 /* same hardware and protocol types and lengths                 */
        Put16(r + 20, 2);                   /* reply                                                        */
        Copy(r + 22, peerMac, 6);
        Copy(r + 28, peerIp, 4);
        Copy(r + 32, a + 8, 6);             /* target: the asker's station address ...                      */
        Copy(r + 38, a + 14, 4);            /* ... and IP address                                           */
        Queue(42);
    }
    return 1;
}

/* ICMP echo request to the neighbour  ->  the same packet back, as an echo reply */
static int Echo(const unsigned char *f, unsigned long len)
{
    const unsigned char *ip = f + 14;
    unsigned long ihl, total;
    unsigned char *r, *rip, *icmp;

    if (len < 14 + 20 + 8 || Get16(f + 12) != 0x0800 || !Same(f, peerMac, 6))
        return 0;
    if ((ip[0] >> 4) != 4)
        return 0;
    ihl = (unsigned long)(ip[0] & 0x0F) * 4;
    total = Get16(ip + 2);
    if (ihl < 20 || total < ihl + 8 || total > len - 14)
        return 0;
    if ((Get16(ip + 6) & 0x3FFF) != 0 || ip[9] != 1 || !Same(ip + 16, peerIp, 4))
        return 0;                           /* fragments are not put together here                          */
    if (ip[ihl] != 8 || ip[ihl + 1] != 0)
        return 0;
    st.echoRequests++;
    r = Slot();
    if (r != 0) {
        Copy(r, f + 6, 6);
        Copy(r + 6, peerMac, 6);
        Copy(r + 12, f + 12, 2 + total);
        rip = r + 14;
        Copy(rip + 12, peerIp, 4);          /* source: the neighbour; destination: whoever asked            */
        Copy(rip + 16, ip + 12, 4);
        rip[8] = 64;                        /* time to live                                                 */
        Put16(rip + 10, 0);
        Put16(rip + 10, Checksum(rip, ihl));
        icmp = rip + ihl;
        icmp[0] = 0;                        /* echo reply                                                   */
        Put16(icmp + 2, 0);
        Put16(icmp + 2, Checksum(icmp, total - ihl));
        Queue(14 + total);
    }
    return 1;
}

static void Send(const unsigned char *f, unsigned long len)
{
    st.frames++;
    if (len > st.longest)
        st.longest = len;
    if (!Arp(f, len) && !Echo(f, len))
        st.ignored++;
}

/* Interrupt time (and task time) through CALL32I: interrupts off, one processor at a time. */
unsigned long core_interrupt(unsigned long op)
{
    unsigned long len;

    if (mail == 0)
        return 0;
    if (op == OP_TX) {
        len = mail->txLen;
        if (len < 14 || len > NIC_MAX_FRAME)
            return 0;
        Send(mail->tx, len);
        return 1;
    }
    if (op == OP_RXNEXT) {
        if (head == tail)
            return 0;
        len = queueLen[tail & (RXQ - 1)];
        Copy(mail->rx, queue[tail & (RXQ - 1)], len);
        mail->rxLen = (unsigned short)len;
        tail++;
        st.delivered++;
        return len;
    }
    return 0;
}

/* Task time through CALL32. */
unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    static struct nic_status out;           /* the core's stack is small                                    */
    const unsigned char *s16;

    switch (op) {
    case OP_SETUP:
        /* The mailbox is in the driver's resident data segment, so its flat address does not change.  Finding it
           here, at task time, means that nothing has to be converted at interrupt time. */
        OW32_INTERRUPT_SETUP();             /* transmit and the timer use CALL32I                           */
        mail = (struct nic_mailbox *)OW32_FLAT(c->a[0]);
        return mail != 0 ? 0 : ERR_FAILED;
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
