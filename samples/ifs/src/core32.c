/*
 * 32-bit core of the sample IFS.  Copyright (c) 2026 OS2World.  BSD 3-clause license.
 * Compiled with the 32-bit compiler (wcc386), flat model, cdecl; no run-time library.
 *
 * The kernel calls the FS32_* entry points of this file directly (it does so once the module exports
 * FS32_ATTRIBUTE): flat pointers, 64-bit file offsets.  The 16-bit FS_* entry points are in sample.c.
 *
 * The sample serves one fabricated file, BIG.BIN, 6000 MB long.  The byte at offset o is byte (o & 7) of the 64-bit
 * number (o & ~7), so a reader can check that the full 64-bit offset arrived.
 */

#include "ifs32.h"

#define ERROR_INVALID_FUNCTION   1
#define ERROR_NOT_SUPPORTED      50
#define ERROR_NEGATIVE_SEEK      131
#define ERROR_INVALID_ADDRESS    487

#pragma pack(1)
struct sffsi_flat {                 /* kernel part of an open file; same layout the 16-bit side uses */
    unsigned long  sfi_mode;        /*  0 */
    unsigned short sfi_hVPB;        /*  4 */
    unsigned short sfi_ctime, sfi_cdate, sfi_atime, sfi_adate, sfi_mtime, sfi_mdate;   /* 6..17 */
    unsigned long  sfi_size;        /* 18: 32-bit size, clamped to 4 GB - 1 */
    unsigned long  sfi_position;    /* 22: 32-bit position, clamped */
    unsigned short sfi_UID, sfi_PID, sfi_PDB, sfi_selfsfn;   /* 26..33 */
    unsigned char  sfi_tstamp;      /* 34 */
    unsigned short sfi_type;        /* 35 */
    unsigned long  sfi_pPVDBFil;    /* 37 */
    unsigned char  sfi_DOSattr;     /* 41 */
    unsigned long  sfi_sizel_lo;    /* 42: 64-bit size */
    unsigned long  sfi_sizel_hi;    /* 46 */
    unsigned long  sfi_posl_lo;     /* 50: 64-bit position */
    unsigned long  sfi_posl_hi;     /* 54 */
};
#pragma pack()

#define ERROR_FILE_NOT_FOUND     2
#define ERROR_PATH_NOT_FOUND     3
#define ERROR_BUFFER_OVERFLOW    111
#define ERROR_INVALID_LEVEL      124

#define FILE_SIZE_LO  0x77000000UL  /* BIG.BIN: 6000 MB = 0x1_7700_0000 bytes */
#define FILE_SIZE_HI  0x00000001UL
#define SAMPLE_DATE   0x5D79        /* 2026-11-25 */

/* Proves that this code runs as 32-bit code: bits 8..15 hold the size of a pointer (4). */
unsigned long core_init(void)
{
    return ((unsigned long)sizeof(void *) << 8) | 0xDEUL;
}

static void SetPos(struct sffsi_flat *p, unsigned long lo, unsigned long hi)
{
    p->sfi_posl_lo = lo;
    p->sfi_posl_hi = hi;
    p->sfi_position = hi ? 0xFFFFFFFFUL : lo;       /* the 32-bit copy is clamped, not wrapped */
}

static void SetSize(struct sffsi_flat *p, unsigned long lo, unsigned long hi)
{
    p->sfi_sizel_lo = lo;
    p->sfi_sizel_hi = hi;
    p->sfi_size = hi ? 0xFFFFFFFFUL : lo;
}

/* DosSetFilePtrL */
unsigned long FS32_CHGFILEPTRL(struct sffsi_flat *psffsi, void *psffsd,
                               unsigned long offlo, unsigned long offhi,
                               unsigned long method, unsigned long ioflag)
{
    unsigned long lo = offlo, hi = offhi, base;

    if (method == 1) {              /* from the current position */
        base = psffsi->sfi_posl_lo;
        lo += base;
        hi += psffsi->sfi_posl_hi + (lo < base);
    } else if (method == 2) {       /* from the end */
        base = psffsi->sfi_sizel_lo;
        lo += base;
        hi += psffsi->sfi_sizel_hi + (lo < base);
    } else if (method != 0) {
        return ERROR_INVALID_FUNCTION;
    }
    if (hi & 0x80000000UL)
        return ERROR_NEGATIVE_SEEK;
    SetPos(psffsi, lo, hi);
    return 0;
}

