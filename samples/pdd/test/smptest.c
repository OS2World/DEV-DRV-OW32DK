/* smptest.c - OW32PDD.SYS with several processors.  Threads call the driver's probe requests at the same time.
   The probes take no arguments, so they are harmless even if the driver is entered by two processors together.
   1: can two requests be inside the driver at once, and on which processors do requests run?
   2: a counter updated under a spinlock loses no update;
   3: the same under a mutex;
   4: while a request waits in 16-bit code, does another one come in?
   5: the arguments of a call stay unchanged while the 32-bit core waits and other calls fill the driver's shared
      record: CALL32 gives every call its own copy (without that copy, most of these checks failed);
   6: a counter updated under a mutex that is held across a wait;
   7: the interrupt-time entry (CALL32I, one stack) from several processors: the threads use it at task time while the
      timer handler uses it too.  The count of calls that had to wait for the stack shows whether they ever met.
   usage: smptest [seconds per phase, default 5] */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAT          0xA6
#define F_GETINFO    0x01
#define F_PLAIN      0x0A
#define F_SPIN       0x0B
#define F_MUTEX      0x0C
#define F_RESET      0x0D
#define F_STATS      0x0E
#define F_WAIT       0x0F
#define F_ARGS       0x10
#define F_MWAIT      0x11
#define F_BSTATS     0x12
#define F_ICALL      0x13
#define F_ISTATS     0x14
#define F_TIMER_32   0x04
#define F_TIMER_STOP 0x05
#define QSV_CPUS     26
#define MAX_THREADS  32

struct smpstats {
    ULONG ready, entries, maxInside, overlapped, cpuMask;
    ULONG spinCalls, spinCount, spinBroken;
    ULONG mutexCalls, mutexCount, mutexBroken;
    ULONG argCalls, argChanged;
    ULONG argInside, argMaxInside;
    ULONG waitCalls, waitCount, waitBroken, waitInside, waitMaxInside, waitBadReturn;
};
struct intrstats {
    ULONG tickCalls, taskCalls, maxInside, tickCpuMask, taskCpuMask, counter, broken, badStack, waits;
};
struct blockstats { ULONG calls, inside, maxInside, entered, timedOut, otherReturn; };

static HFILE h;
static volatile int stop;
static volatile ULONG fn;
static ULONG calls[MAX_THREADS], errors[MAX_THREADS];
static int bad = 0;
static ULONG lastTotal;

#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static ULONG ctl(ULONG f, void *data, ULONG len)
{
    ULONG pl = 0, dl = len;
    return DosDevIOCtl(h, CAT, f, NULL, 0, &pl, data, len, &dl);
}

static void worker(void *arg)
{
    int me = (int) (long) arg;

    while (!stop) {
        if (ctl(fn, NULL, 0)) errors[me]++;
        calls[me]++;
    }
}

static void phase(const char *name, ULONG f, int threads, int seconds, struct smpstats *s)
{
    TID tid[MAX_THREADS];
    ULONG total = 0, errs = 0, rc;
    int i;

    rc = ctl(F_RESET, NULL, 0);
    CHECK(rc == 0, "reset rc=%lu", rc);
    stop = 0;
    fn = f;
    memset(calls, 0, sizeof calls);
    memset(errors, 0, sizeof errors);
    printf("%s: %d threads, %d s\n", name, threads, seconds);
    for (i = 0; i < threads; i++)
        tid[i] = _beginthread(worker, NULL, 65536, (void *) (long) i);
    DosSleep(seconds * 1000UL);
    stop = 1;
    for (i = 0; i < threads; i++) {
        TID t = tid[i];
        DosWaitThread(&t, DCWW_WAIT);
        total += calls[i];
        errs += errors[i];
    }
    memset(s, 0, sizeof *s);
    rc = ctl(F_STATS, s, sizeof *s);
    CHECK(rc == 0, "statistics rc=%lu", rc);
    printf("  calls made %lu (errors %lu)\n", total, errs);
    if (f == F_PLAIN || f == F_SPIN || f == F_MUTEX) {
        printf("  entered the core %lu, highest number inside %lu, overlapped %lu\n", s->entries, s->maxInside,
               s->overlapped);
        printf("  processors seen (mask by APIC id): %08lX\n", s->cpuMask);
    }
    CHECK(s->ready == 1, "locks not set up");
    CHECK(errs == 0, "%lu failed calls", errs);
    if (f == F_PLAIN || f == F_SPIN || f == F_MUTEX)
        CHECK(total > 0 && s->entries == total, "entry count %lu differs from calls made %lu", s->entries, total);
    lastTotal = total;
}

