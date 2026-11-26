/*
 * core32.c - the 32-bit core of OW32PDD.SYS (OW32DK sample).  Compiled with wcc386: flat model, cdecl, no run-time
 * library.  It is called by the thunk (ow32dk\thunk.asm) with flat addressing on the kernel's flat stack.
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "pdd.h"

#define ERR_FAILED   1

/* Writable globals of the core: one zeroed, one initialized, one large.  They test that the 32-bit data of the
   core is in memory after initialization and keeps its values between calls. */
static unsigned long coreCalls;
static unsigned long coreSeed = OW32_SEED;
#define BIG_WORDS  20000                /* 80000 bytes: more than the 64 KB of a 16-bit data segment */
static unsigned long coreBig[BIG_WORDS];

/* Kernel memory and locks.  They cannot be set up at INIT time (ring 3), so the first request does it.  The kernel
   serializes the strategy calls of this driver, so two first requests cannot race here. */
#define HEAP_BYTES  (1024UL * 1024UL)
static int           ready;
static unsigned long setupRc;
static ow32_spinlock spin;
static ow32_mutex    mutex;
static unsigned long *heap;             /* HEAP_BYTES of fixed kernel memory, filled with a pattern */
static unsigned long lockedCalls;
static unsigned long downCalls;        /* calls down into 16-bit code */

static unsigned long HeapWord(unsigned long i)
{
    return (i * 2246822519UL) ^ 0xA5A5A5A5UL;
}

static void CoreSetup(void)
{
    void *lin = 0, *phys = 0;
    unsigned long i;

    setupRc = KernAllocSpinLock(&spin);
    if (!setupRc) setupRc = KernAllocMutexLock(&mutex);
    if (!setupRc) setupRc = KernVMAlloc(HEAP_BYTES, OW32_VMA_FIXED, &lin, &phys, 0);
    if (!setupRc) {
        heap = (unsigned long *)lin;
        for (i = 0; i < HEAP_BYTES / 4; i++)
            heap[i] = HeapWord(i);
        ready = 1;
    }
}

/* the whole block, read while holding the mutex */
static unsigned long HeapCheck(void)
{
    unsigned long i, ok = 1;

    if (!heap) return 0;
    KernRequestExclusiveMutex(&mutex);
    for (i = 0; i < HEAP_BYTES / 4; i++)
        if (heap[i] != HeapWord(i)) { ok = 0; break; }
    KernReleaseExclusiveMutex(&mutex);
    return ok;
}

static unsigned long DoRead(struct ow32_call *c)
{
    static const char hello[] = "Hello from the OW32DK 32-bit core.\r\n";
    char *dst = (char *)OW32_FLAT(c->a[0]);
    unsigned long want = c->a[1], n = sizeof hello - 1, i;

    if (n > want) n = want;
    for (i = 0; i < n; i++)
        dst[i] = hello[i];
    return n;
}

static unsigned long DoWrite(struct ow32_call *c)
{
    const unsigned char *src = (const unsigned char *)OW32_FLAT(c->a[0]);
    struct ow32_stats *st = (struct ow32_stats *)OW32_FLAT(c->a[2]);
    unsigned long n = c->a[1], i, sum = 0;

    for (i = 0; i < n; i++)
        sum += src[i];
    st->writes++;
    st->bytesWritten += n;
    st->checksum += sum;
    return n;
}

static unsigned long DoGetInfo(struct ow32_call *c)
{
    struct ow32_info info;
    struct ow32_stats *st = (struct ow32_stats *)OW32_FLAT(c->a[2]);

    if (c->a[1] < sizeof info) return ERR_FAILED;
    info.signature = OW32_SIGNATURE;
    info.pointerSize = sizeof(void *);
    info.stats = *st;
    info.downEcho = ow32_call16(DOWN_ECHO, 0x12345678UL);
    info.linDevHlp = ow32_call16(DOWN_VIRTTOLIN, c->a[2]);     /* a2: 16:16 address of the counters */
    info.linKee = KernSelToFlat(c->a[2]);
    downCalls += 2;
    info.downCalls = downCalls;
    info.setupRc = setupRc;
    info.lockedCalls = lockedCalls;
    info.heapKB = heap ? HEAP_BYTES / 1024 : 0;
    info.heapOk = HeapCheck();
    info.coreCalls = coreCalls;
    info.coreSeed = coreSeed++;
    {
        unsigned long i;
        info.coreFill = 1;
        if (coreBig[BIG_WORDS - 1] == 0) {          /* first time: write the pattern */
            for (i = 0; i < BIG_WORDS; i++)
                coreBig[i] = i * 2654435761UL + 1;
        } else {
            for (i = 0; i < BIG_WORDS; i++)
                if (coreBig[i] != i * 2654435761UL + 1) { info.coreFill = 0; break; }
        }
    }
    return KernCopyOut(OW32_FLAT(c->a[0]), &info, sizeof info) ? ERR_FAILED : 0;
}

static unsigned long DoUpper(struct ow32_call *c)
{
    char buf[128];
    unsigned long n = c->a[1], i;

    if (n > sizeof buf || c->a[3] < n) return ERR_FAILED;
    if (KernCopyIn(buf, OW32_FLAT(c->a[0]), n)) return ERR_FAILED;
    for (i = 0; i < n; i++)
        if (buf[i] >= 'a' && buf[i] <= 'z') buf[i] = (char)(buf[i] - 'a' + 'A');
    return KernCopyOut(OW32_FLAT(c->a[2]), buf, n) ? ERR_FAILED : 0;
}

/* ---- interrupt time ------------------------------------------------------- */
OW32_INTERRUPT_STACK;

static unsigned long ticks32, onOwnStack, irqsOn, tickSum;

unsigned long GetFlags(void);
#pragma aux GetFlags = "pushfd" "pop eax" value [eax] modify [eax];

/* called from the timer handler through CALL32I: interrupts off, private stack */
unsigned long core_interrupt(unsigned long op)
{
    volatile unsigned long here = op;
    unsigned long sp = (unsigned long)&here, base = (unsigned long)ow32_istack;

    if (op != OP_TICK) return ERR_FAILED;
    ticks32++;
    if (sp >= base && sp < base + OW32_ISTACK_BYTES)
        onOwnStack++;
    if (GetFlags() & 0x200UL)
        irqsOn++;
    tickSum = tickSum * 31 + here + ticks32;
    return 0;
}

static unsigned long DoTimerStats(struct ow32_call *c)
{
    struct ow32_timerinfo info;

    if (c->a[1] < sizeof info) return ERR_FAILED;
    info.t16 = *(struct ow32_timer16 *)OW32_FLAT(c->a[2]);
    info.ticks32 = ticks32;
    info.onOwnStack = onOwnStack;
    info.irqsOn = irqsOn;
    info.sum = tickSum;
    return KernCopyOut(OW32_FLAT(c->a[0]), &info, sizeof info) ? ERR_FAILED : 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    coreCalls++;
    if (!ready && !setupRc)
        CoreSetup();
    if (ready) {
        KernAcquireSpinLock(&spin);
        lockedCalls++;
        KernReleaseSpinLock(&spin);
    }
    switch (op) {
    case OP_READ:    return DoRead(pcall);
    case OP_WRITE:   return DoWrite(pcall);
    case OP_GETINFO: return DoGetInfo(pcall);
    case OP_UPPER:   return DoUpper(pcall);
    case OP_TIMERSTATS: return DoTimerStats(pcall);
    }
    return ERR_FAILED;
}
