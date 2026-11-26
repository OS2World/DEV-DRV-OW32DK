/* ntftest.c - the waiting and notification sample OW32NTF.SYS (device OW32NTF$).
   1: a read with no time limit set to 0 returns at once, with nothing;
   2: a read with a time limit returns after it, with nothing;
   3: waiting reads: 60 messages in order, woken by the interrupt-time ProcRun;
   4: five threads read at once: every message arrives exactly once;
   5: a program killed while its read waits for ever ends, and the driver goes on working;
   6: an event semaphore: posted for new messages, quiet after it is unregistered;
   7: a program that ends without unregistering its semaphore: the driver closes it;
   8: messages nobody read are dropped when the last program closes the device.
   The program starts itself again for 5 and 7 (arguments "block" and "sem").
   "ntftest soak [seconds]" instead looks for lost wake-ups: ONE reader, one event every tick.  With one reader nobody
   else can hide a lost wake-up: the read would only come back when its 500 ms slice runs out. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAT         0xAA
#define F_START     0x01
#define F_STOP      0x02
#define F_TIMEOUT   0x03
#define F_REGSEM    0x04
#define F_UNREGSEM  0x05
#define F_STATS     0x06
#define FOREVER     0xFFFFFFFFUL

struct stats {
    ULONG ticks, produced, consumed, dropped, waits, wokenByRun, sliceEnds, foundAfterSlice, timeouts, interrupted,
          awakened, semOpens, semCloses, lastOpenRc, armed, armRefused, hookRuns, posts, alreadyPosted, postErrors,
          lastPostRc, hookSetupRc, waitingNow, maxWaiting, beaten;
};

static int bad = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static HFILE openDev(void)
{
    HFILE h = 0;
    ULONG act = 0, rc;

    rc = DosOpen((PCSZ) "OW32NTF$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    if (rc) { printf("DosOpen(OW32NTF$): rc=%lu\nRESULT: 1 BAD\n", rc); exit(1); }
    return h;
}

static ULONG ctl(HFILE h, ULONG fn, void *parm, ULONG parmLen)
{
    ULONG pl = parmLen, dl = 0;
    return DosDevIOCtl(h, CAT, fn, parm, parmLen, &pl, NULL, 0, &dl);
}

static ULONG start(HFILE h, USHORT ticks)   { return ctl(h, F_START, &ticks, sizeof ticks); }
static ULONG setTimeout(HFILE h, ULONG ms)  { return ctl(h, F_TIMEOUT, &ms, sizeof ms); }
static ULONG regSem(HFILE h, ULONG sem)     { return ctl(h, F_REGSEM, &sem, sizeof sem); }

static struct stats getStats(HFILE h)
{
    struct stats s;
    ULONG pl = 0, dl = sizeof s, rc;

    memset(&s, 0, sizeof s);
    rc = DosDevIOCtl(h, CAT, F_STATS, NULL, 0, &pl, &s, sizeof s, &dl);
    CHECK(rc == 0, "statistics rc=%lu", rc);
    return s;
}

static ULONG now(void)
{
    ULONG t = 0;
    DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &t, sizeof t);
    return t;
}

/* ---- 4: several readers ---------------------------------------------------- */
#define READERS   5
#define WANTED    150
static volatile int stopReaders;
static unsigned char seen[4096];
static ULONG readerGot[READERS], twice, readerErrors, base;

static void reader(void *arg)
{
    int me = (int) (long) arg;
    ULONG msg[4], n, rc, i;
    HFILE own = openDev();                  /* each reader has its own open of the device */

    while (!stopReaders) {
        rc = DosRead(own, msg, sizeof msg, &n);
        if (rc) { __sync_add_and_fetch(&readerErrors, 1); break; }
        for (i = 0; i < n / 4; i++) {
            ULONG k = msg[i] - base;
            if (k < sizeof seen && __sync_lock_test_and_set(&seen[k], 1)) __sync_add_and_fetch(&twice, 1);
            readerGot[me]++;
        }
    }
    DosClose(own);
}

/* ---- the child programs ---------------------------------------------------- */
static int childBlock(void)
{
    HFILE h = openDev();
    ULONG msg, n;

    setTimeout(h, FOREVER);
    DosRead(h, &msg, sizeof msg, &n);       /* the source is stopped: this waits until we are killed */
    return 7;                               /* not expected */
}

static int childSem(void)
{
    HFILE h = openDev();
    HEV sem = 0;

    if (DosCreateEventSem(NULL, &sem, DC_SEM_SHARED, FALSE)) return 2;
    return regSem(h, sem) ? 3 : 0;          /* ends without unregistering and without closing the device */
}

