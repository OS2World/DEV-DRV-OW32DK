/*
 * Sample IFS driver (Open Watcom).  Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * fsd.h - declarations for an OS/2 installable file system driver (IFS):
 * the data records the kernel hands to the FS_* entry points, the constants
 * of those calls, and the entry point prototypes.
 *
 * Written from the public description of the IFS interface only; see
 * PROVENANCE-BSD.md.  Anything that the public description does not settle is
 * marked UNVERIFIED.
 *
 * Target: 16-bit Open Watcom C (wcc -ms -bt=os2); "far" and "pascal" are
 * compiler keywords.
 */

#ifndef SAMPLEIFS_FSD_H_INCLUDED
#define SAMPLEIFS_FSD_H_INCLUDED

/* ------------------------------------------------------------------ */
/* Calling convention                                                   */
/* ------------------------------------------------------------------ */

/* Every FS_* entry is a far routine using the Pascal convention (callee pops
   the arguments, left-to-right push order).  The result is an OS/2 error code,
   zero meaning success.

   UNVERIFIED: the public description does not say what DS holds on entry.
   _loadds (reload DS from this module's default data segment) is the choice
   the sample sources themselves make; it is not taken from a document. */
#define SAMPLE_FSENTRY  int far pascal _loadds

/* ------------------------------------------------------------------ */
/* Structure layout                                                     */
/* ------------------------------------------------------------------ */

/* UNVERIFIED: no permissively licensed source states how the kernel packs
   these records.  Two-byte packing (the 16-bit default alignment) is assumed.
   It only matters where a one-byte field is followed by a field that is wider
   than one byte, i.e. sffsi.sfi_tstamp -> sfi_type, and for the total size
   after the final one-byte field of vpfsi / sffsi.  If the real layout is
   byte-packed, change the pack value below to 1
   and review those fields. */
#pragma pack(push, 2)

/* ------------------------------------------------------------------ */
/* Volume parameter block                                               */
/* ------------------------------------------------------------------ */

/* part owned by the kernel (file-system independent) */
struct vpfsi {
    unsigned long  vpi_vid;        /* 32-bit volume identifier */
    unsigned long  vpi_hDEV;       /* handle of the block device driver */
    unsigned short vpi_bsize;      /* bytes per sector */
    unsigned long  vpi_totsec;     /* number of sectors on the volume */
    unsigned short vpi_trksec;     /* sectors per track */
    unsigned short vpi_nhead;      /* number of heads */
    char           vpi_text[12];   /* volume label, ASCIIZ */
    void far      *vpi_pDCS;       /* device capability structure */
    void far      *vpi_pVCS;       /* volume characteristics */
    unsigned char  vpi_drive;      /* drive number, 0 = A */
    unsigned char  vpi_unit;       /* unit code */
};

/* part owned by the file system driver (36 bytes of scratch space) */
struct vpfsd {
    char           vpd_work[36];
};

/* ------------------------------------------------------------------ */
/* Current directory                                                    */
/* ------------------------------------------------------------------ */

/* kernel part; the driver must treat it as read-only */
struct cdfsi {
    unsigned short cdi_hVPB;       /* handle of the volume the directory is on */
    unsigned short cdi_end;        /* offset of the end of the root part of the path */
    char           cdi_flags;      /* kernel flags */
    char           cdi_curdir[260];/* text of the directory */
};

/* driver part (8 bytes of scratch space) */
struct cdfsd {
    char           cdd_work[8];
};

/* ------------------------------------------------------------------ */
/* Open file                                                            */
/* ------------------------------------------------------------------ */

/* kernel part of an open file instance */
struct sffsi {
    unsigned long  sfi_mode;       /* access and sharing mode */
    unsigned short sfi_hVPB;       /* handle of the volume */
    unsigned short sfi_ctime;      /* creation time */
    unsigned short sfi_cdate;      /* creation date */
    unsigned short sfi_atime;      /* last access time */
    unsigned short sfi_adate;      /* last access date */
    unsigned short sfi_mtime;      /* last write time */
    unsigned short sfi_mdate;      /* last write date */
    unsigned long  sfi_size;       /* file size */
    unsigned long  sfi_position;   /* current read/write position */
    unsigned short sfi_UID;        /* user id of the first opener */
    unsigned short sfi_PID;        /* process id of the first opener */
    unsigned short sfi_PDB;        /* DOS-mode process id of the first opener */
    unsigned short sfi_selfsfn;    /* system file number of this instance */
    unsigned char  sfi_tstamp;     /* ST_* time stamp flags */
    unsigned short sfi_type;       /* SFI_TYPE_* */
    unsigned long  sfi_pPVDBFil;   /* performance counter data block pointer */
    unsigned char  sfi_DOSattr;    /* DOS attributes (D/S/A/H/R) */
};

