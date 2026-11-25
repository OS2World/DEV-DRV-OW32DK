/* bigtest32.c - tests the 32-bit sample IFS (FSD name SAMPLE32): attach a drive, query it, open BIG.BIN (a fabricated
   6000 MB file), seek with 64-bit offsets, read and check the pattern (byte o is byte (o & 7) of the number (o & ~7)),
   write, detach.
   usage: bigtest32 [drive letter]   (default Y, must be a free drive letter) */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSFILEMGR
#define INCL_LONGLONG
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned long long u64;
static HFILE h;
static int bad = 0;

static unsigned char pat(u64 o)
{
    u64 a = o & ~7ULL;
    return (unsigned char) (a >> (8 * (o & 7)));
}

static int seek(LONGLONG off, ULONG method, u64 expect)
{
    LONGLONG got = 0;
    ULONG rc = DosSetFilePtrL(h, off, method, &got);
    if (rc || (u64) got != expect) {
        printf("  seek(%lld, %lu): rc=%lu got %llu expected %llu  <<< BAD\n", (long long) off, method, rc, (u64) got, expect);
        bad++;
        return 1;
    }
    printf("  seek(%lld, %lu) -> %llu ok\n", (long long) off, method, (u64) got);
    return 0;
}

static void readcheck(u64 at, ULONG count, ULONG expect_n)
{
    unsigned char b[64];
    ULONG n = 0, rc, i;
    if (seek((LONGLONG) at, FILE_BEGIN, at)) return;
    memset(b, 0xEE, sizeof b);
    rc = DosRead(h, b, count, &n);
    if (rc || n != expect_n) { printf("  read %lu at %llu: rc=%lu n=%lu expected %lu  <<< BAD\n", count, at, rc, n, expect_n); bad++; return; }
    for (i = 0; i < n; i++)
        if (b[i] != pat(at + i)) { printf("  read at %llu: byte %lu is %02X expected %02X  <<< BAD\n", at, i, b[i], pat(at + i)); bad++; return; }
    seek(0, FILE_CURRENT, at + n);
    printf("  read %lu at %llu -> %lu bytes, pattern ok\n", count, at, n);
}

