/* svctest.c - the kit services sample OW32SVC.SYS (device OW32SVC$).
   usage: svctest [file]     file = the one named by /F: on the DEVICE= line, to compare what the driver read
   1: the file read at INIT, ow32_snprintf, and the flat to 16:16 conversion.
   2: the kit timer: every tick, every 8 ticks, and stopped. */
#define INCL_DOS
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <string.h>

#define CAT     0xAE
#define F_INFO  1
#define F_START1 2
#define F_START8 3
#define F_STOP  4
#define FILEMAX 1024

struct svc_info {
    ULONG fileRc, fileBytes, fileSum, ticks, check16, to16Inside, to16Outside, to16Past;
    char text[160];
};

static HFILE h;
static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static ULONG ioc(ULONG fn, struct svc_info *info)
{
    ULONG pl = 0, dl = info ? sizeof *info : 0;

    return DosDevIOCtl(h, CAT, fn, NULL, 0, &pl, info, dl, &dl);
}

/* start, wait two seconds, stop; returns the ticks counted, and checks that nothing is counted after the stop */
static ULONG run(ULONG fn)
{
    static struct svc_info a, b, c;

    CHECK(ioc(F_INFO, &a) == 0, "INFO failed");
    CHECK(ioc(fn, NULL) == 0, "start failed");
    DosSleep(2000);
    CHECK(ioc(F_STOP, NULL) == 0, "stop failed");
    ioc(F_INFO, &b);
    DosSleep(500);
    ioc(F_INFO, &c);
    CHECK(b.ticks == c.ticks, "the timer still runs after the stop (%lu, then %lu)", b.ticks, c.ticks);
    return b.ticks - a.ticks;
}

int main(int argc, char **argv)
{
    static struct svc_info i;
    ULONG rc, act = 0, n1, n8;

    setvbuf(stdout, NULL, _IONBF, 0);
    rc = DosOpen((PCSZ) "OW32SVC$", &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpen(OW32SVC$): rc=%lu\n", rc);
    if (rc) { printf("RESULT: the driver is not loaded\n"); return 1; }

    printf("1: file, formatting, addresses\n");
    rc = ioc(F_INFO, &i);
    CHECK(rc == 0, "INFO rc=%lu", rc);
    printf("  %s\n", i.text);
    printf("  16-bit check=%lu  address %08lX, outside %08lX, past the end %08lX\n", i.check16, i.to16Inside,
           i.to16Outside, i.to16Past);
    CHECK(i.check16 == 1, "the 16-bit part did not find the mark through the address");
    CHECK(i.to16Inside != 0, "no address for data in the segment");
    CHECK(i.to16Outside == 0 && i.to16Past == 0, "an address was given for memory outside the segment");
    if (argc > 1) {
        static unsigned char buf[FILEMAX];
        ULONG sum = 0, k, got = 0;
        FILE *f = fopen(argv[1], "rb");

        CHECK(f != NULL, "cannot open %s", argv[1]);
        if (f) { got = fread(buf, 1, sizeof buf, f); fclose(f); }
        for (k = 0; k < got; k++) sum += buf[k];
        printf("  the file itself: %lu bytes (of the first %d), sum %08lX\n", got, FILEMAX, sum);
        CHECK(i.fileRc == 0 && i.fileBytes == got && i.fileSum == sum, "the driver's copy differs");
    } else {
        printf("  (no file given: the INIT read is not compared)\n");
    }

    printf("2: timer\n");
    n1 = run(F_START1);
    n8 = run(F_START8);
    printf("  2 s every tick: %lu calls; 2 s every 8 ticks: %lu calls\n", n1, n8);
    CHECK(n1 >= 45 && n1 <= 80, "expected about 64 calls");
    CHECK(n8 >= 5 && n8 <= 11, "expected about 8 calls");

    DosClose(h);
    printf("RESULT: %s (%d bad)\n", bad ? "BAD" : "all good", bad);
    return bad ? 1 : 0;
}
