/* timertest.c - interrupt-time calls into the 32-bit core of OW32PDD.SYS, through the timer handler.
   1: the handler counts in 16-bit code only;  2: it also calls the core (CALL32I);  3: the same while the test keeps
   the driver busy with reads and IOCtls, so that ticks interrupt 32-bit code.  The timer is always disarmed at the end. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT            0xA6
#define F_UPPER        0x02
#define F_TIMER_16     0x03
#define F_TIMER_32     0x04
#define F_TIMER_STOP   0x05
#define F_TIMERSTATS   0x06

struct timerinfo { ULONG ticks16, mode, armRc, ticks32, onOwnStack, irqsOn, sum; };

static HFILE h;
static int bad = 0;

static ULONG cmd(ULONG fn)
{
    ULONG pl = 0, dl = 0;
    return DosDevIOCtl(h, CAT, fn, NULL, 0, &pl, NULL, 0, &dl);
}

static struct timerinfo stats(const char *when)
{
    struct timerinfo t;
    ULONG pl = 0, dl = sizeof t, rc;
    memset(&t, 0, sizeof t);
    rc = DosDevIOCtl(h, CAT, F_TIMERSTATS, NULL, 0, &pl, &t, sizeof t, &dl);
    printf("  [%s] rc=%lu ticks16=%lu mode=%lu armRc=%lu ticks32=%lu ownStack=%lu irqsOn=%lu\n",
           when, rc, t.ticks16, t.mode, t.armRc, t.ticks32, t.onOwnStack, t.irqsOn);
    if (rc) bad++;
    return t;
}

#define CHECK(c, text) do { if (!(c)) { printf("  <<< BAD: %s\n", text); bad++; } } while (0)

int main(void)
{
    ULONG rc, act = 0, n, pl, dl, rounds = 0, start, now;
    static char buf[64], out[32];
    struct timerinfo a, b, c;

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32DK$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32DK$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    printf("1: timer handler, 16-bit only\n");
    a = stats("before");
    rc = cmd(F_TIMER_16);
    printf("  arm: rc=%lu\n", rc);
    DosSleep(2000);
    b = stats("after 2 s");
    CHECK(rc == 0 && b.ticks16 - a.ticks16 >= 20, "ticks in 16-bit code");
    CHECK(b.ticks32 == a.ticks32, "no 32-bit calls in mode 1");
    rc = cmd(F_TIMER_STOP);
    DosSleep(300);
    a = stats("stopped");
    DosSleep(700);
    b = stats("stopped, 0.7 s later");
    CHECK(rc == 0 && b.ticks16 == a.ticks16 && b.mode == 0, "disarmed");

    printf("2: timer handler calling the 32-bit core (CALL32I)\n");
    a = stats("before");
    rc = cmd(F_TIMER_32);
    printf("  arm: rc=%lu\n", rc);
    DosSleep(3000);
    b = stats("after 3 s");
    CHECK(rc == 0 && b.ticks32 - a.ticks32 >= 30, "ticks reached the core");
    CHECK(b.onOwnStack == b.ticks32, "every call ran on the private stack");
    CHECK(b.irqsOn == 0, "interrupts were off in the core");

    printf("3: the same while reads and IOCtls keep the core busy (5 s)\n");
    DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &start, sizeof start);
    do {
        memset(buf, 0, sizeof buf);
        rc = DosRead(h, buf, 40, &n);
        if (rc || n != 36 || memcmp(buf, "Hello from the OW32DK", 21)) { printf("  round %lu read: rc=%lu n=%lu  <<< BAD\n", rounds, rc, n); bad++; break; }
        pl = 4; dl = sizeof out;
        rc = DosDevIOCtl(h, CAT, F_UPPER, "abc", 4, &pl, out, sizeof out, &dl);
        if (rc || strcmp(out, "ABC")) { printf("  round %lu ioctl: rc=%lu  <<< BAD\n", rounds, rc); bad++; break; }
        rounds++;
        DosQuerySysInfo(QSV_MS_COUNT, QSV_MS_COUNT, &now, sizeof now);
    } while (now - start < 5000);
    c = stats("after the busy 5 s");
    printf("  busy rounds: %lu\n", rounds);
    CHECK(c.ticks32 - b.ticks32 >= 50, "ticks continued during the load");
    CHECK(c.onOwnStack == c.ticks32 && c.irqsOn == 0, "stack and interrupt state stayed right");

    rc = cmd(F_TIMER_STOP);
    DosSleep(300);
    a = stats("stopped");
    DosSleep(700);
    b = stats("stopped, 0.7 s later");
    CHECK(rc == 0 && b.ticks16 == a.ticks16 && b.ticks32 == a.ticks32, "disarmed");

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
