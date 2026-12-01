/* sscheck.c - do all processors run CALL32 calls on the same stack selector?
   Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.

   CALL32I (the interrupt-time entry) loads the stack selector that OW32_INTERRUPT_SETUP saved from one CALL32 call,
   on whatever processor the interrupt arrives.  This program checks the assumption behind that, with task-time
   calls only: nothing here uses CALL32I, a timer or an interrupt.  Run it on a computer with several processors,
   with OW32PDD.SYS loaded, BEFORE any test that arms a timer or an interrupt handler.
   usage: sscheck [seconds, default 10] */
#define INCL_DOS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>

#define CAT          0xA6
#define F_PLAIN      0x0A
#define F_SSCHECK    0x15
#define QSV_CPUS     26
#define MAX_THREADS  32

struct stackstats { ULONG selector, calls, different, other, cpuMask; };

static HFILE h;
static volatile int stop;

static ULONG ctl(ULONG fn, void *data, ULONG len)
{
    ULONG parm = 0, plen = 0, dlen = len;

    return DosDevIOCtl(h, CAT, fn, &parm, sizeof parm, &plen, data, len, &dlen);
}

static void worker(void *unused)
{
    ULONG dummy = 0;

    (void) unused;
    while (!stop)
        ctl(F_PLAIN, &dummy, sizeof dummy);
}

int main(int argc, char **argv)
{
    ULONG rc, act = 0, cpus = 1;
    struct stackstats s = { 0, 0, 0, 0, 0 };
    int seconds = argc > 1 ? atoi(argv[1]) : 10, threads, i, seen = 0;
    TID tid[MAX_THREADS];

    setvbuf(stdout, NULL, _IONBF, 0);
    if (DosQuerySysInfo(QSV_CPUS, QSV_CPUS, &cpus, sizeof cpus) || cpus == 0) cpus = 1;
    threads = (int) cpus * 2;
    if (threads < 4) threads = 4;
    if (threads > MAX_THREADS) threads = MAX_THREADS;
    printf("processors reported by OS/2: %lu\n", cpus);

    rc = DosOpen((PCSZ) "OW32DK$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    if (rc) { printf("DosOpen(OW32DK$): rc=%lu\nRESULT: BAD\n", rc); return 1; }
    for (i = 0; i < threads; i++)
        tid[i] = _beginthread(worker, NULL, 65536, NULL);
    DosSleep((ULONG) seconds * 1000);
    stop = 1;
    for (i = 0; i < threads; i++) {
        TID t = tid[i];

        DosWaitThread(&t, DCWW_WAIT);
    }
    rc = ctl(F_SSCHECK, &s, sizeof s);
    DosClose(h);
    if (rc) { printf("request failed: rc=%lu (is the loaded driver version 0.22?)\nRESULT: BAD\n", rc); return 1; }

    for (i = 0; i < 32; i++)
        if (s.cpuMask & (1UL << i)) seen++;
    printf("calls checked %lu, on %d processor(s), APIC id mask %08lX\n", s.calls, seen, s.cpuMask);
    printf("stack selector %04lX; calls on another selector: %lu", s.selector, s.different);
    if (s.different) printf(" (last one %04lX)", s.other);
    printf("\n");
    if (s.different) {
        printf("RESULT: BAD - the processors do not share one stack selector: do NOT run timer or interrupt tests\n");
        return 1;
    }
    if (seen < (int) cpus) {
        printf("RESULT: INCOMPLETE - the calls ran on %d of %lu processors\n", seen, cpus);
        return 2;
    }
    printf("RESULT: all good - the same stack selector on every processor\n");
    return 0;
}