/* driver part of an open file instance (30 bytes of scratch space) */
struct sffsd {
    char           sfd_work[30];
};

/* ------------------------------------------------------------------ */
/* File search                                                          */
/* ------------------------------------------------------------------ */

struct fsfsi {
    unsigned short fsi_hVPB;       /* handle of the volume */
};

/* driver part of a search (24 bytes of scratch space) */
struct fsfsd {
    char           fsd_work[24];
};

/* ------------------------------------------------------------------ */
/* FS_FSCTL argument union                                              */
/* ------------------------------------------------------------------ */

union argdat {
    struct {                       /* iArgType == FSCTL_ARG_FILEINSTANCE */
        struct sffsi far *psffsi;
        struct sffsd far *psffsd;
    } sf;
    struct {                       /* iArgType == FSCTL_ARG_CURDIR */
        struct cdfsi far *pcdfsi;
        struct cdfsd far *pcdfsd;
        char far         *pPath;
        unsigned short    iCurDirEnd;
    } cd;
    /* iArgType == FSCTL_ARG_NONE: the pointer passed is NULL */
};

/* FS_FSCTL: result of function FSCTL_FUNC_EASIZE */
struct EASizeBufStruc {
    unsigned short easb_MaxEASize;     /* largest single EA */
    unsigned long  easb_MaxEAListSize; /* largest complete EA list */
};

/* ------------------------------------------------------------------ */
/* Locks and paging                                                     */
/* ------------------------------------------------------------------ */

/* one range of a lock or unlock request (FS_FILELOCKS, FS_CANCELLOCKREQUEST) */
struct filelock {
    unsigned long  FileOffset;     /* where the range starts */
    unsigned long  RangeLength;    /* its length; 0 = nothing to do */
};

/* one paging operation */
struct PageCmd {
    unsigned char  Cmd;            /* read / write / verify */
    unsigned char  Priority;       /* same values as in a request packet */
    unsigned char  Status;         /* status byte */
    unsigned char  Error;          /* error code */
    unsigned long  Addr;           /* physical (0:32) or virtual (16:16) address */
    unsigned long  FileOffset;     /* byte offset in the page file */
};

/* header of a paging request (FS_DOPAGEIO).  OpCount operations follow the
   header; the declaration of the first one is the public description's. */
struct PageCmdHeader {
    unsigned char  InFlags;        /* input flags */
    unsigned char  OutFlags;       /* output flags, zero on entry */
    unsigned char  OpCount;        /* number of operations */
    unsigned char  Pad;            /* padding */
    unsigned long  Reserved1;
    unsigned long  Reserved2;
    unsigned long  Reserved3;
    struct PageCmd PageCmdList;    /* first operation */
};

/* ------------------------------------------------------------------ */
/* Named pipe operation records (FS_NMPIPE)                             */
/* ------------------------------------------------------------------ */

/* NMP_GetPHandState / NMP_SetPHandState */
struct phs_param {
    short phs_len;                 /* length of this record */
    short phs_dlen;                /* length of the data block, 0 = none */
    short phs_pmode;               /* pipe mode set or returned */
};

/* NMP_PipeQInfo */
struct npi_param {
    short npi_len;
    short npi_dlen;
    short npi_level;               /* information level wanted */
};

/* NMP_ReadRaw */
struct npr_param {
    short npr_len;
    short npr_dlen;
    short npr_nbyt;                /* bytes read */
};

/* NMP_WriteRaw */
struct npw_param {
    short npw_len;
    short npw_dlen;
    short npw_nbyt;                /* bytes written */
};

/* NMP_WaitPipe */
struct npq_param {
    short npq_len;
    short npq_dlen;
    long  npq_timeo;               /* time-out, milliseconds */
    short npq_prio;                /* priority of the caller */
};

