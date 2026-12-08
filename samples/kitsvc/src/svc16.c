/*
 * svc16.c - the 16-bit part of OW32SVC.SYS, the kit services sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * DEVICE=OW32SVC.SYS [/F:full path of a file] [/V] [/Q] [/W] [/AA]
 * INIT reads the first 1024 bytes of the file (ow32file.h).  A test program (svctest) then asks for what the core
 * sees of it, and starts and stops the kit timer.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "svc.h"
#include "drvinit.h"
#include "ow32file.h"
#include "ow32timer.h"

static struct ow32_call cb;
static char fileBuf[SVC_FILEMAX];
static char filePath[128];
static WORD fileBytes, fileRc = 0xFFFF;     /* 0FFFFh: no /F: given */
static char probe[16];                      /* for the flat to 16:16 test */

/* Copy the path of /F: out of the DEVICE= line. */
static void findPath(const char __far *p)
{
    int i = 0;

    if (p == 0) return;
    for (; *p && *p != '\r' && *p != '\n'; p++) {
        if ((p[0] == '/' || p[0] == '-') && upc(p[1]) == 'F' && p[2] == ':') {
            for (p += 3; *p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && i < sizeof filePath - 1; p++)
                filePath[i++] = *p;
            filePath[i] = 0;
            return;
        }
    }
}

/* Ask the core for the 16:16 address of a mark it writes, then look at the mark through that address. */
static WORD check16(void)
{
    char __far *want = (char __far *)probe + 4;
    char __far *got;
    void __far *area = (void __far *)probe;

    cb.a[0] = OW32_FP(area);
    if (CALL32(OP_PROBE, (struct ow32_call __far *)&cb)) return 0;
    got = *(char __far * __far *)(char __far *)probe;
    return got == want && got[0] == 'o' && got[1] == 'w' && got[2] == '3' && got[3] == '2' && got[4] == 0;
}

static WORD info(RPIOCTL __far *io)
{
    void __far *buf = (void __far *)fileBuf;
    WORD ok = check16();

    cb.a[0] = OW32_FP(io->data);
    cb.a[1] = io->dataLen;
    cb.a[2] = OW32_FP(buf);
    cb.a[3] = fileBytes;
    cb.a[4] = fileRc;
    cb.a[5] = ok;
    return CALL32(OP_INFO, (struct ow32_call __far *)&cb) == 0 ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
}

static WORD startTimer(WORD every)
{
    if (CALL32(OP_ISETUP, (struct ow32_call __far *)&cb))       /* before the handler can use CALL32I */
        return ST_DONE | ST_ERROR | ERR_GENERAL;
    return OW32TIMERSTART(OP_TICK, every) == 0 ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
}

static WORD doIoctl(RPIOCTL __far *io)
{
    if (io->category != SVC_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case SVC_INFO:   return info(io);
    case SVC_START1: return startTimer(1);
    case SVC_START8: return startTimer(8);
    case SVC_STOP:   return OW32TIMERSTOP() == 0 ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
    }
    return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        findPath((const char __far *)((RPINIT_IN __far *)rp)->args);
        if (filePath[0])
            fileRc = ow32_read_file((const char __far *)filePath, (char __far *)fileBuf, SVC_FILEMAX,
                                    (unsigned short __far *)&fileBytes);
        drvInit((RPINIT_IN __far *)rp, "OW32SVC");
        break;
    case CMD_IOCTL:
        rp->status = doIoctl((RPIOCTL __far *)rp);
        break;
    case CMD_OPEN:
    case CMD_CLOSE:
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
