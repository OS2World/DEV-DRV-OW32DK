/* pcitest.c - the PCI scan and the register reads of OW32PDD.SYS (all read only), done by the 32-bit core.
   usage: pcitest [vbox]    with "vbox" it also checks for the devices of the VirtualBox test machine (PIIX3 chipset,
                            VirtualBox graphics and guest device, Intel 82540EM network card, AHCI, xHCI) */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT         0xA6
#define F_GETINFO   0x01
#define F_PCISCAN   0x07
#define F_MMIO_A    0x08
#define F_MMIO_X    0x09
#define PCI_MAX     32

struct pcidev { ULONG bus, dev, fn, id, classRev, bar[6], irq; };
struct pciinfo { ULONG count; struct pcidev d[PCI_MAX]; };
struct mmioinfo { ULONG found, bus, dev, fn, phys, mapRc, reg[4]; };

static HFILE h;
static int bad = 0;
static struct pciinfo pci;

#define CHECK(c, text) do { if (!(c)) { printf("  <<< BAD: %s\n", text); bad++; } } while (0)

static ULONG get(ULONG fn, void *data, ULONG len)
{
    ULONG pl = 0, dl = len;
    memset(data, 0, len);
    return DosDevIOCtl(h, CAT, fn, NULL, 0, &pl, data, len, &dl);
}

static int has(ULONG id)
{
    ULONG i;
    for (i = 0; i < pci.count; i++)
        if (pci.d[i].id == id) return 1;
    return 0;
}

static int hasClass(ULONG cls)
{
    ULONG i;
    for (i = 0; i < pci.count; i++)
        if ((pci.d[i].classRev >> 8) == cls) return 1;
    return 0;
}

int main(int argc, char **argv)
{
    ULONG rc, act = 0, i, round;
    int vbox = argc > 1 && !stricmp(argv[1], "vbox");
    static char info[256];
    struct mmioinfo a, x;

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32DK$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32DK$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }
    get(F_GETINFO, info, sizeof info);          /* the first request sets up the core's locks */

    printf("PCI scan\n");
    rc = get(F_PCISCAN, &pci, sizeof pci);
    printf("  rc=%lu devices=%lu\n", rc, pci.count);
    CHECK(rc == 0 && pci.count > 0 && pci.count <= PCI_MAX, "scan");
    for (i = 0; i < pci.count; i++) {
        struct pcidev *p = &pci.d[i];
        printf("  %02lX:%02lX.%lu  %04lX:%04lX  class %06lX rev %02lX  bar0=%08lX bar5=%08lX irq %lu pin %lu\n",
               p->bus, p->dev, p->fn, p->id & 0xFFFF, p->id >> 16, p->classRev >> 8, p->classRev & 0xFF,
               p->bar[0], p->bar[5], p->irq & 0xFF, p->irq >> 8);
    }
    CHECK(hasClass(0x060000), "a host bridge");
    if (vbox) {
        CHECK(has(0x12378086UL), "VirtualBox PIIX3 host bridge 8086:1237");
        CHECK(has(0xBEEF80EEUL), "VirtualBox graphics 80EE:BEEF");
        CHECK(has(0xCAFE80EEUL), "VirtualBox guest device 80EE:CAFE");
        CHECK(has(0x100E8086UL), "Intel 82540EM network card 8086:100E");
        CHECK(hasClass(0x010601), "an AHCI controller");
        CHECK(hasClass(0x0C0330), "an xHCI controller");
    }

    printf("device registers (mapped, read only)\n");
    rc = get(F_MMIO_A, &a, sizeof a);
    printf("  AHCI: rc=%lu found=%lu at %02lX:%02lX.%lu phys=%08lX map rc=%lu CAP=%08lX GHC=%08lX PI=%08lX VS=%08lX\n",
           rc, a.found, a.bus, a.dev, a.fn, a.phys, a.mapRc, a.reg[0], a.reg[1], a.reg[2], a.reg[3]);
    if (vbox || a.found) {
        CHECK(rc == 0 && a.found && a.mapRc == 0, "AHCI mapped");
        CHECK(a.reg[0] != 0 && a.reg[0] != 0xFFFFFFFFUL, "AHCI capabilities");
        CHECK(a.reg[2] != 0 && a.reg[2] != 0xFFFFFFFFUL, "AHCI ports implemented");
        CHECK((a.reg[3] >> 16) == 1, "AHCI version 1.x");
    }
    rc = get(F_MMIO_X, &x, sizeof x);
    printf("  xHCI: rc=%lu found=%lu at %02lX:%02lX.%lu phys=%08lX map rc=%lu CAPLENGTH=%02lX HCIVERSION=%04lX HCSPARAMS1=%08lX\n",
           rc, x.found, x.bus, x.dev, x.fn, x.phys, x.mapRc, x.reg[0] & 0xFF, x.reg[0] >> 16, x.reg[1]);
    if (vbox || x.found) {
        ULONG ver = x.reg[0] >> 16;
        CHECK(rc == 0 && x.found && x.mapRc == 0, "xHCI mapped");
        CHECK((x.reg[0] & 0xFF) >= 0x20, "xHCI capability length");
        CHECK(ver == 0x0096 || ver == 0x0100 || ver == 0x0110 || ver == 0x0120, "xHCI version");
    }

    /* map, read and unmap many times: the same values every time */
    for (round = 0; round < 300; round++) {
        struct mmioinfo b;
        if (get(F_MMIO_A, &b, sizeof b) || b.mapRc || (a.found && (b.reg[0] != a.reg[0] || b.reg[3] != a.reg[3]))) {
            printf("  round %lu  <<< BAD\n", round);
            bad++;
            break;
        }
    }
    printf("  300 rounds of scan, map, read, unmap: %s\n", round == 300 ? "done" : "stopped");

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