/* NMP_CallPipe */
struct npx_param {
    short          npx_len;
    unsigned short npx_ilen;       /* length of the input buffer */
    char far      *npx_obuf;       /* output buffer */
    /* UNVERIFIED: the public description names this field npx_ilen a second
       time and comments it "length of out-buffer"; npx_olen is our reading
       (compare npt_param). */
    unsigned short npx_olen;       /* length of the output buffer */
    unsigned short npx_nbyt;       /* bytes read */
    long           npx_timeo;      /* time-out, milliseconds */
};

/* NMP_PeekPipe */
struct npp_param {
    short          npp_len;
    unsigned short npp_dlen;
    unsigned short npp_nbyt;       /* bytes read */
    unsigned short npp_av10;       /* bytes left in the pipe */
    unsigned short npp_av11;       /* bytes left in the current message */
    unsigned short npp_state;      /* pipe state */
};

/* NMP_TransactPipe */
struct npt_param {
    short          npt_len;
    unsigned short npt_ilen;       /* length of the input buffer */
    char far      *npt_obuf;       /* output buffer */
    unsigned short npt_olen;       /* length of the output buffer */
    unsigned short npt_nbyt;       /* bytes read */
};

/* NMP_QNmPipeSemState */
struct qnps_param {
    unsigned short qnps_len;
    unsigned short qnps_dlen;
    long           qnps_semh;      /* system semaphore handle */
    unsigned short qnps_nbyt;      /* bytes returned */
};

/* NMP_ConnectPipe */
struct npc_param {
    unsigned short npc_len;
    unsigned short npc_dlen;
};

/* NMP_DisconnectPipe */
struct npd_param {
    unsigned short npd_len;
    unsigned short npd_dlen;
};

/* the operation record passed to FS_NMPIPE; its kind depends on OpType */
union npoper {
    struct phs_param  phs;
    struct npi_param  npi;
    struct npr_param  npr;
    struct npw_param  npw;
    struct npq_param  npq;
    struct npx_param  npx;
    struct npp_param  npp;
    struct npt_param  npt;
    struct qnps_param qnps;
    struct npc_param  npc;
    struct npd_param  npd;
};

#pragma pack(pop)

/* ------------------------------------------------------------------ */
/* Constants                                                            */
/* ------------------------------------------------------------------ */

/* FS_MOUNT, argument "flag" */
#define MOUNT_MOUNT        0   /* examine the volume; accept it if recognised */
#define MOUNT_VOL_REMOVED  1   /* volume left its drive, references remain */
#define MOUNT_RELEASE      2   /* last reference gone: free everything */
#define MOUNT_ACCEPT       3   /* take the volume unseen, it is about to be formatted */

/* FS_ATTACH, argument "flag" */
#define FSA_ATTACH         0   /* attach a drive or character device */
#define FSA_DETACH         1   /* detach it */
#define FSA_ATTACH_INFO    2   /* report attachment information */

/* FS_ATTRIBUTE bits */
#define FSA_REMOTE         0x00000001UL  /* remote file system (static attachment) */
#define FSA_UNC            0x00000002UL  /* understands UNC names */
#define FSA_LOCK           0x00000004UL  /* wants FS_FILEIO and lock calls */
#define FSA_LVL7           0x00000008UL  /* case preserving: wants path-info level 7 */
#define FSA_LARGEFILE      0x00000020UL  /* understands files over 2 GB (64-bit offsets) */
#define FSA_EXTENDED       0x80000000UL  /* more attribute information exists */
/* bits 30..28 carry a version number; bits 27..4 are reserved */

/* FS_CHDIR, argument "flag" */
#define CD_EXPLICIT        0   /* explicit directory change */
#define CD_VERIFY          1   /* check that the working directory is still valid */
#define CD_FREE            2   /* reference to the directory is being dropped */

/* FS_CLOSE, argument "type" */
#define FS_CL_ORDINARY     0   /* not the last close of the file */
#define FS_CL_FORPROC      1   /* last close for this process */
#define FS_CL_FORSYS       2   /* last close for the whole system */

/* FS_COMMIT, argument "type" */
#define FS_COMMIT_ONE      1   /* one handle (DosBufReset of a handle) */
#define FS_COMMIT_ALL      2   /* all handles (DosBufReset of -1) */

/* FS_SHUTDOWN, argument "type" */
#define SD_BEGIN           0   /* shutdown starts */
#define SD_COMPLETE        1   /* shutdown ends */

/* FS_FLUSHBUF, argument "flag" */
#define FLUSH_RETAIN       0   /* cached data may stay */
#define FLUSH_DISCARD      1   /* drop cached data after writing it */

