/* usbtest.c - the USB client sample OW32USB.SYS (device OW32USB$).
   usage: usbtest            report, then (if the device is there) read its device descriptor 200 times
          usbtest report     report only
   1: the driver found the USB system and registered;
   2: devices offered: only the wanted one was accepted;
   3: the device information, decoded by the 32-bit core;
   4: GET_DESCRIPTOR(device) from the device itself equals the descriptor the USB system reported. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT          0xA9
#define F_REGISTER   0x01
#define F_REPORT     0x02
#define F_GETDESC    0x03
#define WANT_VID     0x2357
#define WANT_PID     0x011E
#define SEEN_MAX     8
#define DEVINFO_COPY 238

#pragma pack(1)
struct usb16 {
    USHORT attachRc, registerStatus, registered;
    USHORT offers, rejected, accepted, detaches, others;
    USHORT present;
    UCHAR  ctrlID, devAddr;
    ULONG  seen[SEEN_MAX];
    USHORT copied;
    UCHAR  info[DEVINFO_COPY];
    USHORT submitStatus, completions, xferStatus, len1, len2;
    UCHAR  data[18];
};
struct report {
    struct usb16 s;
    ULONG vid, pid, bcdUSB, devClass, maxPacket0, configs;
    ULONG interfaces, ifClass, endpoints;
    ULONG ep[8];
    ULONG foundAt, transferMatches;
};
#pragma pack()

static HFILE h;
static int bad = 0;
static struct report r;

#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static ULONG ctl(ULONG fn)
{
    ULONG pl = 0, dl = 0;

    if (fn == F_REPORT) {
        dl = sizeof r;
        memset(&r, 0xCC, sizeof r);
        return DosDevIOCtl(h, CAT, fn, NULL, 0, &pl, &r, sizeof r, &dl);
    }
    return DosDevIOCtl(h, CAT, fn, NULL, 0, &pl, NULL, 0, &dl);
}

static void dump(const UCHAR *p, int n)
{
    int i;
    for (i = 0; i < n; i++) printf("%s%02X", i % 16 ? " " : "\n    ", p[i]);
    printf("\n");
}

int main(int argc, char **argv)
{
    ULONG rc, act = 0, i, t, good = 0;
    int reportOnly = argc > 1 && !strcmp(argv[1], "report");

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32USB$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32USB$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: 1 BAD\n"); return 1; }

    rc = ctl(F_REPORT);
    CHECK(rc == 0, "report rc=%lu", rc);
    if (rc) { printf("RESULT: %d BAD\n", bad); return 1; }

    printf("1: registration\n");
    if (!r.s.registered) {
        rc = ctl(F_REGISTER);
        printf("  not registered during startup; registering now: rc=%lu\n", rc);
        ctl(F_REPORT);
    }
    printf("  AttachDD(USBD$)=%u register status=%04X registered=%u\n", r.s.attachRc, r.s.registerStatus, r.s.registered);
    CHECK(r.s.attachRc == 0 && r.s.registered == 1, "not registered");

    printf("2: devices offered\n");
    printf("  offers=%u rejected=%u accepted=%u detaches=%u other calls=%u present=%u\n",
           r.s.offers, r.s.rejected, r.s.accepted, r.s.detaches, r.s.others, r.s.present);
    for (i = 0; i < r.s.offers && i < SEEN_MAX; i++)
        printf("  offered: %04lX:%04lX\n", r.s.seen[i] & 0xFFFF, r.s.seen[i] >> 16);
    CHECK(r.s.offers == r.s.rejected + r.s.accepted, "offer counts do not add up");

    if (!r.s.present && r.s.copied && !r.s.accepted) {
        printf("  the wanted device was offered but not accepted; its information:");
        dump(r.s.info, r.s.copied);
        CHECK(0, "not accepted");
    }
    if (!r.s.present) {
        printf("  the wanted device %04X:%04X is not attached\n", WANT_VID, WANT_PID);
        rc = ctl(F_GETDESC);
        printf("  a transfer without the device: rc=%lu\n", rc);
        CHECK(rc != 0, "a transfer was accepted without the device");
        printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
        return bad ? 1 : 0;
    }

    printf("3: the device (controller %u, address %u), %u bytes of device information:", r.s.ctrlID, r.s.devAddr,
           r.s.copied);
    dump(r.s.info, r.s.copied);
    printf("  %04lX:%04lX USB %lX.%02lX class %06lX ep0 %lu bytes, %lu configuration(s)\n", r.vid, r.pid,
           r.bcdUSB >> 8, r.bcdUSB & 0xFF, r.devClass, r.maxPacket0, r.configs);
    printf("  interfaces=%lu first interface class %06lX, endpoints=%lu (ids at offset %ld)\n", r.interfaces,
           r.ifClass, r.endpoints, (long) r.foundAt);
    for (i = 0; i < r.endpoints && i < 8; i++)
        printf("  endpoint %02lX %s attributes %02lX max packet %lu\n", r.ep[i] & 0xFF,
               (r.ep[i] & 0x80) ? "in " : "out", (r.ep[i] >> 8) & 0xFF, r.ep[i] >> 16);
    CHECK(r.vid == WANT_VID && r.pid == WANT_PID, "vendor and product do not decode");
    CHECK(r.foundAt == 28, "ids expected at offset 28 (structure packing)");
    CHECK(r.s.info[20] == 18 && r.s.info[21] == 1, "device descriptor expected at offset 20");
    CHECK(r.s.info[38] == 9 && r.s.info[39] == 2, "configuration descriptor expected at offset 38");
    CHECK(r.interfaces >= 1 && r.endpoints >= 1, "no interface or endpoint");

    if (!reportOnly) {
        ULONG before = r.s.completions;

        printf("4: GET_DESCRIPTOR(device) from the device, 200 times\n");
        for (i = 0; i < 200; i++) {
            ULONG want = before + i + 1;

            rc = ctl(F_GETDESC);
            if (rc) { ctl(F_REPORT); CHECK(0, "request %lu refused, rc=%lu submit status=%04X", i, rc, r.s.submitStatus); break; }
            for (t = 0; t < 100; t++) {
                if (ctl(F_REPORT)) break;
                if (r.s.completions >= want) break;
                DosSleep(10);
            }
            if (r.s.completions != want || r.s.xferStatus != 0 || r.transferMatches != 1) {
                CHECK(0, "transfer %lu: completions=%u status=%02X match=%lu", i, r.s.completions, r.s.xferStatus,
                      r.transferMatches);
                break;
            }
            good++;
        }
        printf("  good transfers: %lu of 200 (submit status %04X, lengths %u/%u)\n", good, r.s.submitStatus, r.s.len1,
               r.s.len2);
        printf("  bytes from the device:");
        dump(r.s.data, 18);
    }

    DosClose(h);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
