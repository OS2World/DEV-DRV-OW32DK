/*
 * ram16.c - the 16-bit part of OW32RAM.SYS, a RAM disk block device driver with a 32-bit core (OW32DK).
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * The message and parameter code follows init.c of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 * Request packets as in the OS/2 Physical Device Driver Reference.
 *
 * The 32-bit core keeps the disk; this file takes the request packets apart.  A read or write gives a physical
 * buffer address: it is mapped with PhysToVirt in windows of 32 KB and each window is copied by the core.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "ramdisk.h"
#include "version.h"

typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;

extern BYTE end_of_code;                /* last byte of the resident code (tail.asm) */
extern BYTE end_of_data;                /* last byte of the resident data            */
extern WORD __far __pascal PHYSTOVIRT(DWORD phys, WORD cb, void __far * __far *pvirt);

/* DOS calls used at INIT time (imports) */
extern WORD __far __pascal DosRead(WORD hf, void __far *buf, WORD len, WORD __far *got);
extern WORD __far __pascal DosWrite(WORD hf, void __far *buf, WORD len, WORD __far *done);
extern WORD __far __pascal DosBeep(WORD freq, WORD ms);

/* ---- request packets ------------------------------------------------------ */
typedef struct {
    BYTE    length;
    BYTE    unit;
    BYTE    command;
    WORD    status;
    BYTE    reserved[8];
} RPHEADER;

typedef struct {
    RPHEADER h;
    BYTE    units;
    void __far *devHelp;                /* DevHlp entry point                       */
    char __far *args;                   /* the DEVICE= line                         */
    BYTE    drive;                      /* drive number of the first unit (0 = A)   */
} RPINIT_IN;

typedef struct {
    RPHEADER h;
    BYTE    units;                      /* out: number of units                     */
    WORD    endCode;
    WORD    endData;
    void __far *bpbArray;               /* out: array of near pointers to the BPBs  */
} RPINIT_OUT;

typedef struct {
    RPHEADER h;
    BYTE    media;
    signed char changed;                /* out: -1 changed, 0 unsure, 1 unchanged   */
    void __far *volumeId;
} RPMEDIACHECK;

typedef struct {
    RPHEADER h;
    BYTE    media;
    void __far *transfer;
    void __far *bpb;                    /* out: the BPB                             */
    BYTE    drive;
} RPBUILDBPB;

typedef struct {
    RPHEADER h;
    BYTE    media;
    DWORD   address;                    /* PHYSICAL address of the buffer           */
    WORD    count;                      /* in: sectors wanted, out: sectors done    */
    DWORD   start;                      /* first sector                             */
    WORD    sfn;
} RPRW;

typedef struct {
    RPHEADER h;
    BYTE    category;
    BYTE    function;
    void __far *parm;
    void __far *data;
    WORD    sfn;
    WORD    parmLen;
    WORD    dataLen;
} RPIOCTL;

#define CMD_INIT          0
#define CMD_MEDIA_CHECK   1
#define CMD_BUILD_BPB     2
#define CMD_READ          4
#define CMD_WRITE         8
#define CMD_WRITE_VERIFY  9
#define CMD_OPEN          13
#define CMD_CLOSE         14
#define CMD_REMOVABLE     15
#define CMD_IOCTL         16
#define CMD_RESET_MEDIA   17
#define CMD_GET_DRIVEMAP  18
#define CMD_SET_DRIVEMAP  19
#define CMD_SHUTDOWN      28

#define ST_DONE           0x0100
#define ST_BUSY           0x0200        /* for REMOVABLE: the media is not removable */
#define ST_ERROR          0x8000
#define ERR_BAD_COMMAND   0x0003
#define ERR_SECTOR        0x0008        /* sector not found                          */
#define ERR_GENERAL       0x000C

#define DSK_CATEGORY      0x08
#define DSK_GETDEVICEPARAMS 0x63

