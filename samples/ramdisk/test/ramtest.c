/* ramtest.c - tests the OW32DK RAM disk (OW32RAM.SYS): finds the drive by its label, checks the file system and the
   device parameters, reads raw sectors, writes files (with transfers larger than one 32 KB window), reads them back,
   deletes them, checks the free space and runs CHKDSK.  Three rounds. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSFILEMGR
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NFILES      24
#define BIG_BYTES   (4UL * 1024 * 1024)
#define CHUNK       (200UL * 1024)          /* bigger than a PhysToVirt window */

#pragma pack(1)
struct devparams {
    USHORT bytesPerSector; UCHAR sectorsPerCluster; USHORT reservedSectors; UCHAR fats; USHORT rootEntries;
    USHORT totalSectors; UCHAR media; USHORT sectorsPerFat, sectorsPerTrack, heads; ULONG hidden, large;
    UCHAR reserved[6]; USHORT cylinders; UCHAR deviceType; USHORT attributes;
};
#pragma pack()

static int bad = 0;

struct ramstats { ULONG readRequests, sectorsRead, writeRequests, sectorsWritten; };

/* the driver's own counters, through a DASD handle of the drive */
static int driverStats(const char *dev, struct ramstats *s)
{
    HFILE d;
    ULONG act, rc, pl = 0, dl = sizeof *s;

    memset(s, 0, sizeof *s);
    rc = DosOpen((PCSZ) dev, &d, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_FLAGS_DASD | OPEN_SHARE_DENYNONE | OPEN_ACCESS_READONLY, NULL);
    if (rc) return rc;
    rc = DosDevIOCtl(d, 0xA6, 0x01, NULL, 0, &pl, s, sizeof *s, &dl);
    DosClose(d);
    return rc;
}
static unsigned char *wbuf, *rbuf;

#define CHECK(c, ...) do { if (!(c)) { printf("  <<< BAD: "); printf(__VA_ARGS__); printf("\n"); bad++; } } while (0)

static ULONG findDrive(void)
{
    ULONG d, rc;
    unsigned char v[64];
    for (d = 3; d <= 26; d++) {
        memset(v, 0, sizeof v);
        rc = DosQueryFSInfo(d, FSIL_VOLSER, v, sizeof v);
        if (!rc && !strncmp((char *) v + 5, "OW32RAM", 7))
            return d;
    }
    return 0;
}

static unsigned char pat(ULONG file, ULONG i)
{
    return (unsigned char) (file * 31 + i * 7 + (i >> 9) + (i >> 17));
}

/* write (or check) one file of len bytes in CHUNK pieces, without the file system cache where possible */
static void doFile(const char *path, ULONG id, ULONG len, int writing)
{
    HFILE h;
    ULONG act, rc, off = 0, n, got, i;

    rc = DosOpen((PCSZ) path, &h, &act, 0, FILE_NORMAL,
                 writing ? (OPEN_ACTION_CREATE_IF_NEW | OPEN_ACTION_REPLACE_IF_EXISTS) : OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYREADWRITE | (writing ? OPEN_ACCESS_READWRITE | OPEN_FLAGS_WRITE_THROUGH
                                                     : OPEN_ACCESS_READONLY) | OPEN_FLAGS_NO_CACHE, NULL);
    CHECK(rc == 0, "open %s rc=%lu", path, rc);
    if (rc) return;
    while (off < len) {
        n = len - off > CHUNK ? CHUNK : len - off;
        if (writing) {
            for (i = 0; i < n; i++) wbuf[i] = pat(id, off + i);
            rc = DosWrite(h, wbuf, n, &got);
        } else {
            memset(rbuf, 0, n);
            rc = DosRead(h, rbuf, n, &got);
        }
        if (rc || got != n) { CHECK(0, "%s %s at %lu rc=%lu got=%lu", writing ? "write" : "read", path, off, rc, got); break; }
        if (!writing)
            for (i = 0; i < n; i++)
                if (rbuf[i] != pat(id, off + i)) { CHECK(0, "%s differs at byte %lu", path, off + i); off = len; break; }
        off += n;
    }
    DosClose(h);
}

