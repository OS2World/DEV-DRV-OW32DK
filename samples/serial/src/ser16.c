/*
 * ser16.c - the 16-bit part of OW32SER.SYS, a test driver for a 16550 serial port using hardware interrupts, with a
 * 32-bit core (OW32DK).
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * The message and parameter code follows init.c of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "serial.h"
#include "version.h"

typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;

extern BYTE end_of_code;
extern BYTE end_of_data;
extern WORD __far __pascal SETIRQ(void);        /* irq.asm */
extern WORD __far __pascal UNSETIRQ(void);

extern WORD __far __pascal DosRead(WORD hf, void __far *buf, WORD len, WORD __far *got);
extern WORD __far __pascal DosWrite(WORD hf, void __far *buf, WORD len, WORD __far *done);
extern WORD __far __pascal DosBeep(WORD freq, WORD ms);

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
    void __far *devHelp;
    char __far *args;
    BYTE    drive;
} RPINIT_IN;

typedef struct {
    RPHEADER h;
    BYTE    units;
    WORD    endCode;
    WORD    endData;
    void __far *bpb;
    WORD    status2;
} RPINIT_OUT;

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
#define CMD_OPEN          13
#define CMD_CLOSE         14
#define CMD_IOCTL         16

#define ST_DONE           0x0100
#define ST_ERROR          0x8000
#define ERR_BAD_COMMAND   0x0003
#define ERR_GENERAL       0x000C

/* ---- state ---------------------------------------------------------------- */
void (__far *Device_Help)(void);        /* filled by INIT, used by irq.asm          */
struct ow32_ser16 ser16;                /* counted by the interrupt handler          */
static struct ow32_call cb;
static BYTE parmByte;

/* ---- boot messages (INIT only) -------------------------------------------- */
static int fVerbose, fQuiet, fWait, fBeep;
static char line[100];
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

static void emit(const char *text)
{
    int len, n, cut, i, k;
    const int prefix = sizeof(DRIVER_NAME ": ") - 1;

    if (fQuiet) return;
    len = slen(text);
    while (len > 0) {
        n = len;
        if (n > 79 - prefix) {
            cut = 79 - prefix;
            while (cut > 0 && text[cut] != ' ') cut--;
            n = cut ? cut : 79 - prefix;
        }
        k = 0;
        for (i = 0; i < prefix; i++) line[k++] = (DRIVER_NAME ": ")[i];
        for (i = 0; i < n; i++)      line[k++] = text[i];
        line[k++] = '\r';
        line[k++] = '\n';
        DosWrite(1, (void __far *)line, k, (WORD __far *)&done);
        text += n; len -= n;
        if (len > 0 && *text == ' ') { text++; len--; }
    }
}

static void parseArgs(const char __far *p)
{
    if (p == 0) return;
    while (*p == ' ' || *p == '\t') p++;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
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

    Device_Help = (void (__far *)(void))in->devHelp;
    parseArgs((const char __far *)in->args);
    if (fVerbose)
        emit("Version " VER_STRING " (built " __DATE__ ")");

    out->units   = 0;
    out->endCode = (WORD)&end_of_code;
    out->endData = (WORD)&end_of_data;
    out->h.status = ST_DONE;

    if (fWait && !fQuiet) {
        emit("Press any key to continue.");
        DosRead(0, (void __far *)&key, 1, (WORD __far *)&got);
    }
    if (fBeep)
        DosBeep(1000, 120);
}

/* ---- the port ---------------------------------------------------------------- */
static void closePort(void)
{
    if (ser16.armed) {
        CALL32(OP_CLOSE, (struct ow32_call __far *)&cb);    /* the chip first, then the interrupt */
        ser16.irqRc = UNSETIRQ();
        ser16.armed = 0;
    }
}

static WORD doIoctl(RPIOCTL __far *io)
{
    DWORD result = 0;

    if (io->category != SER_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case SER_OPEN:
        closePort();
        parmByte = (io->parm != 0 && io->parmLen >= 1) ? *(BYTE __far *)io->parm : 0;
        CALL32(OP_ISETUP, (struct ow32_call __far *)&cb);   /* the handler uses CALL32I */
        ser16.irqRc = SETIRQ();             /* the handler first: the chip may interrupt as soon as it is enabled */
        if (ser16.irqRc != 0)
            return ST_DONE | ST_ERROR | ERR_GENERAL;
        ser16.armed = 1;
        cb.a[0] = parmByte;
        result = CALL32(OP_OPEN, (struct ow32_call __far *)&cb);
        if (result != 0)
            closePort();
        break;
    case SER_CLOSE:
        closePort();
        break;
    case SER_SEND:
        if (!ser16.armed) return ST_DONE | ST_ERROR | ERR_GENERAL;
        cb.a[0] = OW32_FP(io->parm);
        cb.a[1] = io->parmLen;
        cb.a[2] = OW32_FP(io->data);
        if (io->dataLen < 4) return ST_DONE | ST_ERROR | ERR_GENERAL;
        result = CALL32(OP_SEND, (struct ow32_call __far *)&cb);
        break;
    case SER_RECEIVE:
        if (!ser16.armed) return ST_DONE | ST_ERROR | ERR_GENERAL;
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        cb.a[2] = OW32_FP(io->parm);
        if (io->parmLen < 4) return ST_DONE | ST_ERROR | ERR_GENERAL;
        result = CALL32(OP_RECEIVE, (struct ow32_call __far *)&cb);
        break;
    case SER_STATS:
        {
            void __far *p = &ser16;
            cb.a[0] = OW32_FP(io->data);
            cb.a[1] = io->dataLen;
            cb.a[2] = OW32_FP(p);
        }
        result = CALL32(OP_STATS, (struct ow32_call __far *)&cb);
        break;
    default:
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    }
    return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        initDriver((RPINIT_IN __far *)rp);
        break;
    case CMD_IOCTL:
        rp->status = doIoctl((RPIOCTL __far *)rp);
        break;
    case CMD_CLOSE:
        closePort();                        /* the last close releases the interrupt */
        rp->status = ST_DONE;
        break;
    case CMD_OPEN:
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
