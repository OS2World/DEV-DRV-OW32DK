/*
 * pdd16.c - the 16-bit part of OW32PDD.SYS, a sample character device driver with a 32-bit core (OW32DK).
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * The message and parameter code follows init.c of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 *
 * The kernel calls a device driver through its 16-bit strategy routine with a request packet.  This file takes the
 * request apart, packs its arguments into one record and calls the 32-bit core (core32.c) through CALL32.
 *
 * INIT runs at ring 3: it only reads the DEVICE= line, prints the messages and stays 16-bit.  The core must never be
 * entered from it.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "pdd.h"
#include "version.h"

typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;

/* ---- symbols of the assembler files -------------------------------------- */
extern BYTE end_of_code;                /* last byte of the resident code (tail.asm) */
extern BYTE end_of_data;                /* last byte of the resident data            */
extern WORD __far __pascal PHYSTOVIRT(DWORD phys, WORD cb, void __far * __far *pvirt);
extern DWORD __far __pascal VIRTTOLIN(WORD sel, DWORD off);
extern WORD __far __pascal SETTIMER(void);
extern WORD __far __pascal RESETTIMER(void);
extern WORD __far __pascal PROCBLOCK(DWORD event, DWORD ms);

/* ---- DOS calls used at INIT time (imports) ------------------------------- */
extern WORD __far __pascal DosRead(WORD hf, void __far *buf, WORD len, WORD __far *got);
extern WORD __far __pascal DosWrite(WORD hf, void __far *buf, WORD len, WORD __far *done);
extern WORD __far __pascal DosBeep(WORD freq, WORD ms);

/* ---- request packets (OS/2 physical device driver interface) ------------- */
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
    BYTE    drive;
} RPINIT_IN;

typedef struct {
    RPHEADER h;
    BYTE    units;
    WORD    endCode;                    /* out: end of resident code                */
    WORD    endData;                    /* out: end of resident data                */
    void __far *bpb;
    WORD    status2;
} RPINIT_OUT;