/* run "CMD /c <command>" and return its exit code (kLIBC system() would need a Unix shell) */
static ULONG runCmd(const char *command)
{
    static char args[300], fail[260];
    const char *shell = getenv("COMSPEC");
    RESULTCODES res;
    ULONG rc;
    int n;

    if (!shell) shell = "C:\\OS2\\CMD.EXE";
    n = sprintf(args, "%s", shell) + 1;
    n += sprintf(args + n, "/c %s", command) + 1;
    args[n] = 0;
    memset(&res, 0, sizeof res);
    rc = DosExecPgm(fail, sizeof fail, EXEC_SYNC, (PCSZ) args, NULL, &res, (PCSZ) shell);
    return rc ? 1000 + rc : res.codeResult;
}

/* remove what an earlier run left on the disk */
static void cleanup(const char *dev)
{
    char path[64];
    int r, f;

    for (r = 1; r <= 3; r++) {
        for (f = 0; f < NFILES; f++) {
            sprintf(path, "%s\\DIR%d\\F%02d.DAT", dev, r, f);
            DosDelete((PCSZ) path);
        }
        sprintf(path, "%s\\DIR%d", dev, r);
        DosDeleteDir((PCSZ) path);
        sprintf(path, "%s\\BIG%d.BIN", dev, r);
        DosDelete((PCSZ) path);
    }
}