/* FS_FSINFO / FS_FILEINFO / FS_PATHINFO / FS_FILEATTRIBUTE, "flag" */
#define INFO_RETRIEVE      0   /* read the information */
#define INFO_SET           1   /* write the information */
#define INFO_SET_WRITETHRU 0x0010  /* FS_PATHINFO only: write through to disk */

/* IOflag bits of the file calls */
#define IOFL_WRITETHRU     0x0010
#define IOFL_NOCACHE       0x0020

/* FS_CHGFILEPTR, argument "type" */
#define CFP_FROM_START     0
#define CFP_FROM_CURRENT   1
#define CFP_FROM_END       2

/* sffsi.sfi_tstamp bits */
#define ST_SCREAT          0x01  /* stamp creation time */
#define ST_PCREAT          0x02  /* propagate creation time */
#define ST_SWRITE          0x04  /* stamp last write time */
#define ST_PWRITE          0x08  /* propagate last write time */
#define ST_SREAD           0x10  /* stamp last read time */
#define ST_PREAD           0x20  /* propagate last read time */

/* sffsi.sfi_type values; the FCB bit is kept by the driver */
#define SFI_TYPE_FILE      0x0000
#define SFI_TYPE_DEVICE    0x0001
#define SFI_TYPE_PIPE      0x0002
#define SFI_TYPE_FCB       0x0004

/* FS_OPENCREATE: bit in *pfgenflag */
#define FGEN_NEEDEA        0x0001  /* the file has critical extended attributes */

/* name-type / flags bit of FS_FINDFIRST, FS_MOVE, FS_MKDIR, FS_COPY */
#define FS_NON83NAME       0x0040  /* not an 8.3 name */

/* FS_COPY, argument "flag" */
#define COPY_REPLACE       0x0001  /* an existing target is replaced */
#define COPY_APPEND        0x0002  /* source is appended to the target */

/* FS_FINDFIRST / FS_FINDFROMNAME / FS_FINDNEXT, argument "flags" */
#define FIND_NOPOSITION    0   /* plain DosFindFirst record format */
#define FIND_POSITION      1   /* records carry a file position */

/* FS_FILELOCKS, argument "flags" */
#define LOCK_SHARE         0x00000001UL  /* others may share the range */
#define LOCK_ATOMIC        0x00000002UL  /* atomic lock/unlock pair */

/* FS_FSCTL, argument "iArgType" */
#define FSCTL_ARG_FILEINSTANCE 1   /* pArgdat->sf valid */
#define FSCTL_ARG_CURDIR       2   /* pArgdat->cd valid */
#define FSCTL_ARG_NONE         3   /* pArgdat is NULL */

/* FS_FSCTL, argument "func" */
#define FSCTL_FUNC_NEWIO       1   /* explain an extended error code */
#define FSCTL_FUNC_EASIZE      2   /* report maximum EA sizes */

/* FS_OPENPAGEFILE, bits in *pFlags */
#define PGIO_FI_FIRSTOPEN  0x00000001UL  /* first open of the page file */
#define PGIO_FI_PHYSICAL   0x00004000UL  /* page list wants physical addresses */
#define PGIO_FI_VIRTUAL    0x00008000UL  /* page list wants 16:16 addresses */

/* FS_NMPIPE, argument "OpType" */
#define NMP_GetPHandState    0x21
#define NMP_SetPHandState    0x01
#define NMP_PipeQInfo        0x22
#define NMP_PeekPipe         0x23
#define NMP_ConnectPipe      0x24
#define NMP_DisconnectPipe   0x25
#define NMP_TransactPipe     0x26
#define NMP_ReadRaw          0x11
#define NMP_WriteRaw         0x31
#define NMP_WaitPipe         0x53
#define NMP_CallPipe         0x54
#define NMP_QNmPipeSemState  0x58

/* ------------------------------------------------------------------ */
/* Exported data                                                        */
/* ------------------------------------------------------------------ */

/* ASCIIZ name under which the kernel knows this file system */
extern char pascal FS_NAME[];

/* capability bits, FSA_* above */
extern unsigned long pascal FS_ATTRIBUTE;

/* ------------------------------------------------------------------ */
/* Entry points                                                         */
/* ------------------------------------------------------------------ */

