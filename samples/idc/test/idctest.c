/* idctest.c - driver-to-driver calls (IDC): the client OW32CLI$ calls the provider OW32IDC$.
   1: AttachDD of a driver that does not exist fails;
   2: the client's 16-bit code calls the provider (the provider works in its own 32-bit core);
   3: the client's 32-bit core goes down to 16-bit code and calls the provider: two 32-bit transitions, nested;
   4: 3000 rounds of both, mixed. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT              0xA8
#define F_DIRECT         0x01
#define F_NESTED         0x02
#define F_ATTACH_BAD     0x03
#define MAX_BYTES        1024

struct cli_in  { ULONG arg; unsigned char bytes[MAX_BYTES]; };
struct cli_out { ULONG attachRc, callRc, ping, sum, providerCalls; };

static HFILE h;
static int bad = 0;

#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

/* returns 1 if everything in the answer is right */
static int ask(ULONG fn, ULONG arg, ULONG len, struct cli_out *o, int show)
{
    static struct cli_in in;
    ULONG pl = 4 + len, dl = sizeof *o, rc, i, want = 0;

    in.arg = arg;
    for (i = 0; i < len; i++) { in.bytes[i] = (unsigned char) (arg + i * 11); want += in.bytes[i]; }
    memset(o, 0xCC, sizeof *o);
    rc = DosDevIOCtl(h, CAT, fn, &in, 4 + len, &pl, o, sizeof *o, &dl);
    if (show)
        printf("  rc=%lu attach=%lu calls ok=%lu ping(%lu)=%lu sum of %lu bytes=%lu (expect %lu) provider calls=%lu\n",
               rc, o->attachRc, (ULONG) (o->callRc == 0), arg, o->ping, len, o->sum, want, o->providerCalls);
    return rc == 0 && o->attachRc == 0 && o->callRc == 0 && o->ping == arg + 1 && o->sum == want;
}

int main(void)
{
    ULONG rc, act = 0, i, pl = 0, dl, v = 0, lastCalls;
    struct cli_out o;

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32CLI$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32CLI$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    printf("1: AttachDD of a driver that does not exist\n");
    dl = sizeof v;
    rc = DosDevIOCtl(h, CAT, F_ATTACH_BAD, NULL, 0, &pl, &v, sizeof v, &dl);
    printf("  rc=%lu AttachDD result=%lu (1 = refused)\n", rc, v);
    CHECK(rc == 0 && v == 1, "AttachDD of a missing driver");

    printf("2: 16-bit client code calls the provider\n");
    CHECK(ask(F_DIRECT, 41, 1000, &o, 1), "direct call");
    lastCalls = o.providerCalls;
    CHECK(ask(F_DIRECT, 7, 1, &o, 1) && o.providerCalls == lastCalls + 3, "provider counter after 3 more calls");
    lastCalls = o.providerCalls;

    printf("3: the client's 32-bit core calls the provider through 16-bit code (nested)\n");
    CHECK(ask(F_NESTED, 41, 1000, &o, 1) && o.providerCalls == lastCalls + 3, "nested call");
    lastCalls = o.providerCalls;
    CHECK(ask(F_NESTED, 100000, 0, &o, 1) && o.providerCalls == lastCalls + 3, "nested call, no bytes");
    lastCalls = o.providerCalls;

    printf("4: 3000 rounds, direct and nested mixed\n");
    for (i = 0; i < 3000; i++) {
        if (!ask((i & 1) ? F_NESTED : F_DIRECT, i * 7919UL, (i * 131) % (MAX_BYTES + 1), &o, 0)
            || o.providerCalls != lastCalls + 3) {
            ask((i & 1) ? F_NESTED : F_DIRECT, i * 7919UL, (i * 131) % (MAX_BYTES + 1), &o, 1);
            CHECK(0, "round %lu", i);
            break;
        }
        lastCalls = o.providerCalls;
    }
    printf("  rounds passed: %lu of 3000, provider calls %lu\n", i, lastCalls);

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