/* The pattern byte of file offset (hi:lo). */
static unsigned char PatternByte(unsigned long lo, unsigned long hi)
{
    unsigned long idx = lo & 7UL;

    if (idx < 4)
        return (unsigned char)((lo & ~7UL) >> (8 * idx));
    return (unsigned char)(hi >> (8 * (idx - 4)));
}

/* DosRead */
unsigned long FS32_READ(struct sffsi_flat *psffsi, void *psffsd, void *pvData,
                        unsigned long *pcb, unsigned long ioflag)
{
    unsigned char buf[256];
    unsigned long want = *pcb, done = 0, lo, hi, n, i, rc;
    unsigned long left_lo, left_hi, o_lo, o_hi;

    lo = psffsi->sfi_posl_lo;
    hi = psffsi->sfi_posl_hi;
    while (done < want) {
        /* bytes left in the file */
        if (hi > psffsi->sfi_sizel_hi || (hi == psffsi->sfi_sizel_hi && lo >= psffsi->sfi_sizel_lo))
            break;
        left_lo = psffsi->sfi_sizel_lo - lo;
        left_hi = psffsi->sfi_sizel_hi - hi - (psffsi->sfi_sizel_lo < lo);
        n = want - done;
        if (n > sizeof buf) n = sizeof buf;
        if (left_hi == 0 && left_lo < n) n = left_lo;
        for (i = 0; i < n; i++) {
            o_lo = lo + i;
            o_hi = hi + (o_lo < lo);
            buf[i] = PatternByte(o_lo, o_hi);
        }
        rc = KernCopyOut((unsigned char *)pvData + done, buf, n);
        if (rc) return ERROR_INVALID_ADDRESS;
        done += n;
        lo += n;
        if (lo < n) hi++;
    }
    SetPos(psffsi, lo, hi);
    *pcb = done;
    return 0;
}

/* DosWrite: the data is discarded, the position and the size follow it */
unsigned long FS32_WRITE(struct sffsi_flat *psffsi, void *psffsd, void *pvData,
                         unsigned long *pcb, unsigned long ioflag)
{
    unsigned long n = *pcb, lo = psffsi->sfi_posl_lo, hi = psffsi->sfi_posl_hi;

    lo += n;
    if (lo < n) hi++;
    SetPos(psffsi, lo, hi);
    if (hi > psffsi->sfi_sizel_hi || (hi == psffsi->sfi_sizel_hi && lo > psffsi->sfi_sizel_lo))
        SetSize(psffsi, lo, hi);
    return 0;
}

/* The kernel's file cache entry points: not supported, the kernel falls back to FS32_READ / FS32_WRITE. */
unsigned long FS32_READFILEATCACHE(void *psffsi, void *psffsd, unsigned long ioflag,
                                   unsigned long offlo, unsigned long offhi,
                                   unsigned long cb, void *ppCacheList)
{
    return ERROR_NOT_SUPPORTED;
}

