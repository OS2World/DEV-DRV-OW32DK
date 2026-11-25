/*
 * 32-bit sample IFS driver (Open Watcom).  Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Clean-room replacement for the former sample.c of this project.  See
 * PROVENANCE.md.
 *
 * A skeleton installable file system: the kernel can load it and call every
 * entry point, and every call is answered with "not supported".  A volume is
 * never accepted, so no drive is ever served by this module.
 *
 * Constraints: 16-bit small model, no C run-time library and no start-up code
 * (so no printf / memset / strlen); all console output lives in bootmsg.c.
 */

#define INCL_DOSERRORS
#include <os2.h>

#include "fsd.h"
#include "version.h"
#include "bootmsg.h"
#include "ifs32.h"

/* Arguments of the stubs are deliberately ignored. */
#pragma off(unreferenced)

/* ------------------------------------------------------------------ */
/* Exported data                                                        */
/* ------------------------------------------------------------------ */

/* Name that the IFS= driver registers under; the kernel reads it from the
   export table. */
char pascal FS_NAME[] = SAMPLE_NAME;

/* No optional capability is claimed (not remote, no UNC, no lock calls, no
   path-info level 7). */
/* A remote-style file system (attached with DosFSAttach, no disk needed) that understands files over 2 GB. */
unsigned long pascal FS_ATTRIBUTE = FSA_REMOTE | FSA_LARGEFILE;

/* ------------------------------------------------------------------ */
/* Private state                                                        */
/* ------------------------------------------------------------------ */

/* Entry address of the kernel's DevHelp router, kept for later use.  The sample
   itself makes no DevHelp call.  Lives in the default data segment, where an
   indirect far call through it would find it. */
unsigned long Device_Help = 0UL;

/* ------------------------------------------------------------------ */
/* Initialisation                                                       */
/* ------------------------------------------------------------------ */

/* Called once by the kernel while it processes the IFS= line.  Returns zero
   when the driver may stay loaded. */
/* The kit's CALL32 (kit\thunk.asm) takes the arguments of an FS_* call packed into one record, converts them in
   the 32-bit core and brings the 32-bit result back in DX:AX.  Ring 0 only: never from FS_INIT. */
static struct ow32_call cb;         /* FS_* calls into a 16-bit file system are serialized by the kernel */
#define DO32(op) ((unsigned short)CALL32((op), (struct ow32_call __far *)&cb))

/* FS_INIT runs in ring 3 with I/O privilege (CS/SS are ring-3 selectors), where the kernel's flat code
   selector cannot be entered; so no 32-bit code is called here. */
SAMPLE_FSENTRY FS_INIT(char far *szParm, unsigned long pDevHlp, unsigned long far *pMiniFSD)
{
    Device_Help = pDevHlp;          /* keep before anything else could use it */
    return BootInit(szParm);        /* parameters and boot messages */
}

/* ------------------------------------------------------------------ */
/* Volumes                                                              */
/* ------------------------------------------------------------------ */

/* Every request to examine a volume is refused: this module understands no
   on-disk format.  Notifications that a volume went away have nothing to undo,
   so they succeed. */
SAMPLE_FSENTRY FS_MOUNT(unsigned short flag, struct vpfsi far *pvpfsi, struct vpfsd far *pvpfsd,
                        unsigned short hVPB, char far *pBoot)
{
    switch (flag) {
    case MOUNT_VOL_REMOVED:
    case MOUNT_RELEASE:
        return NO_ERROR;
    default:                        /* MOUNT_MOUNT, MOUNT_ACCEPT, anything else */
        /* UNVERIFIED: ERROR_NOT_DOS_DISK is chosen because its meaning ("not a
           disk this file system knows") fits; no allowed source states which
           code the kernel expects from an FSD that declines a volume. */
        return ERROR_NOT_DOS_DISK;
    }
}

/* Nothing is ever attached.  Detach and information queries are answered
   with success, a real attach request is refused. */
SAMPLE_FSENTRY FS_ATTACH(unsigned short flag, char far *pDev, struct vpfsd far *pvpfsd,
                         struct cdfsd far *pcdfsd, void far *pParm, unsigned short far *pLen)
{
    /* UNVERIFIED: this module does not set FS_ATTRIBUTE's FSA_REMOTE bit, so the
       kernel is not expected to call here at all; the answers below are the
       harmless ones, and the output buffers are left untouched. */
    return NO_ERROR;               /* attach, detach and the information query all succeed */
}