#pragma pack(1)
typedef struct {                        /* data packet of DSK_GETDEVICEPARAMS        */
    struct ow32_bpb bpb;
    WORD    cylinders;
    BYTE    deviceType;
    WORD    attributes;
} DEVICEPARAMS;
#pragma pack()

/* ---- state ---------------------------------------------------------------- */
void (__far *Device_Help)(void);        /* filled by INIT, used by kit\physvirt.asm  */
static struct ow32_bpb bpb = OW32_BPB_INIT;
static WORD bpbArray[1];
static struct ow32_call cb;             /* shared: CALL32 copies it on entry to the core */
static void __far *virt;
static int mediaSeen;
static struct ow32_ramstats counts;

/* ---- boot messages (INIT only) -------------------------------------------- */
static int fVerbose, fQuiet, fWait, fBeep;
static char line[100];
static char text[80];
static WORD done, got;
static BYTE key;

static int slen(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

static int upc(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

static void emit(const char *msg)
{
    int len, n, cut, i, k;
    const int prefix = sizeof(DRIVER_NAME ": ") - 1;

    if (fQuiet) return;
    len = slen(msg);
    while (len > 0) {
        n = len;
        if (n > 79 - prefix) {
            cut = 79 - prefix;
            while (cut > 0 && msg[cut] != ' ') cut--;
            n = cut ? cut : 79 - prefix;
        }
        k = 0;
        for (i = 0; i < prefix; i++) line[k++] = (DRIVER_NAME ": ")[i];
        for (i = 0; i < n; i++)      line[k++] = msg[i];
        line[k++] = '\r';
        line[k++] = '\n';
        DosWrite(1, (void __far *)line, k, (WORD __far *)&done);
        msg += n; len -= n;
        if (len > 0 && *msg == ' ') { msg++; len--; }
    }
}

static void parseArgs(const char __far *p)
{
    if (p == 0) return;
    while (*p == ' ' || *p == '\t') p++;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;     /* skip the driver file name */
    for (;;) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == 0 || *p == '\r' || *p == '\n') break;
        if (*p == '/' || *p == '-') {
            p++;
            if (upc(p[0]) == 'A' && upc(p[1]) == 'A') { fBeep = 1; p += 2; }
            else {
                switch (upc(*p)) {
                case 'V': fVerbose = 1; break;
                case 'Q': fQuiet = 1;   break;
                case 'W': fWait = 1;    break;
                default:  break;
                }
                if (*p) p++;
            }
        } else {
            while (*p && *p != ' ' && *p != '\t') p++;
        }
    }
}

static void initDriver(RPINIT_IN __far *in)
{
    RPINIT_OUT __far *out = (RPINIT_OUT __far *)in;
    BYTE drive = in->drive;

    Device_Help = (void (__far *)(void))in->devHelp;
    parseArgs((const char __far *)in->args);
    if (fVerbose)
        emit("Version " VER_STRING " (built " __DATE__ ")");
    if (drive < 26) {
        static const char t[] = "RAM disk of 8 MB is drive ?:";
        int i;
        for (i = 0; i < sizeof t; i++) text[i] = t[i];
        text[sizeof t - 3] = (char)('A' + drive);
        if (fVerbose) emit(text);
    }

    bpbArray[0] = (WORD)&bpb;
    out->units    = 1;
    out->endCode  = (WORD)&end_of_code;
    out->endData  = (WORD)&end_of_data;
    out->bpbArray = (void __far *)bpbArray;
    out->h.status = ST_DONE;

    if (fWait && !fQuiet) {
        emit("Press any key to continue.");
        DosRead(0, (void __far *)&key, 1, (WORD __far *)&got);
    }
    if (fBeep)
        DosBeep(1000, 120);
}