unsigned long FS32_RETURNFILECACHE(void *pCacheList)
{
    return ERROR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Information calls                                                    */
/* ------------------------------------------------------------------ */

#pragma pack(1)
struct std1 {                       /* FILESTATUS3 (level 1) */
    unsigned short fdateCreation, ftimeCreation, fdateLastAccess, ftimeLastAccess, fdateLastWrite, ftimeLastWrite;
    unsigned long  cbFile, cbFileAlloc;
    unsigned short attrFile;
};
struct std11 {                      /* FILESTATUS3L (level 11) */
    unsigned short fdateCreation, ftimeCreation, fdateLastAccess, ftimeLastAccess, fdateLastWrite, ftimeLastWrite;
    unsigned long  cbFile_lo, cbFile_hi, cbFileAlloc_lo, cbFileAlloc_hi;
    unsigned long  attrFile;
};
struct fsalloc {                    /* FSALLOCATE (level 1 of DosQueryFSInfo) */
    unsigned long  idFileSystem, cSectorUnit, cUnit, cUnitAvail;
    unsigned short cbSector;
};
struct volser {                     /* FSINFO (level 2): creation date and time, volume label */
    unsigned short fdateCreation, ftimeCreation;
    unsigned char  cch;
    char           szVolLabel[12];
};
#pragma pack()

/* One directory entry for FS_FINDFIRST: the same record formats the 16-bit file systems return (no
   oNextEntryOffset; the kernel adds that for the caller).  Levels 1, 2 (with an EA size), 11 and 12. */
#pragma pack(1)
struct find1  { unsigned short d[6]; unsigned long cb, alloc; unsigned short attr; unsigned char cch; char name[8]; };
struct find2  { unsigned short d[6]; unsigned long cb, alloc; unsigned short attr; unsigned long cbList; unsigned char cch; char name[8]; };
struct find11 { unsigned short d[6]; unsigned long cb_lo, cb_hi, alloc_lo, alloc_hi; unsigned long attr; unsigned char cch; char name[8]; };
struct find12 { unsigned short d[6]; unsigned long cb_lo, cb_hi, alloc_lo, alloc_hi; unsigned long attr; unsigned long cbList; unsigned char cch; char name[8]; };
#pragma pack()

static void CopyName(char *dst, unsigned char *pcch)
{
    static const char n[] = "BIG.BIN";
    unsigned long i;
    for (i = 0; i < sizeof n; i++) dst[i] = n[i];
    *pcch = 7;
}

static unsigned long DoFind(struct ow32_call *c)         /* level, pData, cbData, flags */
{
    unsigned long level = c->a[0], cbData = c->a[2], flags = c->a[3], i, size, off;
    unsigned short d = SAMPLE_DATE;
    unsigned char raw[4 + sizeof(struct find12)];
    unsigned long *ppos = (unsigned long *)raw;

    /* With FIND_POSITION the kernel asks for a 4-byte file position in front of every record. */
    off = (flags & 1) ? 4 : 0;
    *ppos = 1;                                      /* position of the (only) entry */

    if (level == 1) {
        struct find1 *f = (struct find1 *)(raw + off);
        for (i = 0; i < 6; i++) f->d[i] = (i & 1) ? 0 : d;
        f->cb = f->alloc = 0xFFFFFFFFUL;            /* 6000 MB does not fit: clamped */
        f->attr = 0;
        CopyName(f->name, &f->cch);
        size = off + sizeof *f;
    } else if (level == 2) {
        struct find2 *f = (struct find2 *)(raw + off);
        for (i = 0; i < 6; i++) f->d[i] = (i & 1) ? 0 : d;
        f->cb = f->alloc = 0xFFFFFFFFUL;
        f->attr = 0;
        f->cbList = 0;
        CopyName(f->name, &f->cch);
        size = off + sizeof *f;
    } else if (level == 11) {
        struct find11 *f = (struct find11 *)(raw + off);
        for (i = 0; i < 6; i++) f->d[i] = (i & 1) ? 0 : d;
        f->cb_lo = f->alloc_lo = FILE_SIZE_LO;
        f->cb_hi = f->alloc_hi = FILE_SIZE_HI;
        f->attr = 0;
        CopyName(f->name, &f->cch);
        size = off + sizeof *f;
    } else if (level == 12) {
        struct find12 *f = (struct find12 *)(raw + off);
        for (i = 0; i < 6; i++) f->d[i] = (i & 1) ? 0 : d;
        f->cb_lo = f->alloc_lo = FILE_SIZE_LO;
        f->cb_hi = f->alloc_hi = FILE_SIZE_HI;
        f->attr = 0;
        f->cbList = 0;
        CopyName(f->name, &f->cch);
        size = off + sizeof *f;
    } else {
        return ERROR_INVALID_LEVEL;
    }
    if (cbData < size) return ERROR_BUFFER_OVERFLOW;
    return KernCopyOut(OW32_FLAT(c->a[1]), raw, size) ? ERROR_INVALID_ADDRESS : 0;
}

/* Standard file information (levels 1 and 11) for FS_FILEINFO and FS_PATHINFO. */
static unsigned long FillStd(unsigned long level, unsigned long pData16, unsigned long cbData,
                             unsigned long lo, unsigned long hi, unsigned long attr)
{
    if (level == 1) {
        struct std1 s;
        if (cbData < sizeof s) return ERROR_BUFFER_OVERFLOW;
        s.fdateCreation = s.fdateLastAccess = s.fdateLastWrite = SAMPLE_DATE;
        s.ftimeCreation = s.ftimeLastAccess = s.ftimeLastWrite = 0;
        s.cbFile = s.cbFileAlloc = hi ? 0xFFFFFFFFUL : lo;
        s.attrFile = (unsigned short)attr;
        return KernCopyOut(OW32_FLAT(pData16), &s, sizeof s) ? ERROR_INVALID_ADDRESS : 0;
    }
    if (level == 11) {
        struct std11 s;
        if (cbData < sizeof s) return ERROR_BUFFER_OVERFLOW;
        s.fdateCreation = s.fdateLastAccess = s.fdateLastWrite = SAMPLE_DATE;
        s.ftimeCreation = s.ftimeLastAccess = s.ftimeLastWrite = 0;
        s.cbFile_lo = s.cbFileAlloc_lo = lo;
        s.cbFile_hi = s.cbFileAlloc_hi = hi;
        s.attrFile = attr;
        return KernCopyOut(OW32_FLAT(pData16), &s, sizeof s) ? ERROR_INVALID_ADDRESS : 0;
    }
    return ERROR_INVALID_LEVEL;
}

/* FS_FILEINFO(flag, psffsi, psffsd, level, pData, cbData, IOflag) */
static unsigned long DoFileInfo(struct ow32_call *c)
{
    struct sffsi_flat *p;

    if (c->a[0] != 0) return ERROR_NOT_SUPPORTED;       /* retrieve only */
    p = (struct sffsi_flat *)OW32_FLAT(c->a[1]);
    return FillStd(c->a[3], c->a[4], c->a[5], p->sfi_sizel_lo, p->sfi_sizel_hi, 0);
}

/* FS_PATHINFO(flag, kind, level, pData, cbData): kind 1 = the file, 2 = the root directory */
static unsigned long DoPathInfo(struct ow32_call *c)
{
    if (c->a[0] != 0) return ERROR_NOT_SUPPORTED;
    if (c->a[1] == 1)
        return FillStd(c->a[2], c->a[3], c->a[4], FILE_SIZE_LO, FILE_SIZE_HI, 0);
    return FillStd(c->a[2], c->a[3], c->a[4], 0, 0, 0x10);      /* directory */
}

/* FS_FSINFO(flag, hVPB, pData, cbData, level) */
static unsigned long DoFsInfo(struct ow32_call *c)
{
    unsigned long level = c->a[4];

    if (c->a[0] != 0) return ERROR_NOT_SUPPORTED;
    if (level == 1) {
        struct fsalloc f;
        if (c->a[3] < sizeof f) return ERROR_BUFFER_OVERFLOW;
        f.idFileSystem = 0;
        f.cSectorUnit = 8;
        f.cUnit = 2000000UL;                            /* 4 KB units: about 7.6 GB */
        f.cUnitAvail = 1000000UL;
        f.cbSector = 512;
        return KernCopyOut(OW32_FLAT(c->a[2]), &f, sizeof f) ? ERROR_INVALID_ADDRESS : 0;
    }
    if (level == 2) {
        struct volser v;
        static const char label[] = "SAMPLE32";
        unsigned long i;
        if (c->a[3] < sizeof v) return ERROR_BUFFER_OVERFLOW;
        v.fdateCreation = SAMPLE_DATE;
        v.ftimeCreation = 0;
        v.cch = 8;
        for (i = 0; i < sizeof label; i++) v.szVolLabel[i] = label[i];
        return KernCopyOut(OW32_FLAT(c->a[2]), &v, sizeof v) ? ERROR_INVALID_ADDRESS : 0;
    }
    return ERROR_INVALID_LEVEL;
}

/* Entry from the 16-bit side (thunk.asm): op selects the call, pcall is the argument record. */
unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    switch (op) {
    case OP_TEST:     return core_init();
    case OP_FILEINFO: return DoFileInfo(pcall);
    case OP_FSINFO:   return DoFsInfo(pcall);
    case OP_PATHINFO: return DoPathInfo(pcall);
    case OP_FIND:     return DoFind(pcall);
    }
    return ERROR_NOT_SUPPORTED;
}
