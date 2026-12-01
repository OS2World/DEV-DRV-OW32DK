/*
 * core32.c - the 32-bit core of the waiting and notification sample: the message ring.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The ring has ONE producer, the timer handler (core_interrupt), which only moves "head", and the readers, which only
 * move "tail".  So the producer takes no lock; the readers share a spinlock among themselves.  x86 makes writes
 * visible in program order, and "volatile" keeps the compiler from reordering them: the message is stored before the
 * new head is.
 *
 * The core does not wait and does not wake anyone: DevHlp ProcBlock, ProcRun and the semaphore calls are made by the
 * 16-bit part.
 */
#include "ntf.h"

#define ERR_FAILED 1

static volatile unsigned long ring[RING_MESSAGES];
static volatile unsigned long head, tail;       /* free-running counts of messages queued and taken      */
static unsigned long sequence, dropped;         /* every event gets a number, also one that is lost      */
static ow32_spinlock readers;
static int started, ready;

OW32_INTERRUPT_STACK;

/* interrupt time (from the timer handler through CALL32I) */
unsigned long core_interrupt(unsigned long op)
{
    if (op == OP_PRODUCE) {
        sequence++;
        if (head - tail < RING_MESSAGES) {
            ring[head & (RING_MESSAGES - 1)] = sequence;
            head++;
        } else {
            dropped++;
        }
    }
    return head;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    unsigned long *consumed, *to, most, n, i;

    switch (op) {
    case OP_SETUP:
        OW32_INTERRUPT_SETUP();                 /* before the timer, whose handler uses CALL32I */
        if (!started) {
            started = 1;                        /* before anything that might wait */
            if (!KernAllocSpinLock(&readers)) ready = 1;
        }
        return ready ? 0 : ERR_FAILED;

    case OP_FLUSH:
        if (!ready) return ERR_FAILED;
        consumed = (unsigned long *)OW32_FLAT(c->a[0]);
        KernAcquireSpinLock(&readers);
        tail = head;
        *consumed = tail;
        KernReleaseSpinLock(&readers);
        return 0;

    case OP_TAKE:
        if (!ready) return 0;
        to = (unsigned long *)OW32_FLAT(c->a[0]);
        most = c->a[1];
        consumed = (unsigned long *)OW32_FLAT(c->a[2]);
        KernAcquireSpinLock(&readers);
        n = head - tail;
        if (n > most) n = most;
        for (i = 0; i < n; i++)
            to[i] = ring[(tail + i) & (RING_MESSAGES - 1)];
        tail += n;
        *consumed = tail;
        KernReleaseSpinLock(&readers);
        return n;

    case OP_DROPPED:
        return dropped;
    }
    return ERR_FAILED;
}