int main(void)
{
    ULONG drive, rc, round, f, act, n, pl, dl, startFree, startStats = 0, dataBytes = 0;
    FSALLOCATE fa;
    char dev[4], path[64], cmd[128];
    HFILE h;
    static unsigned char fsq[512];
    ULONG fsqLen = sizeof fsq;

    setvbuf(stdout, NULL, _IONBF, 0);
    DosError(FERR_DISABLEHARDERR | FERR_DISABLEEXCEPTION);
    wbuf = malloc(CHUNK);
    rbuf = malloc(CHUNK);

    drive = findDrive();
    CHECK(drive != 0, "no drive with the label OW32RAM");
    if (!drive) { printf("RESULT: %d BAD\n", bad); return 1; }
    dev[0] = (char) ('A' + drive - 1); dev[1] = ':'; dev[2] = 0;
    printf("RAM disk found: %s\n", dev);
    cleanup(dev);
    {
        struct ramstats s0;
        ULONG r0 = driverStats(dev, &s0);
        printf("driver counters at start: rc=%lu read %lu sectors, written %lu sectors\n", r0, s0.sectorsRead, s0.sectorsWritten);
        CHECK(r0 == 0, "driver counters");
        startStats = s0.sectorsWritten;
    }

    rc = DosQueryFSAttach((PCSZ) dev, 0, FSAIL_QUERYNAME, (PFSQBUFFER2) fsq, &fsqLen);
    if (!rc) {
        PFSQBUFFER2 q = (PFSQBUFFER2) fsq;
        printf("file system: %s\n", (char *) q->szName + q->cbName + 1);
        CHECK(!strcmp((char *) q->szName + q->cbName + 1, "FAT"), "expected FAT");
    } else CHECK(0, "DosQueryFSAttach rc=%lu", rc);

    rc = DosQueryFSInfo(drive, FSIL_ALLOC, &fa, sizeof fa);
    printf("allocation: rc=%lu sectors/cluster=%lu clusters=%lu free=%lu bytes/sector=%u\n",
           rc, fa.cSectorUnit, fa.cUnit, fa.cUnitAvail, fa.cbSector);
    CHECK(rc == 0 && fa.cSectorUnit == 8 && fa.cbSector == 512 && fa.cUnit >= 2000 && fa.cUnit <= 2050, "geometry");
    startFree = fa.cUnitAvail;

    /* the drive as a raw device: device parameters and the boot sector */
    rc = DosOpen((PCSZ) dev, &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_FLAGS_DASD | OPEN_SHARE_DENYNONE | OPEN_ACCESS_READONLY, NULL);
    CHECK(rc == 0, "open the drive rc=%lu", rc);
    if (!rc) {
        struct devparams p;
        UCHAR parm[2] = { 1, 0 };
        pl = sizeof parm; dl = sizeof p;
        memset(&p, 0, sizeof p);
        rc = DosDevIOCtl(h, IOCTL_DISK, DSK_GETDEVICEPARAMS, parm, sizeof parm, &pl, &p, sizeof p, &dl);
        printf("device parameters: rc=%lu sectors=%u bytes/sector=%u cylinders=%u type=%u\n",
               rc, p.totalSectors, p.bytesPerSector, p.cylinders, p.deviceType);
        CHECK(rc == 0 && p.totalSectors == 16384 && p.bytesPerSector == 512, "device parameters");
        rc = DosRead(h, rbuf, 64 * 1024, &n);
        printf("raw read of 64 KB: rc=%lu n=%lu OEM='%.8s' signature=%02X%02X\n", rc, n, rbuf + 3, rbuf[510], rbuf[511]);
        CHECK(rc == 0 && n == 64 * 1024 && !memcmp(rbuf + 3, "OW32RAM ", 8) && rbuf[510] == 0x55 && rbuf[511] == 0xAA, "boot sector");
        DosClose(h);
    }

    for (round = 1; round <= 3; round++) {
        ULONG total = 0;
        int badBefore = bad;
        sprintf(path, "%s\\BIG%lu.BIN", dev, round);
        doFile(path, 100 + round, BIG_BYTES, 1);
        sprintf(cmd, "%s\\DIR%lu", dev, round);
        rc = DosCreateDir((PCSZ) cmd, NULL);
        CHECK(rc == 0, "mkdir rc=%lu", rc);
        for (f = 0; f < NFILES; f++) {
            ULONG len = 1 + (f * 7919 + round * 104729) % (100 * 1024);
            sprintf(path, "%s\\DIR%lu\\F%02lu.DAT", dev, round, f);
            doFile(path, round * 100 + f, len, 1);
            total += len;
        }
        sprintf(path, "%s\\BIG%lu.BIN", dev, round);
        doFile(path, 100 + round, BIG_BYTES, 0);
        for (f = 0; f < NFILES; f++) {
            ULONG len = 1 + (f * 7919 + round * 104729) % (100 * 1024);
            sprintf(path, "%s\\DIR%lu\\F%02lu.DAT", dev, round, f);
            doFile(path, round * 100 + f, len, 0);
        }
        DosQueryFSInfo(drive, FSIL_ALLOC, &fa, sizeof fa);
        dataBytes += BIG_BYTES + total;
        printf("round %lu: %lu KB in %d files, %s, free clusters %lu\n",
               round, (BIG_BYTES + total) / 1024, NFILES + 1, bad == badBefore ? "written and verified" : "FAILED",
               fa.cUnitAvail);

        if (round < 3) {                    /* leave the last round on the disk for CHKDSK */
            for (f = 0; f < NFILES; f++) {
                sprintf(path, "%s\\DIR%lu\\F%02lu.DAT", dev, round, f);
                rc = DosDelete((PCSZ) path);
                CHECK(rc == 0, "delete %s rc=%lu", path, rc);
            }
            sprintf(path, "%s\\DIR%lu", dev, round);
            rc = DosDeleteDir((PCSZ) path);
            CHECK(rc == 0, "rmdir rc=%lu", rc);
            sprintf(path, "%s\\BIG%lu.BIN", dev, round);
            rc = DosDelete((PCSZ) path);
            CHECK(rc == 0, "delete big rc=%lu", rc);
            DosQueryFSInfo(drive, FSIL_ALLOC, &fa, sizeof fa);
            CHECK(fa.cUnitAvail == startFree, "free space after delete %lu, expected %lu", fa.cUnitAvail, startFree);
        }
    }
    DosResetBuffer((HFILE) -1);
    {
        struct ramstats s1;
        ULONG r1 = driverStats(dev, &s1);
        ULONG wrote = s1.sectorsWritten - startStats;
        printf("driver counters at end: rc=%lu read %lu sectors in %lu requests, written %lu sectors in %lu requests; "
               "file data written %lu sectors\n", r1, s1.sectorsRead, s1.readRequests, s1.sectorsWritten,
               s1.writeRequests, dataBytes / 512);
        CHECK(r1 == 0 && wrote >= dataBytes / 512, "the file data did not all reach the driver");
        CHECK(s1.sectorsRead > 128, "no reads reached the driver");
    }

    printf("CHKDSK %s\n", dev);
    sprintf(cmd, "C:\\OS2\\CHKDSK.COM %s > chkdsk.log 2>&1", dev);
    rc = runCmd(cmd);
    {
        FILE *fp = fopen("chkdsk.log", "r");
        int errors = 0;
        char ln[256];
        if (fp) {
            while (fgets(ln, sizeof ln, fp)) {
                fputs(ln, stdout);
                if (strstr(ln, "lost") || strstr(ln, "cross") || strstr(ln, "Errors") || strstr(ln, "error")) errors++;
            }
            fclose(fp);
        }
        CHECK(fp && rc == 0 && !errors, "CHKDSK rc=%lu", rc);
    }

    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