SAMPLE_FSENTRY FS_FSINFO(unsigned short flag, unsigned short hVPB, char far *pData,
                         unsigned short cbData, unsigned short level)
{
    cb.a[0] = flag;
    cb.a[1] = hVPB;
    cb.a[2] = OW32_FP(pData);
    cb.a[3] = cbData;
    cb.a[4] = level;
    return DO32(OP_FSINFO);
}

SAMPLE_FSENTRY FS_FLUSHBUF(unsigned short hVPB, unsigned short flag)
{
    return ERROR_NOT_SUPPORTED;
}

/* Nothing is cached, so there is nothing to write back. */
SAMPLE_FSENTRY FS_SHUTDOWN(unsigned short usType, unsigned long ulReserved)
{
    /* UNVERIFIED: success is returned instead of ERROR_NOT_SUPPORTED so that a
       shutdown cannot be reported as failed because of this module. */
    return NO_ERROR;
}

/* ------------------------------------------------------------------ */
/* Process / session notifications                                      */
/* ------------------------------------------------------------------ */

void far pascal _loadds FS_EXIT(unsigned short uid, unsigned short pid, unsigned short pdb)
{
    /* no per-process state is kept */
}

SAMPLE_FSENTRY FS_PROCESSNAME(char far *pNameBuf)
{
    /* UNVERIFIED: success (name left as given) rather than an error, since a
       module that does not rewrite names has nothing to report. */
    return NO_ERROR;
}

/* ------------------------------------------------------------------ */
/* Directory operations                                                 */
/* ------------------------------------------------------------------ */

SAMPLE_FSENTRY FS_CHDIR(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                        char far *pDir, unsigned short iCurDirEnd)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_MKDIR(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd, char far *pName,
                        unsigned short iCurDirEnd, char far *pEABuf, unsigned short flags)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_RMDIR(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                        char far *pName, unsigned short iCurDirEnd)
{
    return ERROR_NOT_SUPPORTED;
}

/* Does the name BIG.BIN match the wildcard pattern pat (* and ?, case-insensitive)? */
static int WildMatch(const char far *pat, const char *name)
{
    char p = *pat, n = *name;

    if (p >= 'a' && p <= 'z') p = (char)(p - 'a' + 'A');
    if (p == 0) return n == 0;
    if (p == '*') {
        for (;;) {
            if (WildMatch(pat + 1, name)) return 1;
            if (!*name) return 0;
            name++;
        }
    }
    if (n == 0) return 0;
    if (p == '?' || p == n) return WildMatch(pat + 1, name + 1);
    return 0;
}

/* The directory of this sample holds one file.  FS_FINDFIRST returns it when the last part of the name matches
   (*, *.*, BIG.*, BIG.BIN ...); FS_FINDNEXT then has nothing more. */
SAMPLE_FSENTRY FS_FINDFIRST(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                            char far *pName, unsigned short iCurDirEnd, unsigned short attr,
                            struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                            char far *pData, unsigned short cbData, unsigned short far *pcMatch,
                            unsigned short level, unsigned short flags)
{
    int len = 0, start, wild = 0, i;
    unsigned short rc;

    while (pName[len]) len++;
    start = len;
    while (start > 0 && pName[start - 1] != '\\' && pName[start - 1] != ':') start--;
    for (i = start; i < len; i++)
        if (pName[i] == '*' || pName[i] == '?') wild = 1;
    *pcMatch = 0;
    if (!WildMatch(pName + start, "BIG.BIN"))
        return wild ? ERROR_NO_MORE_FILES : ERROR_FILE_NOT_FOUND;
    cb.a[0] = level;
    cb.a[1] = OW32_FP(pData);
    cb.a[2] = cbData;
    cb.a[3] = flags;
    rc = DO32(OP_FIND);
    if (rc == NO_ERROR) *pcMatch = 1;
    return rc;
}

SAMPLE_FSENTRY FS_FINDFROMNAME(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                               char far *pData, unsigned short cbData,
                               unsigned short far *pcMatch, unsigned short level,
                               unsigned long position, char far *pName, unsigned short flags)
{
    *pcMatch = 0;
    return ERROR_NO_MORE_FILES;
}