int main(int argc, char **argv)
{
    ULONG rc, act = 0, cpus = 1;
    unsigned char info[256];
    struct smpstats s;
    int seconds = argc > 1 ? atoi(argv[1]) : 5, threads;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (DosQuerySysInfo(QSV_CPUS, QSV_CPUS, &cpus, sizeof cpus) || cpus == 0) cpus = 1;
    threads = (int) cpus * 2;
    if (threads < 4) threads = 4;
    if (threads > MAX_THREADS) threads = MAX_THREADS;
    printf("processors reported by OS/2: %lu\n", cpus);

    rc = DosOpen((PCSZ) "OW32DK$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32DK$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }
    /* one request alone first: the driver sets up its locks on the first request */
    rc = ctl(F_GETINFO, info, sizeof info);
    CHECK(rc == 0, "first request rc=%lu", rc);

    phase("1: probe", F_PLAIN, threads, seconds, &s);
    printf("  => two requests inside the driver at the same time: %s\n", s.maxInside > 1 ? "YES" : "not observed");

    phase("2: spinlock", F_SPIN, threads, seconds, &s);
    printf("  locked updates %lu, counter %lu, two holders seen %lu\n", s.spinCalls, s.spinCount, s.spinBroken);
    CHECK(s.spinCalls == s.entries && s.spinCount == s.spinCalls && s.spinBroken == 0, "spinlock did not protect");

    phase("3: mutex", F_MUTEX, threads, seconds, &s);
    printf("  locked updates %lu, counter %lu, two holders seen %lu\n", s.mutexCalls, s.mutexCount, s.mutexBroken);
    CHECK(s.mutexCalls == s.entries && s.mutexCount == s.mutexCalls && s.mutexBroken == 0, "mutex did not protect");

    {
        struct blockstats b;

        phase("4: wait in 16-bit code", F_WAIT, threads, seconds, &s);
        memset(&b, 0, sizeof b);
        rc = ctl(F_BSTATS, &b, sizeof b);
        CHECK(rc == 0, "wait statistics rc=%lu", rc);
        printf("  waits %lu (timed out %lu, other %lu), most waiting at once %lu, another request came in during %lu\n",
               b.calls, b.timedOut, b.otherReturn, b.maxInside, b.entered);
        CHECK(lastTotal > 0 && b.calls == lastTotal && b.inside == 0, "wait counts");
        CHECK(b.otherReturn == 0, "a wait did not end by time-out");
        printf("  => another request can enter while one is waiting: %s\n", b.entered ? "YES" : "not observed");
    }

    phase("5: the shared call record across a wait", F_ARGS, threads, seconds, &s);
    printf("  checked %lu, arguments changed during the wait %lu, most requests in this path at once %lu\n",
           s.argCalls, s.argChanged, s.argMaxInside);
    CHECK(lastTotal > 0 && s.argCalls == lastTotal && s.waitBadReturn == 0, "argument probe");
    CHECK(s.argChanged == 0, "%lu calls saw their arguments change", s.argChanged);
    CHECK(s.argMaxInside > 1, "no two requests were in this path at once: the check proved nothing");

    phase("6: mutex held across a wait", F_MWAIT, threads, seconds, &s);
    printf("  locked updates %lu, counter %lu, two holders seen %lu, most requests in this path at once %lu\n",
           s.waitCalls, s.waitCount, s.waitBroken, s.waitMaxInside);
    CHECK(lastTotal > 0 && s.waitCalls == lastTotal && s.waitCount == s.waitCalls && s.waitBroken == 0
          && s.waitBadReturn == 0, "mutex held across a wait did not protect");

    {
        struct intrstats t;

        rc = ctl(F_TIMER_32, NULL, 0);
        CHECK(rc == 0, "arming the timer rc=%lu", rc);
        phase("7: interrupt-time entry from threads and the timer", F_ICALL, threads, seconds, &s);
        rc = ctl(F_TIMER_STOP, NULL, 0);
        CHECK(rc == 0, "disarming the timer rc=%lu", rc);
        DosSleep(200);
        memset(&t, 0, sizeof t);
        rc = ctl(F_ISTATS, &t, sizeof t);
        CHECK(rc == 0, "interrupt statistics rc=%lu", rc);
        printf("  timer calls %lu on processors %08lX, task calls %lu on processors %08lX\n", t.tickCalls,
               t.tickCpuMask, t.taskCalls, t.taskCpuMask);
        printf("  most inside at once %lu, counter %lu, two holders seen %lu, stack values changed %lu\n",
               t.maxInside, t.counter, t.broken, t.badStack);
        printf("  calls that waited for another processor to leave the stack: %lu\n", t.waits);
        CHECK(t.tickCalls > 0, "no timer calls");
        CHECK(t.taskCalls == lastTotal, "task calls");
        CHECK(t.maxInside == 1 && t.broken == 0 && t.badStack == 0 && t.counter == t.tickCalls + t.taskCalls,
              "the interrupt stack was not protected");
        printf("  => two processors wanted the interrupt stack at the same time: %s\n",
               t.waits ? "YES" : "not observed");
    }

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