/* ---- run-time requests ----------------------------------------------------- */
static WORD readWrite(RPRW __far *rw, WORD op)
{
    DWORD sector = rw->start, phys = rw->address;
    WORD  left = rw->count, done2 = 0, n;

    if (sector >= TOTAL_SECTORS || left > TOTAL_SECTORS - sector) {
        rw->count = 0;
        return ST_DONE | ST_ERROR | ERR_SECTOR;
    }
    while (left > 0) {
        n = left > MAX_CHUNK_SECTORS ? MAX_CHUNK_SECTORS : left;
        if (PHYSTOVIRT(phys, (WORD)(n * SECTOR_BYTES), (void __far * __far *)&virt) != 0)
            break;
        cb.a[0] = OW32_FP(virt);
        cb.a[1] = sector;
        cb.a[2] = n;
        if (CALL32(op, (struct ow32_call __far *)&cb) != 0)
            break;
        sector += n;
        if (op == OP_READ) counts.sectorsRead += n; else counts.sectorsWritten += n;
        phys += (DWORD)n * SECTOR_BYTES;
        left -= n;
        done2 += n;
    }
    rw->count = done2;
    if (op == OP_READ) counts.readRequests++; else counts.writeRequests++;
    return left == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
}

static WORD deviceParams(RPIOCTL __far *io)
{
    DEVICEPARAMS __far *p = (DEVICEPARAMS __far *)io->data;
    const BYTE *s = (const BYTE *)&bpb;
    BYTE __far *d;
    int i;

    if (io->category == RAM_CATEGORY && io->function == RAM_STATS) {
        d = (BYTE __far *)io->data;
        if (d == 0 || io->dataLen < sizeof counts)
            return ST_DONE | ST_ERROR | ERR_GENERAL;
        for (i = 0; i < sizeof counts; i++) d[i] = ((const BYTE *)&counts)[i];
        return ST_DONE;
    }
    if (io->category != DSK_CATEGORY || io->function != DSK_GETDEVICEPARAMS)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    if (p == 0 || (io->dataLen != 0 && io->dataLen < sizeof(DEVICEPARAMS)))
        return ST_DONE | ST_ERROR | ERR_GENERAL;
    d = (BYTE __far *)&p->bpb;
    for (i = 0; i < sizeof bpb; i++) d[i] = s[i];
    p->cylinders  = (WORD)CYLINDERS;
    p->deviceType = 5;                  /* fixed disk                                */
    p->attributes = 0x0005;             /* not removable, addresses above 16 MB      */
    return ST_DONE;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        initDriver((RPINIT_IN __far *)rp);
        break;
    case CMD_MEDIA_CHECK:
        /* "changed" once, so that the kernel asks for the BPB; the memory disk never changes afterwards */
        ((RPMEDIACHECK __far *)rp)->changed = mediaSeen ? 1 : -1;
        mediaSeen = 1;
        rp->status = ST_DONE;
        break;
    case CMD_BUILD_BPB:
        if (CALL32(OP_SETUP, (struct ow32_call __far *)&cb) != 0) {
            rp->status = ST_DONE | ST_ERROR | ERR_GENERAL;
        } else {
            ((RPBUILDBPB __far *)rp)->bpb = (void __far *)&bpb;
            rp->status = ST_DONE;
        }
        break;
    case CMD_READ:
        rp->status = readWrite((RPRW __far *)rp, OP_READ);
        break;
    case CMD_WRITE:
    case CMD_WRITE_VERIFY:
        rp->status = readWrite((RPRW __far *)rp, OP_WRITE);
        break;
    case CMD_IOCTL:
        rp->status = deviceParams((RPIOCTL __far *)rp);
        break;
    case CMD_REMOVABLE:
        rp->status = ST_DONE | ST_BUSY;     /* busy bit set: not removable */
        break;
    case CMD_OPEN:
    case CMD_CLOSE:
    case CMD_RESET_MEDIA:
    case CMD_GET_DRIVEMAP:
    case CMD_SET_DRIVEMAP:
    case CMD_SHUTDOWN:
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
