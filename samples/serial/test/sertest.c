/* sertest.c - the OW32DK serial sample (OW32SER.SYS, device OW32SER$, COM1 / IRQ 4): hardware interrupts.
   1: internal loopback of the UART: what is sent must come back;  2: the same many times, opening and closing;
   3: port not connected: the bytes leave through "transmitter empty" interrupts;  4: closed: no more interrupts. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT        0xA7
#define F_OPEN     0x01
#define F_CLOSE    0x02
#define F_SEND     0x03
#define F_RECEIVE  0x04
#define F_STATS    0x05

struct serstats {
    ULONG armed, irqRc, handlerCalls, claimed;
    ULONG irqs, txIrqs, rxIrqs, lineIrqs, txBytes, rxBytes, overruns, dropped, storms, txQueued;
};

static HFILE h;
static int bad = 0;

#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static ULONG ctl(ULONG fn, void *parm, ULONG plen, void *data, ULONG dlen)
{
    ULONG pl = plen, dl = dlen;
    return DosDevIOCtl(h, CAT, fn, parm, plen, &pl, data, dlen, &dl);
}

static struct serstats stats(const char *when)
{
    struct serstats s;
    ULONG rc;
    memset(&s, 0, sizeof s);
    rc = ctl(F_STATS, NULL, 0, &s, sizeof s);
    printf("  [%s] rc=%lu armed=%lu irqRc=%lu handler=%lu claimed=%lu tx=%lu rx=%lu line=%lu sent=%lu received=%lu "
           "overruns=%lu dropped=%lu storms=%lu queued=%lu\n", when, rc, s.armed, s.irqRc, s.handlerCalls, s.claimed,
           s.txIrqs, s.rxIrqs, s.lineIrqs, s.txBytes, s.rxBytes, s.overruns, s.dropped, s.storms, s.txQueued);
    CHECK(rc == 0, "stats");
    return s;
}

static unsigned char pat(ULONG seed, ULONG i)
{
    return (unsigned char) (seed + i * 13 + (i >> 8));
}

/* send len bytes through the loopback and collect them again; returns the number of bytes received correctly */
static ULONG roundTrip(ULONG seed, ULONG len)
{
    static unsigned char out[4096], in[4096];
    ULONG i, queued = 0, got = 0, n, t, rc;

    for (i = 0; i < len; i++) out[i] = pat(seed, i);
    rc = ctl(F_SEND, out, len, &queued, sizeof queued);
    if (rc || queued != len) { printf("  send rc=%lu queued=%lu\n", rc, queued); return 0; }
    for (t = 0; t < 200 && got < len; t++) {
        n = 0;
        rc = ctl(F_RECEIVE, &n, sizeof n, in + got, len - got);
        if (rc) { printf("  receive rc=%lu\n", rc); break; }
        got += n;
        if (got < len) DosSleep(10);
    }
    for (i = 0; i < got; i++)
        if (in[i] != out[i]) { printf("  byte %lu differs: %02X, sent %02X\n", i, in[i], out[i]); return i; }
    return got;
}