static ULONG startChild(const char *self, const char *what, PID *pid)
{
    static char args[600], fail[100];
    RESULTCODES res;
    size_t n = strlen(self);
    ULONG rc;

    memset(args, 0, sizeof args);
    strcpy(args, self);
    strcpy(args + n + 1, what);             /* "program\0argument\0\0" */
    rc = DosExecPgm(fail, sizeof fail, EXEC_ASYNCRESULT, (PCSZ) args, NULL, &res, (PCSZ) self);
    *pid = res.codeTerminate;
    return rc;
}

/* waits up to ms for the child; returns 1 if it ended */
static int childEnded(PID pid, ULONG ms, RESULTCODES *res)
{
    ULONG t0 = now();
    PID done = 0;

    for (;;) {
        ULONG rc = DosWaitChild(DCWA_PROCESS, DCWW_NOWAIT, res, &done, pid);
        if (rc == 0 && done == pid) return 1;
        if (rc != ERROR_CHILD_NOT_COMPLETE || now() - t0 > ms) return 0;
        DosSleep(50);
    }
}

static int soak(ULONG seconds)
{
    HFILE h = openDev();
    struct stats a, b;
    ULONG msg[64], n, rc = 0, i, t0, t, last, gap, maxGap = 0, longGaps = 0, got = 0, prev = 0, missing = 0, reads = 0;

    setTimeout(h, FOREVER);
    a = getStats(h);
    rc = start(h, 1);
    printf("soak: one reader, one event every timer tick, %lu s\n", seconds);
    CHECK(rc == 0, "start rc=%lu", rc);
    t0 = last = now();
    while (rc == 0 && (t = now()) - t0 < seconds * 1000UL) {
        rc = DosRead(h, msg, sizeof msg, &n);
        if (rc || n == 0) { CHECK(0, "read rc=%lu bytes=%lu", rc, n); break; }
        t = now();
        gap = t - last;
        last = t;
        if (reads++) {
            if (gap > maxGap) maxGap = gap;
            if (gap >= 400) longGaps++;
        }
        for (i = 0; i < n / 4; i++, got++) {
            if (got && msg[i] != prev + 1) missing++;
            prev = msg[i];
        }
    }
    ctl(h, F_STOP, NULL, 0);
    b = getStats(h);
    printf("  messages %lu in %lu reads, out of order or missing %lu, dropped %lu\n", got, reads, missing,
           b.dropped - a.dropped);
    printf("  waits %lu: woken by ProcRun %lu, slice ran out %lu, with a message waiting %lu\n", b.waits - a.waits,
           b.wokenByRun - a.wokenByRun, b.sliceEnds - a.sliceEnds, b.foundAfterSlice - a.foundAfterSlice);
    printf("  longest time between two reads %lu ms; times of 400 ms or more: %lu\n", maxGap, longGaps);
    printf("  => lost wake-ups: %s\n", b.foundAfterSlice != a.foundAfterSlice ? "SEEN (or a very late one)" : "none seen");
    CHECK(got > seconds * 20 && missing == 0, "messages");
    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}

