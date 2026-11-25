/* pddtest.c - tests OW32PDD.SYS (device OW32DK$): read, write and the two IOCtls, all served by the 32-bit core. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define OW32_CATEGORY 0xA6
#define OW32_GETINFO  0x01
#define OW32_UPPER    0x02

#pragma pack(1)
struct stats { ULONG writes, bytesWritten, checksum, ioctls; };
struct info  { ULONG signature, pointerSize; struct stats s; ULONG coreCalls, coreSeed, coreFill, setupRc, lockedCalls, heapKB, heapOk, downEcho, linDevHlp, linKee, downCalls; };
#pragma pack()

static int bad = 0;
static HFILE h;

static struct info getinfo(void)
{
    struct info i;
    ULONG pl = 0, dl = sizeof i, rc;
    memset(&i, 0, sizeof i);
    rc = DosDevIOCtl(h, OW32_CATEGORY, OW32_GETINFO, NULL, 0, &pl, &i, sizeof i, &dl);
    printf("IOCtl GETINFO: rc=%lu signature=0x%08lX pointer size=%lu writes=%lu bytes=%lu sum=%lu ioctls=%lu\n",
           rc, i.signature, i.pointerSize, i.s.writes, i.s.bytesWritten, i.s.checksum, i.s.ioctls);
    if (rc || i.signature != 0x3233574FUL || i.pointerSize != 4) { printf("  <<< BAD\n"); bad++; }
    {
        /* the core's own globals: the initialized one counts the GETINFO calls, the zeroed one counts all calls */
        static ULONG gets = 0, lastCalls = 0, firstSeed = 0;
        if (!gets) firstSeed = i.coreSeed;
        printf("  core globals: calls=%lu seed=0x%08lX big array kept=%lu\n", i.coreCalls, i.coreSeed, i.coreFill);
        if ((i.coreSeed & 0xFFFF0000UL) != 0x5EED0000UL || i.coreSeed != firstSeed + gets || i.coreCalls <= lastCalls
            || i.coreFill != 1) { printf("  <<< BAD globals\n"); bad++; }
        printf("  kernel memory and locks: setup rc=%lu locked calls=%lu heap=%lu KB kept=%lu\n",
               i.setupRc, i.lockedCalls, i.heapKB, i.heapOk);
        if (i.setupRc || i.lockedCalls != i.coreCalls || i.heapKB != 1024 || i.heapOk != 1) {
            printf("  <<< BAD memory or locks\n"); bad++;
        }
        printf("  calls down to 16-bit: echo=0x%08lX VirtToLin=0x%08lX KernSelToFlat=0x%08lX count=%lu\n",
               i.downEcho, i.linDevHlp, i.linKee, i.downCalls);
        if (i.downEcho != 0x12345679UL || !i.linDevHlp || i.linDevHlp != i.linKee) {
            printf("  <<< BAD call down\n"); bad++;
        }
        lastCalls = i.coreCalls;
        gets++;
    }
    return i;
}

int main(void)
{
    static char buf[256], out[128], big[4000];
    static const char expect[] = "Hello from the OW32DK 32-bit core.\r\n";
    ULONG rc, act = 0, n = 0, pl, dl, i, sum;
    struct info a, b;
    int round;

    setvbuf(stdout, NULL, _IONBF, 0);      /* the log must show how far a run got if the system traps */

    rc = DosOpen((PCSZ) "OW32DK$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32DK$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    /* IOCtl first: virtual addresses only, the simplest path */
    a = getinfo();
    {
        static char in[] = "the 32-bit core says hello, Open Watcom!";
        memset(out, 0, sizeof out);
        pl = sizeof in; dl = sizeof out;
        rc = DosDevIOCtl(h, OW32_CATEGORY, OW32_UPPER, in, sizeof in, &pl, out, sizeof out, &dl);
        printf("IOCtl UPPER: rc=%lu '%s'\n", rc, out);
        if (rc || strcmp(out, "THE 32-BIT CORE SAYS HELLO, OPEN WATCOM!")) { printf("  <<< BAD\n"); bad++; }
    }

    /* read: the request packet carries the physical address of the buffer */
    memset(buf, 0, sizeof buf);
    rc = DosRead(h, buf, sizeof buf, &n);
    printf("DosRead: rc=%lu n=%lu '%.*s'\n", rc, n, (int) (n > 2 ? n - 2 : n), buf);
    if (rc || n != sizeof expect - 1 || memcmp(buf, expect, n)) { printf("  <<< BAD\n"); bad++; }
    memset(buf, 0, sizeof buf);
    rc = DosRead(h, buf, 5, &n);
    printf("DosRead(5): rc=%lu n=%lu '%.5s'\n", rc, n, buf);
    if (rc || n != 5 || memcmp(buf, expect, 5) || buf[5]) { printf("  <<< BAD\n"); bad++; }

    /* write: the core sums the bytes */
    a = getinfo();
    for (i = 0, sum = 0; i < sizeof big; i++) { big[i] = (char) (i * 7 + 3); sum += (unsigned char) big[i]; }
    rc = DosWrite(h, big, sizeof big, &n);
    printf("DosWrite(%u): rc=%lu n=%lu\n", (unsigned) sizeof big, rc, n);
    if (rc || n != sizeof big) { printf("  <<< BAD\n"); bad++; }
    b = getinfo();
    if (b.s.checksum - a.s.checksum != sum || b.s.bytesWritten - a.s.bytesWritten != sizeof big) {
        printf("  checksum delta %lu expected %lu  <<< BAD\n", b.s.checksum - a.s.checksum, sum);
        bad++;
    } else {
        printf("  checksum of the written data matches (%lu)\n", sum);
    }

    /* repeat many times: the thunk must stay stable */
    for (round = 0; round < 2000; round++) {
        memset(buf, 0, 40);
        rc = DosRead(h, buf, 40, &n);
        if (rc || n != sizeof expect - 1 || memcmp(buf, expect, n)) { printf("round %d read: rc=%lu n=%lu  <<< BAD\n", round, rc, n); bad++; break; }
        pl = 4; dl = sizeof out;
        rc = DosDevIOCtl(h, OW32_CATEGORY, OW32_UPPER, "abc", 4, &pl, out, sizeof out, &dl);
        if (rc || strcmp(out, "ABC")) { printf("round %d ioctl: rc=%lu  <<< BAD\n", round, rc); bad++; break; }
    }
    printf("2000 rounds of read + IOCtl: %s\n", round == 2000 ? "done" : "stopped");

    a = getinfo();      /* the globals after more than 4000 further calls */
    {
        /* many round trips core -> 16-bit -> core */
        struct info g;
        ULONG pl, dl, rc2, k;
        for (k = 0; k < 500; k++) {
            pl = 0; dl = sizeof g;
            rc2 = DosDevIOCtl(h, OW32_CATEGORY, OW32_GETINFO, NULL, 0, &pl, &g, sizeof g, &dl);
            if (rc2 || g.downEcho != 0x12345679UL || g.linDevHlp != g.linKee) { printf("round %lu call down  <<< BAD\n", k); bad++; break; }
        }
        printf("500 more GETINFO rounds with calls down: %s (calls down: %lu)\n", k == 500 ? "done" : "stopped", g.downCalls);
    }
    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