typedef struct {
    RPHEADER h;
    BYTE    media;
    DWORD   address;                    /* PHYSICAL address of the caller's buffer  */
    WORD    count;                      /* in: bytes wanted, out: bytes done        */
    DWORD   start;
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
#define CMD_READ          4
#define CMD_INPUT_FLUSH   7
#define CMD_WRITE         8
#define CMD_WRITE_VERIFY  9
#define CMD_OUTPUT_FLUSH  11
#define CMD_OPEN          13
#define CMD_CLOSE         14
#define CMD_IOCTL         16

#define ST_DONE           0x0100
#define ST_ERROR          0x8000
#define ERR_BAD_COMMAND   0x0003
#define ERR_GENERAL       0x000C

/* ---- state ---------------------------------------------------------------- */
void (__far *Device_Help)(void);        /* filled by INIT, used by devhlp.asm       */
static struct ow32_call cb;             /* shared: CALL32 copies it on entry to the core */
static unsigned short interruptReady;   /* OW32_INTERRUPT_SETUP done for the SMP probe   */
static struct ow32_stats stats;
unsigned long tick16;                   /* counted by the timer handler (timer.asm) */
unsigned short timerMode;               /* 0 off, 1 or 2 (timer.asm reads it)       */
static struct ow32_timer16 timer16;     /* copy handed to the core for the statistics */

static WORD timerCommand(WORD mode)     /* arm (1, 2) or disarm (0) the timer handler */
{
    WORD rc = 0;

    if (mode == 0) {
        if (timerMode != 0) { rc = RESETTIMER(); timerMode = 0; }
    } else if (timerMode == 0) {
        CALL32(OP_ISETUP, (struct ow32_call __far *)&cb);   /* before the handler can use CALL32I */
        timerMode = mode;
        rc = SETTIMER();
        if (rc) timerMode = 0;
    } else {
        timerMode = mode;
    }
    timer16.armRc = rc;
    return rc;
}
static void __far *virt;                /* result of PhysToVirt                     */

/* ---- waits, for the tests with several processors ------------------------- */
static struct ow32_blockstats blk;
static DWORD waitSeq;                   /* a new event id for every wait             */
static DWORD argSeq;                    /* a new number for every OW32_SMP_ARGS call */

static WORD waitMs(DWORD ms)
{
    return PROCBLOCK(0x4F570000UL + (++waitSeq & 0xFFFFUL), ms);
}

/* Wait in 16-bit code and see whether another request came in meanwhile. */
static void waitProbe(void)
{
    DWORD mine;
    WORD rc;

    blk.calls++;
    mine = blk.calls;
    blk.inside++;
    if (blk.inside > blk.maxInside) blk.maxInside = blk.inside;
    rc = waitMs(5);
    if (blk.calls != mine) blk.entered++;
    if (rc == WAIT_TIMED_OUT_RC) blk.timedOut++;
    else blk.otherReturn++;
    blk.inside--;
}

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

/* Print one message: "OW32PDD: text", wrapped at 79 columns, the prefix on every line. */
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

/* ---- run-time requests ------------------------------------------------------ */
static WORD doReadWrite(RPRW __far *rw, WORD op)
{
    DWORD result;
    WORD  n = rw->count;

    if (n == 0) return ST_DONE;
    /* The mapping PhysToVirt gives is temporary: nothing may wait between it and its use.  So the core does its
       one-time setup, which allocates memory, in a call of its own first. */
    CALL32(OP_SETUP, (struct ow32_call __far *)&cb);
    if (PHYSTOVIRT(rw->address, n, (void __far * __far *)&virt) != 0) {
        rw->count = 0;
        return ST_DONE | ST_ERROR | ERR_GENERAL;
    }
    cb.a[0] = OW32_FP(virt);
    cb.a[1] = n;
    {
        void __far *ps = &stats;
        cb.a[2] = OW32_FP(ps);
    }
    result = CALL32(op, (struct ow32_call __far *)&cb);
    rw->count = (WORD)result;
    return ST_DONE;
}

static WORD doIoctl(RPIOCTL __far *io)
{
    void __far *ps = &stats;
    DWORD result;

    if (io->category != OW32_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case OW32_GETINFO:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        cb.a[2] = OW32_FP(ps);
        result = CALL32(OP_GETINFO, (struct ow32_call __far *)&cb);
        break;
    case OW32_UPPER:
        cb.a[0] = OW32_FP(io->parm);
        cb.a[1] = io->parmLen;
        cb.a[2] = OW32_FP(io->data);
        cb.a[3] = io->dataLen;
        result = CALL32(OP_UPPER, (struct ow32_call __far *)&cb);
        break;
    case OW32_TIMER_16:
    case OW32_TIMER_32:
    case OW32_TIMER_STOP:
        result = timerCommand(io->function == OW32_TIMER_STOP ? 0 : io->function == OW32_TIMER_16 ? 1 : 2);
        return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_TIMERSTATS:
        timer16.ticks16 = tick16;
        timer16.mode = timerMode;
        {
            void __far *pt = &timer16;
            cb.a[0] = OW32_FP(io->data);
            cb.a[1] = io->dataLen;
            cb.a[2] = OW32_FP(pt);
        }
        result = CALL32(OP_TIMERSTATS, (struct ow32_call __far *)&cb);
        return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_PCISCAN:
    case OW32_MMIO_A:
    case OW32_MMIO_X:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        cb.a[2] = io->function == OW32_MMIO_A ? OW32_MMIO_AHCI : OW32_MMIO_XHCI;
        result = CALL32(io->function == OW32_PCISCAN ? OP_PCISCAN : OP_MMIO, (struct ow32_call __far *)&cb);
        break;
    case OW32_SMP_PLAIN:                /* the probes: nothing is written to the shared record */
    case OW32_SMP_SPIN:
    case OW32_SMP_MUTEX:
    case OW32_SMP_RESET:
        if (io->function == OW32_SMP_RESET) {
            blk.calls = blk.inside = blk.maxInside = blk.entered = blk.timedOut = blk.otherReturn = 0;
        }
        result = CALL32(io->function - OW32_SMP_PLAIN + OP_SMP_PLAIN, (struct ow32_call __far *)&cb);
        return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_SMP_WAIT:
        waitProbe();
        return ST_DONE;
    case OW32_SMP_BSTATS: {
        unsigned char __far *to = (unsigned char __far *)io->data;
        WORD i;
        if (io->dataLen < sizeof blk) return ST_DONE | ST_ERROR | ERR_GENERAL;
        for (i = 0; i < sizeof blk; i++) to[i] = ((const unsigned char *)&blk)[i];
        return ST_DONE;
    }
    case OW32_SMP_ARGS:                 /* deliberately through the shared record: does it survive a wait? */
        cb.a[0] = ++argSeq;
        result = CALL32(OP_SMP_ARGS, (struct ow32_call __far *)&cb);
        return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_SMP_MWAIT:
        result = CALL32(OP_SMP_MUTEXWAIT, (struct ow32_call __far *)&cb);
        return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_SMP_ICALL:                /* competes with the timer handler on other processors */
        if (!interruptReady) {
            CALL32(OP_ISETUP, (struct ow32_call __far *)&cb);
            interruptReady = 1;
        }
        return CALL32I(OP_TASKTICK) == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
    case OW32_SMP_SSCHECK:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        result = CALL32(OP_SMP_SSCHECK, (struct ow32_call __far *)&cb);
        break;
    case OW32_SMP_ISTATS:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        result = CALL32(OP_SMP_ISTATS, (struct ow32_call __far *)&cb);
        break;
    case OW32_SMP_STATS:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        result = CALL32(OP_SMP_STATS, (struct ow32_call __far *)&cb);
        break;
    default:
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    }
    stats.ioctls++;
    return result == 0 ? ST_DONE : (ST_DONE | ST_ERROR | ERR_GENERAL);
}

/* Called by the 32-bit core through ow32_call16 (kit\down.asm): the services that need 16-bit code. */
unsigned long __cdecl ow32_down(unsigned short op, unsigned long arg)
{
    switch (op) {
    case DOWN_ECHO:                 /* proves the round trip alone */
        return arg + 1;
    case DOWN_VIRTTOLIN:            /* arg: a 16:16 address; DevHlp VirtToLin gives its linear address */
        return VIRTTOLIN((WORD)(arg >> 16), arg & 0xFFFFUL);
    case DOWN_WAIT:
        return waitMs(arg);
    }
    return 0;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        initDriver((RPINIT_IN __far *)rp);
        break;
    case CMD_READ:
        rp->status = doReadWrite((RPRW __far *)rp, OP_READ);
        break;
    case CMD_WRITE:
    case CMD_WRITE_VERIFY:
        rp->status = doReadWrite((RPRW __far *)rp, OP_WRITE);
        break;
    case CMD_IOCTL:
        rp->status = doIoctl((RPIOCTL __far *)rp);
        break;
    case CMD_OPEN:
    case CMD_CLOSE:
    case CMD_INPUT_FLUSH:
    case CMD_OUTPUT_FLUSH:
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