int main(void)
{
    ULONG rc, act = 0, n, i, ok;
    UCHAR loop;
    struct serstats a, b;

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32SER$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32SER$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    printf("0: what comes back through the loopback, for each setup\n");
    {
        static const UCHAR setups[] = { 0x01, 0x05, 0x03 };
        static const char *names[] = { "FIFO, 16 bytes per interrupt", "FIFO, 1 byte per interrupt", "no FIFO" };
        int k;
        for (k = 0; k < 3; k++) {
            static unsigned char out[40], in[256];
            ULONG queued = 0, got = 0, m, t;
            UCHAR f = setups[k];
            for (i = 0; i < sizeof out; i++) out[i] = (unsigned char) (0x41 + i);
            memset(in, 0xEE, sizeof in);
            rc = ctl(F_OPEN, &f, 1, NULL, 0);
            rc = rc ? rc : ctl(F_SEND, out, sizeof out, &queued, sizeof queued);
            for (t = 0; t < 30 && got < sizeof out; t++) {
                m = 0;
                if (ctl(F_RECEIVE, &m, sizeof m, in + got, sizeof in - got)) break;
                if (m) printf("    receive returned %lu\n", m);
                got += m;
                DosSleep(10);
            }
            printf("  %s: rc=%lu got %lu:", names[k], rc, got);
            for (i = 0; i < got && i < 40; i++) printf(" %02X", in[i]);
            printf("\n");
            if (f == 0x03)
                CHECK(rc == 0 && got == sizeof out && !memcmp(in, out, sizeof out), "loopback without FIFO");
            else
                printf("    (shown only: with the FIFO on, the loopback of the VirtualBox UART returns wrong data)\n");
        }
        ctl(F_CLOSE, NULL, 0, NULL, 0);
        stats("after the setups");
    }

    printf("1: UART loopback (FIFOs off), 3000 bytes\n");
    a = stats("closed");
    loop = 0x03;                        /* loopback, FIFOs off (see step 0) */
    rc = ctl(F_OPEN, &loop, 1, NULL, 0);
    printf("  open (loopback): rc=%lu\n", rc);
    CHECK(rc == 0, "open");
    if (rc) { stats("after failed open"); printf("RESULT: %d BAD\n", bad); return 1; }
    n = roundTrip(7, 3000);
    printf("  received back %lu of 3000 bytes\n", n);
    CHECK(n == 3000, "loopback data");
    b = stats("after loopback");
    CHECK(b.handlerCalls > a.handlerCalls && b.claimed > a.claimed, "interrupts arrived");
    CHECK(b.rxIrqs > 0 && b.txIrqs > 0, "receive and transmit interrupts");
    CHECK(b.storms == 0 && b.overruns == 0 && b.dropped == 0, "errors");

    printf("2: 200 rounds of 500 bytes, closing and opening every 20 rounds\n");
    ok = 0;
    for (i = 0; i < 200; i++) {
        if (i % 20 == 19) {
            rc = ctl(F_CLOSE, NULL, 0, NULL, 0);
            if (!rc) rc = ctl(F_OPEN, &loop, 1, NULL, 0);
            if (rc) { CHECK(0, "reopen rc=%lu at round %lu", rc, i); break; }
        }
        if (roundTrip(i, 500) != 500) { CHECK(0, "round %lu", i); break; }
        ok++;
    }
    printf("  rounds passed: %lu of 200\n", ok);
    b = stats("after the rounds");
    CHECK(ok == 200 && b.storms == 0 && b.dropped == 0, "rounds");

    printf("3: port not connected, FIFOs on, 4000 bytes\n");
    loop = 0;
    rc = ctl(F_OPEN, &loop, 1, NULL, 0);
    CHECK(rc == 0, "open without loopback rc=%lu", rc);
    a = stats("before");
    {
        static unsigned char out[4000];
        ULONG queued = 0, t;
        memset(out, 'x', sizeof out);
        rc = ctl(F_SEND, out, sizeof out, &queued, sizeof queued);
        CHECK(rc == 0 && queued == sizeof out, "send rc=%lu queued=%lu", rc, queued);
        for (t = 0; t < 300; t++) {
            struct serstats s;
            memset(&s, 0, sizeof s);
            ctl(F_STATS, NULL, 0, &s, sizeof s);
            if (!s.txQueued) break;
            DosSleep(10);
        }
    }
    b = stats("after");
    CHECK(b.txQueued == 0 && b.txBytes - a.txBytes == 4000, "all bytes left the transmitter");
    CHECK(b.txIrqs - a.txIrqs >= 4000 / 16, "one transmit interrupt per FIFO");
    CHECK(b.storms == 0, "no storm");

    printf("4: closed\n");
    rc = ctl(F_CLOSE, NULL, 0, NULL, 0);
    CHECK(rc == 0, "close rc=%lu", rc);
    a = stats("closed");
    DosSleep(1000);
    b = stats("1 s later");
    CHECK(a.armed == 0 && a.irqRc == 0 && b.handlerCalls == a.handlerCalls, "no interrupts after close");

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
