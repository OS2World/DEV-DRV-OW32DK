/* dmatest.c - the PCI and DMA sample OW32DMA.SYS (device OW32DMA$).
   usage: dmatest [station address as 12 hexadecimal digits, to compare with the card's]
   1: find the card and identify it (no memory access by the card).
   2: DMA: send frames through the card's internal loopback and check what the card stores back (nothing is sent
      to any network), polling the descriptors.
   3: the same, but waiting for the card's interrupt. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAT       0xAB
#define F_PROBE   0x01
#define F_TEST    0x02
#define F_TESTIRQ 0x03

struct probe {
    ULONG found, bus, dev, fn, classRev, command, ioBase, irqLine, irqPin, ioUsable;
    ULONG aprom[4];
    ULONG csr0, csr88, csr89, partId, version;
};

struct dmatest {
    ULONG frameLen, seed, mode, stage, physBase, csrInit, csrEnd, txStatus, txStatus2, rxStatus, rxCount, diffAt,
          masterWas, polls, csrRun, csr4, csr15, csr58, rdra, crda, crba, rx1Status, rxWord0, rxWord1, pciCmd,
          useIrq, irqLine, irqRc, irqCalls, irqTint, irqRint, irqOther, irqCsr, irqAsked;
};

static const char *stageName[] = { "ok", "no card", "no I/O", "no DMA memory", "init block never read (IDON)",
    "descriptors never handed back", "frame differs", "busy", "bad argument", "no interrupt counted" };

static int bad = 0;
#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

int main(int argc, char **argv)
{
    HFILE h;
    ULONG rc, act = 0, pl, dl, i, sum, round;
    static struct probe p, first;
    const unsigned char *a;
    char mac[13];

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32DMA$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32DMA$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    printf("1: find and identify the card\n");
    pl = 0; dl = sizeof p;
    memset(&p, 0, sizeof p);
    rc = DosDevIOCtl(h, CAT, F_PROBE, NULL, 0, &pl, &p, sizeof p, &dl);
    CHECK(rc == 0, "probe rc=%lu", rc);
    CHECK(p.found == 1, "no PCnet card (1022:2000) found");
    if (rc || !p.found) { printf("RESULT: %d BAD\n", bad); return 1; }
    printf("  at %lu:%lu.%lu  class %06lX revision %02lX  PCI command %04lX (I/O %s, bus master %s)\n", p.bus, p.dev,
           p.fn, p.classRev >> 8, p.classRev & 0xFF, p.command, (p.command & 1) ? "on" : "off",
           (p.command & 4) ? "on" : "off");
    printf("  I/O base %04lX, interrupt line %lu pin %lu\n", p.ioBase, p.irqLine, p.irqPin);
    CHECK((p.classRev >> 8) == 0x020000, "not an Ethernet controller");
    CHECK(p.ioUsable == 1, "I/O registers not usable");
    if (!p.ioUsable) { printf("RESULT: %d BAD\n", bad); return 1; }

    a = (const unsigned char *) p.aprom;
    printf("  address PROM:");
    for (i = 0; i < 16; i++) printf(" %02X", a[i]);
    sprintf(mac, "%02X%02X%02X%02X%02X%02X", a[0], a[1], a[2], a[3], a[4], a[5]);
    printf("\n  station address %s\n", mac);
    if (argc > 1) CHECK(!stricmp(mac, argv[1]), "expected station address %s", argv[1]);
    /* the data sheet's layout for AMD's own driver software: 'W','W' and a checksum at bytes 12 and 13 */
    for (i = 0, sum = 0; i < 16; i++) if (i != 12 && i != 13) sum += a[i];
    printf("  bytes 14 and 15 'WW': %s; checksum bytes 12/13 = %04X, computed %04lX\n",
           a[14] == 'W' && a[15] == 'W' ? "yes" : "no", a[12] | (a[13] << 8), sum & 0xFFFF);
    CHECK(a[14] == 'W' && a[15] == 'W', "no WW signature");

    printf("  after reset: CSR0=%04lX (STOP %s), CSR88=%04lX CSR89=%04lX: part %04lX, version %lX\n", p.csr0,
           (p.csr0 & 4) ? "set" : "NOT set", p.csr88, p.csr89, p.partId, p.version);
    CHECK((p.csr0 & 4) != 0, "the chip is not stopped after the reset");
    CHECK(p.partId == 0x2621, "part number is not that of the data sheet (2621h)");

    first = p;
    for (round = 0; round < 200; round++) {
        pl = 0; dl = sizeof p;
        rc = DosDevIOCtl(h, CAT, F_PROBE, NULL, 0, &pl, &p, sizeof p, &dl);
        if (rc || memcmp(&p, &first, sizeof p)) { CHECK(0, "round %lu differs (rc=%lu)", round, rc); break; }
    }
    printf("  200 more probes with the same answer: %s\n", round == 200 ? "yes" : "no");

    printf("2: DMA loopback\n");
    {
        static const ULONG sizes[] = { 60, 64, 100, 128, 256, 512, 1000, 1500, 1514 };
        static struct dmatest t;
        ULONG k, n, fails = 0, maxPolls = 0;

        for (n = 0; n < 3 * (sizeof sizes / sizeof sizes[0]) + 200; n++) {
            k = n < 3 * (sizeof sizes / sizeof sizes[0]) ? sizes[n % (sizeof sizes / sizeof sizes[0])]
                                                         : 60 + (n * 37) % 1455;
            memset(&t, 0, sizeof t);
            t.frameLen = k;
            t.seed = n * 13 + 1;
            t.mode = argc > 2 ? strtoul(argv[2], NULL, 16) : 0;
            pl = 0; dl = sizeof t;
            rc = DosDevIOCtl(h, CAT, F_TEST, NULL, 0, &pl, &t, sizeof t, &dl);
            if (rc || t.stage != 0) {
                printf("  frame %lu bytes (round %lu): rc=%lu stage %lu (%s)\n", k, n, rc, t.stage,
                       t.stage < 10 ? stageName[t.stage] : "?");
                printf("    CSR0 after init %04lX, at the end %04lX; TMD1 %08lX TMD2 %08lX RMD1 %08lX count %lu, diff at %lu\n",
                       t.csrInit, t.csrEnd, t.txStatus, t.txStatus2, t.rxStatus, t.rxCount, t.diffAt);
                printf("    CSR0 at the end of the wait %04lX, CSR4 %04lX CSR15 %04lX CSR58 %04lX; rx ring %08lX (sent %08lX), "
                       "current rx descriptor %08lX, its buffer %08lX\n", t.csrRun, t.csr4, t.csr15, t.csr58, t.rdra,
                       t.physBase + 0x40, t.crda, t.crba);
                printf("    second rx descriptor %08lX; first dwords of the rx buffers %08lX %08lX; PCI command %04lX, polls %lu\n", t.rx1Status, t.rxWord0, t.rxWord1, t.pciCmd, t.polls);
                if (++fails >= 2) break;
                continue;
            }
            if (t.polls > maxPolls) maxPolls = t.polls;
            if (n == 0) {
                printf("  DMA block at physical %08lX; bus master was %s before\n", t.physBase, t.masterWas ? "on" : "off");
                printf("  first frame: TMD1 %08lX RMD1 %08lX, stored %lu bytes (frame %lu + 4 FCS), polls %lu\n",
                       t.txStatus, t.rxStatus, t.rxCount, k, t.polls);
            }
        }
        printf("  %lu frames through the loopback, %lu failed, at most %lu polls\n", n, fails, maxPolls);
        CHECK(fails == 0, "%lu DMA rounds failed", fails);
        if (fails)
            printf("  (if every frame is lost: VirtualBox drops received frames, even in loopback, when the adapter is\n"
                   "   \"Not attached\"; attach it to an internal network and restart the guest)\n");
    }

    printf("3: the same with the card's interrupt\n");
    {
        static struct dmatest t;
        ULONG n, fails = 0, calls = 0, tint = 0, rint = 0;

        for (n = 0; n < 50; n++) {
            memset(&t, 0, sizeof t);
            t.frameLen = 60 + (n * 29) % 1455;
            t.seed = n * 5 + 3;
            pl = 0; dl = sizeof t;
            rc = DosDevIOCtl(h, CAT, F_TESTIRQ, NULL, 0, &pl, &t, sizeof t, &dl);
            if (n == 0)
                printf("  PCI interrupt line %lu, SetIRQ rc=%lu, %s\n", t.irqLine, t.irqRc,
                       t.useIrq ? "the test waits for the interrupt" : "NO HANDLER: the test only polled");
            if (rc || t.stage != 0 || !t.useIrq) {
                printf("  frame %lu bytes (round %lu): rc=%lu stage %lu (%s), interrupts %lu (TINT %lu RINT %lu other %lu, "
                       "last CSR0 %04lX)\n", t.frameLen, n, rc, t.stage, t.stage < 10 ? stageName[t.stage] : "?",
                       t.irqCalls, t.irqTint, t.irqRint, t.irqOther, t.irqCsr);
                printf("    handler entered %lu times; CSR0 at the end of the wait %04lX (INTR %s)\n", t.irqAsked, t.csrRun,
                       (t.csrRun & 0x80) ? "still pending" : "clear");
                if (++fails >= 3) break;
                continue;
            }
            calls += t.irqCalls; tint += t.irqTint; rint += t.irqRint;
        }
        printf("  %lu frames, %lu failed; interrupts handled: %lu (transmit %lu, receive %lu)\n", n, fails, calls, tint, rint);
        CHECK(fails == 0, "%lu interrupt rounds failed", fails);
    }

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