/* Notes on parameter types:
   - FS_IOCTL: the public description writes the two in/out length pointers
     without "far"; far is used here, like every other pointer of the
     interface (UNVERIFIED).
   - FS_ALLOCATEPAGESPACE: the public description's example declares
     ulWantContig as unsigned short although it is a byte count; the sample
     sources use unsigned long, which is used here (UNVERIFIED).
   - FS_FILELOCKS / FS_CANCELLOCKREQUEST: the ranges are struct filelock far *;
     they are declared void far * so that the sample sources compile
     unchanged.  The representation is identical. */

/* initialisation and volumes */
SAMPLE_FSENTRY FS_INIT(char far *szParm, unsigned long pDevHlp, unsigned long far *pMiniFSD);
SAMPLE_FSENTRY FS_MOUNT(unsigned short flag, struct vpfsi far *pvpfsi, struct vpfsd far *pvpfsd,
                        unsigned short hVPB, char far *pBoot);
SAMPLE_FSENTRY FS_ATTACH(unsigned short flag, char far *pDev, struct vpfsd far *pvpfsd,
                         struct cdfsd far *pcdfsd, void far *pParm, unsigned short far *pLen);
SAMPLE_FSENTRY FS_FSINFO(unsigned short flag, unsigned short hVPB, char far *pData,
                         unsigned short cbData, unsigned short level);
SAMPLE_FSENTRY FS_FLUSHBUF(unsigned short hVPB, unsigned short flag);
SAMPLE_FSENTRY FS_SHUTDOWN(unsigned short usType, unsigned long ulReserved);

/* process notifications */
void far pascal _loadds FS_EXIT(unsigned short uid, unsigned short pid, unsigned short pdb);
SAMPLE_FSENTRY FS_PROCESSNAME(char far *pNameBuf);

/* directories */
SAMPLE_FSENTRY FS_CHDIR(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                        char far *pDir, unsigned short iCurDirEnd);
SAMPLE_FSENTRY FS_MKDIR(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd, char far *pName,
                        unsigned short iCurDirEnd, char far *pEABuf, unsigned short flags);
SAMPLE_FSENTRY FS_RMDIR(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                        char far *pName, unsigned short iCurDirEnd);
SAMPLE_FSENTRY FS_FINDFIRST(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                            char far *pName, unsigned short iCurDirEnd, unsigned short attr,
                            struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                            char far *pData, unsigned short cbData, unsigned short far *pcMatch,
                            unsigned short level, unsigned short flags);
SAMPLE_FSENTRY FS_FINDFROMNAME(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                               char far *pData, unsigned short cbData,
                               unsigned short far *pcMatch, unsigned short level,
                               unsigned long position, char far *pName, unsigned short flags);
SAMPLE_FSENTRY FS_FINDNEXT(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd,
                           char far *pData, unsigned short cbData,
                           unsigned short far *pcMatch, unsigned short level,
                           unsigned short flags);
SAMPLE_FSENTRY FS_FINDCLOSE(struct fsfsi far *pfsfsi, struct fsfsd far *pfsfsd);
SAMPLE_FSENTRY FS_FINDNOTIFYFIRST(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                                  char far *pName, unsigned short iCurDirEnd,
                                  unsigned short attr, unsigned short far *pHandle,
                                  char far *pData, unsigned short cbData,
                                  unsigned short far *pcMatch, unsigned short level,
                                  unsigned long timeout);
SAMPLE_FSENTRY FS_FINDNOTIFYNEXT(unsigned short handle, char far *pData, unsigned short cbData,
                                 unsigned short far *pcMatch, unsigned short level,
                                 unsigned long timeout);
SAMPLE_FSENTRY FS_FINDNOTIFYCLOSE(unsigned short handle);

/* path based file operations */
SAMPLE_FSENTRY FS_OPENCREATE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                             char far *pName, unsigned short iCurDirEnd,
                             struct sffsi far *psffsi, struct sffsd far *psffsd,
                             unsigned long ulOpenMode, unsigned short usOpenFlag,
                             unsigned short far *pusAction, unsigned short usAttr,
                             char far *pEABuf, unsigned short far *pfgenflag);
SAMPLE_FSENTRY FS_OPENPAGEFILE(unsigned long far *pFlags, unsigned long far *pcMaxReq,
                               char far *pName, struct sffsi far *psffsi, struct sffsd far *psffsd,
                               unsigned short OpenMode, unsigned short OpenFlag,
                               unsigned short Attr, unsigned long Reserved);
