/*
 * core32.c - the 32-bit core of OW32PDD.SYS (OW32DK sample).  Compiled with wcc386: flat model, cdecl, no run-time
 * library.  It is called by the thunk (ow32dk\thunk.asm) with flat addressing on the kernel's flat stack.
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "pdd.h"
#include "ow32pci.h"

#define ERR_FAILED   1

/* Writable globals of the core: one zeroed, one initialized, one large.  They test that the 32-bit data of the
   core is in memory after initialization and keeps its values between calls. */
static unsigned long coreCalls;
static unsigned long coreSeed = OW32_SEED;
#define BIG_WORDS  20000                /* 80000 bytes: more than the 64 KB of a 16-bit data segment */
static unsigned long coreBig[BIG_WORDS];

/* Kernel memory and locks.  They cannot be set up at INIT time (ring 3), so the first request does it.  An
   allocation may wait, and while a request waits others can enter: the first one marks the setup as started before
   it does anything that can wait, so it runs only once.  A request that comes in meanwhile finds "not ready". */
#define HEAP_BYTES  (1024UL * 1024UL)
static int           ready;
static int           started;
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

static struct ow32_intrstats intr;
static volatile long intrInside, intrHolders;

static void IntrProbe(unsigned long op);

/* called from the timer handler through CALL32I (and by the SMP test at task time): interrupts off, private stack */
unsigned long core_interrupt(unsigned long op)
{
    volatile unsigned long here = op;
    unsigned long sp = (unsigned long)&here, base = (unsigned long)ow32_istack;

    if (op != OP_TICK && op != OP_TASKTICK) return ERR_FAILED;
    IntrProbe(op);
    if (op == OP_TASKTICK) return 0;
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

/* ---- PCI and device registers (read only) --------------------------------- */
static struct ow32_pciinfo pciInfo;     /* too big for the small thunk stack */

static unsigned long PciRead(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg)
{
    unsigned long v;

    KernAcquireSpinLock(&spin);
    v = ow32_pci_read32(bus, dev, fn, reg);
    KernReleaseSpinLock(&spin);
    return v;
}

static void PciScan(void)
{
    unsigned long bus, dev, fn, funcs, id, i, nbars;

    pciInfo.count = 0;
    for (bus = 0; bus < 8; bus++) {
        for (dev = 0; dev < 32; dev++) {
            id = PciRead(bus, dev, 0, 0x00);
            if ((id & 0xFFFFUL) == 0xFFFFUL) continue;
            funcs = (PciRead(bus, dev, 0, 0x0C) & 0x00800000UL) ? 8 : 1;     /* multi-function bit */
            for (fn = 0; fn < funcs; fn++) {
                struct ow32_pcidev *p;
                id = PciRead(bus, dev, fn, 0x00);
                if ((id & 0xFFFFUL) == 0xFFFFUL || pciInfo.count >= OW32_PCI_MAX) continue;
                p = &pciInfo.d[pciInfo.count++];
                p->bus = bus; p->dev = dev; p->fn = fn;
                p->id = id;
                p->classRev = PciRead(bus, dev, fn, 0x08);
                nbars = ((PciRead(bus, dev, fn, 0x0C) >> 16) & 0x7FUL) == 0 ? 6 : 2;
                for (i = 0; i < 6; i++)
                    p->bar[i] = i < nbars ? PciRead(bus, dev, fn, 0x10 + 4 * i) : 0;
                p->irq = PciRead(bus, dev, fn, 0x3C) & 0xFFFFUL;
            }
        }
    }
}

static unsigned long DoPciScan(struct ow32_call *c)
{
    unsigned long n;

    if (!ready) return ERR_FAILED;
    PciScan();
    n = sizeof pciInfo.count + pciInfo.count * sizeof pciInfo.d[0];
    if (c->a[1] < n) return ERR_FAILED;
    return KernCopyOut(OW32_FLAT(c->a[0]), &pciInfo, n) ? ERR_FAILED : 0;
}

/* Maps the registers of a controller and reads its fixed capability and version registers; reading them has no
   side effect on a device another driver is using. */
static unsigned long DoMmio(struct ow32_call *c)
{
    struct ow32_mmioinfo m;
    unsigned long wantClass, barNo, i, bar, off, which = c->a[2];
    void *lin = 0, *phys;

    if (!ready || c->a[1] < sizeof m) return ERR_FAILED;
    for (i = 0; i < sizeof m / 4; i++) ((unsigned long *)&m)[i] = 0;
    wantClass = which == OW32_MMIO_AHCI ? 0x010601UL : 0x0C0330UL;
    barNo = which == OW32_MMIO_AHCI ? 5 : 0;
    PciScan();
    for (i = 0; i < pciInfo.count; i++) {
        struct ow32_pcidev *p = &pciInfo.d[i];
        if ((p->classRev >> 8) != wantClass) continue;
        bar = p->bar[barNo];
        if (bar & 1) break;                                  /* an I/O bar: not this kind */
        if ((bar & 6) == 4 && p->bar[barNo + 1] != 0) break; /* above 4 GB: not handled   */
        m.found = 1;
        m.bus = p->bus; m.dev = p->dev; m.fn = p->fn;
        m.phys = bar & ~0xFUL;
        off = m.phys & 0xFFFUL;
        phys = (void *)(m.phys - off);
        m.mapRc = KernVMAlloc(0x2000, OW32_VMA_PHYS, &lin, &phys, 0);
        if (!m.mapRc) {
            volatile unsigned long *r = (volatile unsigned long *)((char *)lin + off);
            m.reg[0] = r[0x00 / 4];
            m.reg[1] = r[0x04 / 4];
            m.reg[2] = r[0x0C / 4];
            m.reg[3] = r[0x10 / 4];
            KernVMFree(lin);
        }
        break;
    }
    return KernCopyOut(OW32_FLAT(c->a[0]), &m, sizeof m) ? ERR_FAILED : 0;
}

/* ---- several processors --------------------------------------------------- */
static struct ow32_smpstats smp;
static volatile long probeInside, spinHolders, mutexHolders;

long AtomicAdd(volatile long *p, long v);                   /* returns the old value */
#pragma aux AtomicAdd = 0xF0 0x0F 0xC1 0x02 parm [edx] [eax] value [eax];           /* lock xadd [edx],eax   */
unsigned long AtomicCas(volatile unsigned long *p, unsigned long old, unsigned long new_);
#pragma aux AtomicCas = 0xF0 0x0F 0xB1 0x0A parm [edx] [eax] [ecx] value [eax];     /* lock cmpxchg [edx],ecx */
unsigned long ApicId(void);
#pragma aux ApicId = "mov eax,1" 0x0F 0xA2 "shr ebx,24" value [ebx] modify [eax ecx edx];   /* cpuid */
void CpuPause(void);
#pragma aux CpuPause = 0xF3 0x90;

static void Busy(unsigned long n)
{
    while (n--) CpuPause();
}

static void AtomicMax(unsigned long *p, unsigned long v)
{
    unsigned long old = *p, seen;
    while (v > old) {
        seen = AtomicCas(p, old, v);
        if (seen == old) break;
        old = seen;
    }
}

static void AtomicOr(unsigned long *p, unsigned long bits)
{
    unsigned long old = *p, seen;
    for (;;) {
        seen = AtomicCas(p, old, old | bits);
        if (seen == old) break;
        old = seen;
    }
}

/* read, wait, write: loses updates unless only one caller at a time is here */
static void SlowIncrement(unsigned long *counter, volatile long *holders, unsigned long *broken)
{
    unsigned long v;

    if (AtomicAdd(holders, 1) != 0) AtomicAdd((volatile long *)broken, 1);
    v = *(volatile unsigned long *)counter;
    Busy(200);
    *(volatile unsigned long *)counter = v + 1;
    AtomicAdd(holders, -1);
}

static unsigned long DoSmpProbe(unsigned long op)
{
    unsigned long n = (unsigned long)AtomicAdd(&probeInside, 1) + 1;

    AtomicAdd((volatile long *)&smp.entries, 1);
    AtomicMax(&smp.maxInside, n);
    if (n > 1) AtomicAdd((volatile long *)&smp.overlapped, 1);
    AtomicOr(&smp.cpuMask, 1UL << (ApicId() & 31));
    Busy(2000);                                             /* stay a while, so that overlap can be seen */
    if (op == OP_SMP_SPIN && ready) {
        AtomicAdd((volatile long *)&smp.spinCalls, 1);
        KernAcquireSpinLock(&spin);
        SlowIncrement(&smp.spinCount, &spinHolders, &smp.spinBroken);
        KernReleaseSpinLock(&spin);
    } else if (op == OP_SMP_MUTEX && ready) {
        AtomicAdd((volatile long *)&smp.mutexCalls, 1);
        KernRequestExclusiveMutex(&mutex);
        SlowIncrement(&smp.mutexCount, &mutexHolders, &smp.mutexBroken);
        KernReleaseExclusiveMutex(&mutex);
    }
    AtomicAdd(&probeInside, -1);
    return 0;
}

/* Does the call record stay what it was across a wait?  Only numbers are compared. */
static unsigned long DoSmpArgs(struct ow32_call *c)
{
    unsigned long before = c->a[0], n;

    n = (unsigned long)AtomicAdd((volatile long *)&smp.argInside, 1) + 1;
    AtomicMax(&smp.argMaxInside, n);
    AtomicAdd((volatile long *)&smp.argCalls, 1);
    if (ow32_call16(DOWN_WAIT, 2) != WAIT_TIMED_OUT_RC)
        AtomicAdd((volatile long *)&smp.waitBadReturn, 1);
    if (c->a[0] != before)
        AtomicAdd((volatile long *)&smp.argChanged, 1);
    AtomicAdd((volatile long *)&smp.argInside, -1);
    return 0;
}

/* A mutex held across a wait: the other requests that come in meanwhile have to queue for it. */
static unsigned long DoSmpMutexWait(void)
{
    unsigned long n, v;

    if (!ready) return ERR_FAILED;
    n = (unsigned long)AtomicAdd((volatile long *)&smp.waitInside, 1) + 1;
    AtomicMax(&smp.waitMaxInside, n);
    AtomicAdd((volatile long *)&smp.waitCalls, 1);
    KernRequestExclusiveMutex(&mutex);
    if (AtomicAdd(&mutexHolders, 1) != 0) AtomicAdd((volatile long *)&smp.waitBroken, 1);
    v = *(volatile unsigned long *)&smp.waitCount;
    if (ow32_call16(DOWN_WAIT, 2) != WAIT_TIMED_OUT_RC)
        AtomicAdd((volatile long *)&smp.waitBadReturn, 1);
    *(volatile unsigned long *)&smp.waitCount = v + 1;
    AtomicAdd(&mutexHolders, -1);
    KernReleaseExclusiveMutex(&mutex);
    AtomicAdd((volatile long *)&smp.waitInside, -1);
    return 0;
}

static unsigned long DoSmpReset(void)
{
    unsigned long i;
    for (i = 0; i < sizeof smp / 4; i++) ((unsigned long *)&smp)[i] = 0;
    for (i = 0; i < sizeof intr / 4; i++) ((unsigned long *)&intr)[i] = 0;
    ow32_istack_waits = 0;
    return 0;
}

static unsigned long DoSmpStats(struct ow32_call *c)
{
    if (c->a[1] < sizeof smp) return ERR_FAILED;
    smp.ready = ready;
    return KernCopyOut(OW32_FLAT(c->a[0]), &smp, sizeof smp) ? ERR_FAILED : 0;
}

/* What can go wrong with one interrupt stack and several processors: two of them inside at once, an update lost, a
   value on the stack changed.  The stack lock of kit\intr.asm has to prevent all three. */
static void IntrProbe(unsigned long op)
{
    volatile unsigned long mark[16];
    unsigned long n, i, cpu = 1UL << (ApicId() & 31);

    n = (unsigned long)AtomicAdd(&intrInside, 1) + 1;
    AtomicMax(&intr.maxInside, n);
    for (i = 0; i < 16; i++) mark[i] = (op << 24) ^ (cpu << 8) ^ i;
    if (op == OP_TICK) {
        AtomicAdd((volatile long *)&intr.tickCalls, 1);
        AtomicOr(&intr.tickCpuMask, cpu);
    } else {
        AtomicAdd((volatile long *)&intr.taskCalls, 1);
        AtomicOr(&intr.taskCpuMask, cpu);
    }
    SlowIncrement(&intr.counter, &intrHolders, &intr.broken);
    Busy(200);
    for (i = 0; i < 16; i++)
        if (mark[i] != ((op << 24) ^ (cpu << 8) ^ i)) { AtomicAdd((volatile long *)&intr.badStack, 1); break; }
    AtomicAdd(&intrInside, -1);
}

static unsigned long DoIntrStats(struct ow32_call *c)
{
    if (c->a[1] < sizeof intr) return ERR_FAILED;
    intr.waits = ow32_istack_waits;
    return KernCopyOut(OW32_FLAT(c->a[0]), &intr, sizeof intr) ? ERR_FAILED : 0;
}

static struct ow32_stackstats stacks;

unsigned long CpuId1(void);                 /* CPUID leaf 1, EBX: the APIC id is in bits 24 to 31 */
#pragma aux CpuId1 = "mov eax, 1" 0x0f 0xa2 value [ebx] modify exact [eax ebx ecx edx];

static void StackCheck(void)
{
    unsigned long ss = ow32_get_ss(), id = CpuId1() >> 24;

    if (stacks.calls++ == 0)
        stacks.selector = ss;
    else if (ss != stacks.selector) {
        stacks.different++;
        stacks.other = ss;
    }
    if (id < 32)
        stacks.cpuMask |= 1UL << id;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    coreCalls++;
    StackCheck();
    if (!started) {
        started = 1;                        /* before anything that can wait */
        CoreSetup();
    }
    if (ready) {
        KernAcquireSpinLock(&spin);
        lockedCalls++;
        KernReleaseSpinLock(&spin);
    }
    switch (op) {
    case OP_SETUP:   return 0;
    case OP_READ:    return DoRead(pcall);
    case OP_WRITE:   return DoWrite(pcall);
    case OP_GETINFO: return DoGetInfo(pcall);
    case OP_UPPER:   return DoUpper(pcall);
    case OP_TIMERSTATS: return DoTimerStats(pcall);
    case OP_PCISCAN: return DoPciScan(pcall);
    case OP_MMIO:    return DoMmio(pcall);
    case OP_SMP_PLAIN:
    case OP_SMP_SPIN:
    case OP_SMP_MUTEX: return DoSmpProbe(op);
    case OP_SMP_RESET: return DoSmpReset();
    case OP_SMP_STATS: return DoSmpStats(pcall);
    case OP_ISETUP:    OW32_INTERRUPT_SETUP(); return 0;
    case OP_SMP_ARGS:  return DoSmpArgs(pcall);
    case OP_SMP_ISTATS: return DoIntrStats(pcall);
    case OP_SMP_SSCHECK:
        if (pcall->a[1] < sizeof stacks) return ERR_FAILED;
        return KernCopyOut(OW32_FLAT(pcall->a[0]), &stacks, sizeof stacks) ? ERR_FAILED : 0;
    case OP_SMP_MUTEXWAIT: return DoSmpMutexWait();
    }
    return ERR_FAILED;
}