int main(int argc, char **argv)
{
    char dev[4] = "Y:", path[32], rootp[8];
    ULONG rc, act = 0, n = 0, drive;
    FILESTATUS3L fs, ps;
    FSALLOCATE fa;
    BYTE vb[300];
    static unsigned char blk[4096];
    const u64 GB = 1ULL << 30, SIZE = 0x177000000ULL;

    if (argc > 1) dev[0] = argv[1][0];
    sprintf(path, "%s\\BIG.BIN", dev);
    sprintf(rootp, "%s\\", dev);
    drive = (ULONG) (dev[0] - 'A' + 1);

    rc = DosFSAttach((PCSZ) dev, (PCSZ) "SAMPLE32", NULL, 0, FS_ATTACH);
    printf("DosFSAttach(%s, SAMPLE32): rc=%lu\n", dev, rc);
    if (rc) return 1;

    memset(&fa, 0, sizeof fa);
    rc = DosQueryFSInfo(drive, FSIL_ALLOC, &fa, sizeof fa);
    printf("DosQueryFSInfo(ALLOC): rc=%lu sectors/unit=%lu units=%lu avail=%lu bytes/sector=%u\n",
           rc, fa.cSectorUnit, fa.cUnit, fa.cUnitAvail, fa.cbSector);
    if (rc) bad++;
    memset(vb, 0, sizeof vb);
    rc = DosQueryFSInfo(drive, FSIL_VOLSER, vb, sizeof vb);
    printf("DosQueryFSInfo(VOLSER): rc=%lu label='%s'\n", rc, vb + 5);
    if (rc) bad++;
    rc = DosQueryPathInfo((PCSZ) path, FIL_STANDARDL, &ps, sizeof ps);
    printf("DosQueryPathInfo(%s): rc=%lu size=%llu\n", path, rc, (u64) ps.cbFile);
    if (rc || (u64) ps.cbFile != SIZE) { printf("  <<< BAD\n"); bad++; }
    memset(&ps, 0, sizeof ps);
    rc = DosQueryPathInfo((PCSZ) rootp, FIL_STANDARDL, &ps, sizeof ps);
    printf("DosQueryPathInfo(%s): rc=%lu attr=0x%lx\n", rootp, rc, (unsigned long) ps.attrFile);
    if (rc) bad++;

    {
        static const char *pats[] = { "\\*.*", "\\BIG.*", "\\BIG.BIN", "\\NOPE.*", "\\NOPE.TXT" };
        static const ULONG lv[] = { FIL_STANDARDL, FIL_STANDARD, FIL_QUERYEASIZE, FIL_QUERYEASIZEL };
        int pi, li;
        for (pi = 0; pi < 5; pi++) {
            for (li = 0; li < 4; li++) {
                HDIR hd = HDIR_CREATE;
                ULONG cnt = 1;
                char fp[40];
                union { FILEFINDBUF3 a; FILEFINDBUF3L b; FILEFINDBUF4 c; FILEFINDBUF4L d; char raw[300]; } fb;
                if (pi >= 3 && li > 0) continue;
                sprintf(fp, "%s%s", dev, pats[pi]);
                memset(&fb, 0, sizeof fb);
                rc = DosFindFirst((PCSZ) fp, &hd, FILE_NORMAL | FILE_DIRECTORY, &fb, sizeof fb, &cnt, lv[li]);
                if (pi >= 3) {
                    printf("DosFindFirst(%s): rc=%lu (expect 18 or 2)\n", fp, rc);
                    if (rc != 18 && rc != 2) bad++;
                    if (!rc) DosFindClose(hd);
                    continue;
                }
                if (rc) { printf("DosFindFirst(%s, level %lu): rc=%lu  <<< BAD\n", fp, lv[li], rc); bad++; continue; }
                if (li == 0) printf("DosFindFirst(%s, L): name=%s size=%llu count=%lu\n", fp, fb.b.achName, (u64) fb.b.cbFile, cnt);
                else if (li == 1) printf("DosFindFirst(%s, std): name=%s size=%lu count=%lu\n", fp, fb.a.achName, fb.a.cbFile, cnt);
                else if (li == 2) printf("DosFindFirst(%s, EA): name=%s count=%lu\n", fp, fb.c.achName, cnt);
                else printf("DosFindFirst(%s, EA-L): name=%s size=%llu count=%lu\n", fp, fb.d.achName, (u64) fb.d.cbFile, cnt);
                if (strcmp(li == 0 ? fb.b.achName : li == 1 ? fb.a.achName : li == 2 ? fb.c.achName : fb.d.achName, "BIG.BIN")) { printf("  <<< BAD name\n"); bad++; }
                if (li == 0 && (u64) fb.b.cbFile != SIZE) { printf("  <<< BAD size\n"); bad++; }
                cnt = 1;
                rc = DosFindNext(hd, &fb, sizeof fb, &cnt);
                printf("  DosFindNext: rc=%lu (expect 18)\n", rc);
                if (rc != 18) bad++;
                DosFindClose(hd);
            }
        }
    }

    rc = DosOpenL((PCSZ) path, &h, &act, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                  OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    printf("DosOpenL(%s): rc=%lu action=%lu\n", path, rc, act);
    if (rc) goto detach;

    rc = DosQueryFileInfo(h, FIL_STANDARDL, &fs, sizeof fs);
    printf("DosQueryFileInfo: rc=%lu size=%llu (expected %llu)\n", rc, (u64) fs.cbFile, SIZE);
    if (rc || (u64) fs.cbFile != SIZE) { printf("  <<< BAD\n"); bad++; }

    printf("seeks and reads:\n");
    readcheck(0, 16, 16);
    readcheck(1, 13, 13);
    readcheck(2 * GB - 8, 16, 16);
    readcheck(4 * GB - 8, 16, 16);
    readcheck(4 * GB, 16, 16);
    readcheck(4 * GB + 3, 29, 29);
    readcheck(5 * GB + 12345, 40, 40);
    readcheck(SIZE - 16, 16, 16);
    readcheck(SIZE - 8, 16, 8);           /* only 8 bytes left */
    readcheck(SIZE, 16, 0);               /* at the end */
    seek(-16, FILE_END, SIZE - 16);
    seek(100, FILE_CURRENT, SIZE + 84);
    seek(4 * GB, FILE_BEGIN, 4 * GB);
    seek(-4 * (LONGLONG) GB, FILE_CURRENT, 0);
    {
        LONGLONG g = 0;
        rc = DosSetFilePtrL(h, -1, FILE_BEGIN, &g);
        printf("  negative seek: rc=%lu (expect 131)\n", rc);
        if (rc != 131) bad++;
    }

    printf("write at 5 GB:\n");
    if (!seek((LONGLONG) (5 * GB), FILE_BEGIN, 5 * GB)) {
        rc = DosWrite(h, blk, sizeof blk, &n);
        printf("  DosWrite 4096: rc=%lu n=%lu\n", rc, n);
        seek(0, FILE_CURRENT, 5 * GB + 4096);
    }

    DosClose(h);
detach:
    rc = DosFSAttach((PCSZ) dev, (PCSZ) "SAMPLE32", NULL, 0, FS_DETACH);
    printf("DosFSAttach detach: rc=%lu\n", rc);
    printf(bad ? "RESULT: %d BAD\n" : "RESULT: all good (%d bad)\n", bad);
    return bad ? 1 : 0;
}