SAMPLE_FSENTRY FS_DELETE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                         char far *pFile, unsigned short iCurDirEnd);
SAMPLE_FSENTRY FS_MOVE(struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                       char far *pSrc, unsigned short iSrcCurDirEnd,
                       char far *pDst, unsigned short iDstCurDirEnd, unsigned short flags);
SAMPLE_FSENTRY FS_COPY(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                       char far *pSrc, unsigned short iSrcCurDirEnd,
                       char far *pDst, unsigned short iDstCurDirEnd, unsigned short nameType);
SAMPLE_FSENTRY FS_FILEATTRIBUTE(unsigned short flag, struct cdfsi far *pcdfsi,
                                struct cdfsd far *pcdfsd, char far *pName,
                                unsigned short iCurDirEnd, unsigned short far *pAttr);
SAMPLE_FSENTRY FS_PATHINFO(unsigned short flag, struct cdfsi far *pcdfsi, struct cdfsd far *pcdfsd,
                           char far *pName, unsigned short iCurDirEnd, unsigned short level,
                           char far *pData, unsigned short cbData);

/* operations on open files */
SAMPLE_FSENTRY FS_CLOSE(unsigned short type, unsigned short IOflag,
                        struct sffsi far *psffsi, struct sffsd far *psffsd);
SAMPLE_FSENTRY FS_COMMIT(unsigned short type, unsigned short IOflag,
                         struct sffsi far *psffsi, struct sffsd far *psffsd);
SAMPLE_FSENTRY FS_READ(struct sffsi far *psffsi, struct sffsd far *psffsd,
                       char far *pData, unsigned short far *pLen, unsigned short IOflag);
SAMPLE_FSENTRY FS_WRITE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                        char far *pData, unsigned short far *pLen, unsigned short IOflag);
SAMPLE_FSENTRY FS_CHGFILEPTR(struct sffsi far *psffsi, struct sffsd far *psffsd,
                             long offset, unsigned short type, unsigned short IOflag);
SAMPLE_FSENTRY FS_NEWSIZE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                          unsigned long len, unsigned short IOflag);
SAMPLE_FSENTRY FS_FILEINFO(unsigned short flag, struct sffsi far *psffsi, struct sffsd far *psffsd,
                           unsigned short level, char far *pData, unsigned short cbData,
                           unsigned short IOflag);
SAMPLE_FSENTRY FS_FILEIO(struct sffsi far *psffsi, struct sffsd far *psffsd,
                         char far *pCmdList, unsigned short cbCmdList,
                         unsigned short far *poError, unsigned short IOflag);
SAMPLE_FSENTRY FS_FILELOCKS(struct sffsi far *psffsi, struct sffsd far *psffsd,
                            void far *pUnLockRange, void far *pLockRange,
                            unsigned long timeout, unsigned long flags);
SAMPLE_FSENTRY FS_CANCELLOCKREQUEST(struct sffsi far *psffsi, struct sffsd far *psffsd,
                                    void far *pLockRange);
SAMPLE_FSENTRY FS_ALLOCATEPAGESPACE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                                    unsigned long lSize, unsigned long lWantContig);
SAMPLE_FSENTRY FS_DOPAGEIO(struct sffsi far *psffsi, struct sffsd far *psffsd,
                           struct PageCmdHeader far *pPageCmdList);
SAMPLE_FSENTRY FS_SETSWAP(struct sffsi far *psffsi, struct sffsd far *psffsd);

/* control channels */
SAMPLE_FSENTRY FS_FSCTL(union argdat far *pArgdat, unsigned short iArgType, unsigned short func,
                        char far *pParm, unsigned short lenParm, unsigned short far *plenParmOut,
                        char far *pData, unsigned short lenData, unsigned short far *plenDataOut);
SAMPLE_FSENTRY FS_IOCTL(struct sffsi far *psffsi, struct sffsd far *psffsd,
                        unsigned short cat, unsigned short func,
                        char far *pParm, unsigned short lenParm, unsigned far *pParmLenInOut,
                        char far *pData, unsigned short lenData, unsigned far *pDataLenInOut);
SAMPLE_FSENTRY FS_NMPIPE(struct sffsi far *psffsi, struct sffsd far *psffsd,
                         unsigned short OpType, union npoper far *pOpRec,
                         char far *pData, char far *pName);

#endif