int main(int argc, char **argv)
{
    HFILE h;
    ULONG rc, n, msg[64], i, t0, ms, prev, got, waits, gaps;
    static char self[300];
    PPIB pib;
    PTIB tib;
    struct stats a, b;
    RESULTCODES res;
    PID pid = 0;
    HEV sem = 0;

    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc > 1 && !strcmp(argv[1], "block")) return childBlock();
    if (argc > 1 && !strcmp(argv[1], "sem")) return childSem();
    if (argc > 1 && !strcmp(argv[1], "soak")) return soak(argc > 2 ? strtoul(argv[2], NULL, 10) : 60);
    DosGetInfoBlocks(&tib, &pib);
    DosQueryModuleName(pib->pib_hmte, sizeof self, (PCHAR) self);

    h = openDev();
    printf("DosOpen(OW32NTF$): rc=0\n");
    a = getStats(h);
    printf("  context hook set up at startup: rc=%lu\n", a.hookSetupRc);
    CHECK(a.hookSetupRc == 0, "no context hook");

    printf("1: time limit 0: a read returns at once\n");
    setTimeout(h, 0);
    t0 = now();
    rc = DosRead(h, msg, sizeof msg, &n);
    ms = now() - t0;
    printf("  rc=%lu bytes=%lu after %lu ms\n", rc, n, ms);
    CHECK(rc == 0 && n == 0 && ms < 100, "non-waiting read");

    printf("2: time limit 1200 ms, no events\n");
    setTimeout(h, 1200);
    a = getStats(h);
    t0 = now();
    rc = DosRead(h, msg, sizeof msg, &n);
    ms = now() - t0;
    b = getStats(h);
    printf("  rc=%lu bytes=%lu after %lu ms (%lu waits, %lu time-outs)\n", rc, n, ms, b.waits - a.waits,
           b.timeouts - a.timeouts);
    CHECK(rc == 0 && n == 0 && ms >= 1100 && ms < 1900 && b.timeouts == a.timeouts + 1, "time limit");

    printf("3: waiting reads, one event every 3 timer ticks\n");
    setTimeout(h, FOREVER);
    a = getStats(h);
    rc = start(h, 3);
    CHECK(rc == 0, "start rc=%lu", rc);
    t0 = now();
    prev = 0; got = 0; gaps = 0;
    while (got < 60 && rc == 0) {
        rc = DosRead(h, msg, sizeof msg, &n);
        if (rc || n == 0) { CHECK(0, "read rc=%lu bytes=%lu", rc, n); break; }
        for (i = 0; i < n / 4; i++, got++) {
            if (got && msg[i] != prev + 1) gaps++;
            prev = msg[i];
        }
    }
    ms = now() - t0;
    b = getStats(h);
    waits = b.waits - a.waits;
    printf("  %lu messages in %lu ms, out of order or missing %lu\n", got, ms, gaps);
    printf("  waits %lu: woken by ProcRun %lu, slice ran out %lu (message found then %lu); threads woken %lu\n", waits,
           b.wokenByRun - a.wokenByRun, b.sliceEnds - a.sliceEnds, b.foundAfterSlice - a.foundAfterSlice,
           b.awakened - a.awakened);
    CHECK(got >= 60 && gaps == 0, "messages");
    CHECK(b.wokenByRun - a.wokenByRun >= 50, "reads were not woken by ProcRun");

    printf("4: %d threads read at once, one event every tick\n", READERS);
    ctl(h, F_STOP, NULL, 0);
    setTimeout(h, 700);
    a = getStats(h);
    base = a.produced;                      /* the first new message is at least this number */
    rc = start(h, 1);
    CHECK(rc == 0, "start rc=%lu", rc);
    {
        TID tid[READERS];
        ULONG total = 0, last, first = 0, missing = 0, waiting = 0, readers = 0;

        for (i = 0; i < READERS; i++)
            tid[i] = _beginthread(reader, NULL, 65536, (void *) (long) i);
        DosSleep(WANTED * 32UL);
        waiting = getStats(h).maxWaiting;
        ctl(h, F_STOP, NULL, 0);
        DosSleep(300);
        stopReaders = 1;                    /* each read ends within its 700 ms */
        for (i = 0; i < READERS; i++) {
            TID t = tid[i];
            DosWaitThread(&t, DCWW_WAIT);
        }
        for (i = 0; i < READERS; i++) total += readerGot[i];
        for (i = 0; i < sizeof seen; i++) if (seen[i]) { first = i; break; }
        for (last = sizeof seen - 1; last > first && !seen[last]; last--) ;
        for (i = first; i <= last; i++) if (!seen[i]) missing++;
        b = getStats(h);
        printf("  per thread: %lu %lu %lu %lu %lu, total %lu; twice %lu, missing %lu, errors %lu, dropped %lu\n",
               readerGot[0], readerGot[1], readerGot[2], readerGot[3], readerGot[4], total, twice, missing,
               readerErrors, b.dropped - a.dropped);
        for (i = 0; i < READERS; i++) if (readerGot[i]) readers++;
        printf("  most reads waiting in the driver at once: %lu; woke and found nothing: %lu; threads that got messages: %lu\n",
               waiting, b.beaten - a.beaten, readers);
        CHECK(waiting == READERS, "the %d reads did not wait at the same time", READERS);
        CHECK(total >= WANTED / 2 && twice == 0 && missing == 0 && readerErrors == 0
              && total == b.consumed - a.consumed, "several readers");
        CHECK(b.produced == b.consumed, "messages left over: produced %lu consumed %lu", b.produced, b.consumed);
    }

    printf("5: kill a program while its read waits for ever\n");
    a = getStats(h);
    rc = startChild(self, "block", &pid);
    CHECK(rc == 0, "starting the child rc=%lu", rc);
    if (rc == 0) {
        DosSleep(1700);
        CHECK(!childEnded(pid, 0, &res), "the child did not wait");
        t0 = now();
        rc = DosKillProcess(DKP_PROCESS, pid);
        i = childEnded(pid, 5000, &res);
        ms = now() - t0;
        b = getStats(h);
        printf("  kill rc=%lu, child ended=%lu after %lu ms, interrupted waits %lu\n", rc, i, ms,
               b.interrupted - a.interrupted);
        CHECK(rc == 0 && i == 1 && b.interrupted == a.interrupted + 1, "kill while waiting");
    }
    setTimeout(h, 200);
    rc = DosRead(h, msg, sizeof msg, &n);
    CHECK(rc == 0 && n == 0, "driver after the kill rc=%lu bytes=%lu", rc, n);

    printf("6: event semaphore, one event every 3 ticks\n");
    rc = DosCreateEventSem(NULL, &sem, DC_SEM_SHARED, FALSE);
    CHECK(rc == 0, "creating the semaphore rc=%lu", rc);
    rc = regSem(h, 0x7FFFFFFFUL);
    printf("  registering a handle that is no semaphore: rc=%lu\n", rc);
    CHECK(rc != 0, "a bad handle was accepted");
    setTimeout(h, 0);
    a = getStats(h);
    rc = regSem(h, sem);
    printf("  register: rc=%lu (driver's open rc %lu)\n", rc, getStats(h).lastOpenRc);
    CHECK(rc == 0, "register");
    if (rc == 0) {
        ULONG rounds, count, timedOut = 0;

        start(h, 3);
        prev = 0; got = 0; gaps = 0;
        for (rounds = 0; rounds < 30; rounds++) {
            rc = DosWaitEventSem(sem, 2000);
            if (rc) { timedOut++; if (timedOut > 2) break; }
            DosResetEventSem(sem, &count);
            for (;;) {                      /* take everything: one post can stand for several messages */
                if (DosRead(h, msg, sizeof msg, &n) || n == 0) break;
                for (i = 0; i < n / 4; i++, got++) {
                    if (got && msg[i] != prev + 1) gaps++;
                    prev = msg[i];
                }
            }
        }
        b = getStats(h);
        printf("  %lu waits (%lu timed out), %lu messages, out of order or missing %lu\n", rounds, timedOut, got, gaps);
        printf("  hook armed %lu (refused %lu), hook ran %lu: posts %lu, already posted %lu, errors %lu (last %lu)\n",
               b.armed - a.armed, b.armRefused - a.armRefused, b.hookRuns - a.hookRuns, b.posts - a.posts,
               b.alreadyPosted - a.alreadyPosted, b.postErrors - a.postErrors, b.lastPostRc);
        CHECK(rounds == 30 && timedOut == 0 && gaps == 0 && got >= 25, "semaphore notification");
        CHECK(b.posts - a.posts >= 25 && b.postErrors == a.postErrors, "posts");
        rc = ctl(h, F_UNREGSEM, NULL, 0);
        DosResetEventSem(sem, &count);
        rc = DosWaitEventSem(sem, 700);     /* the source still runs */
        printf("  after unregistering: wait rc=%lu (640 = time-out)\n", rc);
        CHECK(rc == ERROR_TIMEOUT, "posted after unregistering");
        ctl(h, F_STOP, NULL, 0);
    }
    DosCloseEventSem(sem);

    printf("7: a program that ends with its semaphore registered\n");
    a = getStats(h);
    rc = startChild(self, "sem", &pid);
    CHECK(rc == 0, "starting the child rc=%lu", rc);
    if (rc == 0) {
        i = childEnded(pid, 5000, &res);
        DosSleep(200);
        b = getStats(h);
        printf("  child ended=%lu with code %lu; semaphores opened %lu, closed %lu\n", i, res.codeResult,
               b.semOpens - a.semOpens, b.semCloses - a.semCloses);
        CHECK(i == 1 && res.codeResult == 0 && b.semOpens == a.semOpens + 1 && b.semCloses == a.semCloses + 1,
              "cleanup at close");
    }

    printf("8: messages left in the queue are dropped at the last close\n");
    start(h, 1);
    DosSleep(500);                          /* nobody reads: messages pile up */
    ctl(h, F_STOP, NULL, 0);
    a = getStats(h);
    DosClose(h);
    h = openDev();
    setTimeout(h, 0);
    rc = DosRead(h, msg, sizeof msg, &n);
    b = getStats(h);
    printf("  queued before closing %lu; read after opening again: rc=%lu bytes=%lu\n", a.produced - a.consumed, rc, n);
    CHECK(a.produced - a.consumed >= 5 && rc == 0 && n == 0 && b.produced == b.consumed, "old messages survived");
    setTimeout(h, FOREVER);

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