SAMPLE_FSENTRY FS_FINDNEXT(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                           char far *pData, unsigned short cbData,
                           unsigned short far *pcMatch, unsigned short level,
                           unsigned short flags)
{
    *pcMatch = 0;
    return ERROR_NO_MORE_FILES;             /* the only entry was returned by FS_FINDFIRST */
}

SAMPLE_FSENTRY FS_FINDCLOSE(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd)
{
    return NO_ERROR;
}

SAMPLE_FSENTRY FS_FINDNOTIFYFIRST(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                                  char far *pName, unsigned short iCurDirEnd,
                                  unsigned short attr, unsigned short far *pHandle,
                                  char far *pData, unsigned short cbData,
                                  unsigned short far *pcMatch, unsigned short level,
                                  unsigned long timeout)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_FINDNOTIFYNEXT(unsigned short handle, char far *pData, unsigned short cbData,
                                 unsigned short far *pcMatch, unsigned short level,
                                 unsigned long timeout)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_FINDNOTIFYCLOSE(unsigned short handle)
{
    return ERROR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Path-based file operations                                           */
/* ------------------------------------------------------------------ */

/* Offsets in the kernel's open-file record (packed layout, as in core32.c). */
#define SFI32(p, off)  (*(unsigned long far *)((char far *)(p) + (off)))

SAMPLE_FSENTRY FS_OPENCREATE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                             char far *pName, unsigned short iCurDirEnd,
                             struct sffsi far *psffsi, struct sffsd far *psffsd,
                             unsigned long ulOpenMode, unsigned short usOpenFlag,
                             unsigned short far *pusAction, unsigned short usAttr,
                             char far *pEABuf, unsigned short far *pfgenflag)
{
    /* The only file is BIG.BIN, 6000 MB (0x1_7700_0000 bytes), whatever the directory. */
    static const char name[] = "BIG.BIN";
    int len = 0, i;

    while (pName[len]) len++;
    if (len < 7) return ERROR_FILE_NOT_FOUND;
    for (i = 0; i < 7; i++) {
        char c = pName[len - 7 + i];
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c != name[i]) return ERROR_FILE_NOT_FOUND;
    }
    SFI32(psffsi, 18) = 0xFFFFFFFFUL;       /* 32-bit size, clamped */
    SFI32(psffsi, 22) = 0UL;                /* 32-bit position */
    SFI32(psffsi, 42) = 0x77000000UL;       /* 64-bit size: low */
    SFI32(psffsi, 46) = 0x00000001UL;       /*              high */
    SFI32(psffsi, 50) = 0UL;                /* 64-bit position */
    SFI32(psffsi, 54) = 0UL;
    *pusAction = 1;                         /* FILE_EXISTED */
    return NO_ERROR;
}

SAMPLE_FSENTRY FS_OPENPAGEFILE(unsigned long far *pFlags, unsigned long far *pcMaxReq,
                               char far *pName, struct sffsi far *psffsi, struct sffsd far *psffsd,
                               unsigned short OpenMode, unsigned short OpenFlag,
                               unsigned short Attr, unsigned long Reserved)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_DELETE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                         char far *pFile, unsigned short iCurDirEnd)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_MOVE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                       char far *pSrc, unsigned short iSrcCurDirEnd,
                       char far *pDst, unsigned short iDstCurDirEnd, unsigned short flags)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_COPY(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                       char far *pSrc, unsigned short iSrcCurDirEnd,
                       char far *pDst, unsigned short iDstCurDirEnd, unsigned short nameType)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_FILEATTRIBUTE(unsigned short flag, struct cdfsi far *pcdfsi,
                                struct cdfsd far *pcdfsd, char far *pName,
                                unsigned short iCurDirEnd, unsigned short far *pAttr)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_PATHINFO(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                           char far *pName, unsigned short iCurDirEnd, unsigned short level,
                           char far *pData, unsigned short cbData)
{
    static const char name[] = "BIG.BIN";
    int len = 0, i, kind;

    while (pName[len]) len++;
    kind = 0;
    if (len >= 7) {                             /* the file? */
        kind = 1;
        for (i = 0; i < 7; i++) {
            char c = pName[len - 7 + i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            if (c != name[i]) { kind = 0; break; }
        }
    }
    if (!kind) {
        /* the root directory: "Y:\" or "\" (nothing after the last backslash) */
        if (len > 0 && pName[len - 1] == '\\' && (len == 1 || pName[len - 2] == ':')) kind = 2;
    }
    if (!kind) return ERROR_FILE_NOT_FOUND;
    cb.a[0] = flag;
    cb.a[1] = kind;
    cb.a[2] = level;
    cb.a[3] = OW32_FP(pData);
    cb.a[4] = cbData;
    return DO32(OP_PATHINFO);
}

/* ------------------------------------------------------------------ */
/* Operations on open files                                             */
/* ------------------------------------------------------------------ */

SAMPLE_FSENTRY FS_CLOSE(unsigned short type, unsigned short IOflag,
                        struct sffsi far *psffsi, struct sffsd far *psffsd)
{
    return NO_ERROR;
}

SAMPLE_FSENTRY FS_COMMIT(unsigned short type, unsigned short IOflag,
                         struct sffsi far *psffsi, struct sffsd far *psffsd)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_READ(struct sffsi far *psffsi, struct sffsd far *psffsd,
                       char far *pData, unsigned short far *pLen, unsigned short IOflag)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_WRITE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                        char far *pData, unsigned short far *pLen, unsigned short IOflag)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_CHGFILEPTR(struct sffsi far *psffsi, struct sffsd far *psffsd,
                             long offset, unsigned short type, unsigned short IOflag)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_NEWSIZE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                          unsigned long len, unsigned short IOflag)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_FILEINFO(unsigned short flag, struct sffsi far *psffsi, struct sffsd far *psffsd,
                           unsigned short level, char far *pData, unsigned short cbData,
                           unsigned short IOflag)
{
    cb.a[0] = flag;
    cb.a[1] = OW32_FP(psffsi);
    cb.a[2] = OW32_FP(psffsd);
    cb.a[3] = level;
    cb.a[4] = OW32_FP(pData);
    cb.a[5] = cbData;
    cb.a[6] = IOflag;
    return DO32(OP_FILEINFO);
}

SAMPLE_FSENTRY FS_FILEIO(struct sffsi far *psffsi, struct sffsd far *psffsd,
                         char far *pCmdList, unsigned short cbCmdList,
                         unsigned short far *poError, unsigned short IOflag)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_FILELOCKS(struct sffsi far *psffsi, struct sffsd far *psffsd,
                            void far *pUnLockRange, void far *pLockRange,
                            unsigned long timeout, unsigned long flags)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_CANCELLOCKREQUEST(struct sffsi far *psffsi, struct sffsd far *psffsd,
                                    void far *pLockRange)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_ALLOCATEPAGESPACE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                                    unsigned long lSize, unsigned long lWantContig)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_DOPAGEIO(struct sffsi far *psffsi, struct sffsd far *psffsd,
                           struct PageCmdHeader far *pPageCmdList)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_SETSWAP(struct sffsi far *psffsi, struct sffsd far *psffsd)
{
    return ERROR_NOT_SUPPORTED;
}

/* ------------------------------------------------------------------ */
/* Control channels                                                     */
/* ------------------------------------------------------------------ */

SAMPLE_FSENTRY FS_FSCTL(union argdat far *pArgdat, unsigned short iArgType, unsigned short func,
                        char far *pParm, unsigned short lenParm, unsigned short far *plenParmOut,
                        char far *pData, unsigned short lenData, unsigned short far *plenDataOut)
{
    /* Self-test: DosFSCtl(function 0x8001, route by FSD name "SAMPLE32") runs the 32-bit core and returns its
       low 16 bits as the return code; 0x04DE means "32-bit code ran on the flat stack". */
    if (func == 0x8001)
        return DO32(OP_TEST);
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_IOCTL(struct sffsi far *psffsi, struct sffsd far *psffsd,
                        unsigned short cat, unsigned short func,
                        char far *pParm, unsigned short lenParm, unsigned far *pParmLenInOut,
                        char far *pData, unsigned short lenData, unsigned far *pDataLenInOut)
{
    return ERROR_NOT_SUPPORTED;
}

SAMPLE_FSENTRY FS_NMPIPE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                         unsigned short OpType, union npoper far *pOpRec,
                         char far *pData, char far *pName)
{
    return ERROR_NOT_SUPPORTED;
}
