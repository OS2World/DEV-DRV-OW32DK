/*
 * cli16.c - the 16-bit part of OW32IDCC.SYS, the client of the IDC sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Two ways to the provider: straight from this 16-bit code, or from the client's 32-bit core, which first goes down
 * into 16-bit code (kit\down.asm).  In the second way the provider's own CALL32 runs nested inside the client's.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "idc.h"
#include "ow32dk.h"
#include "drvinit.h"
#include "client.h"

extern WORD __far __pascal ATTACHDD(WORD nameOffset);  /* clidc.asm */
extern WORD __far __pascal CALLIDC(void __far *request);

unsigned short idcTable[6];             /* filled by AttachDD, used by clidc.asm */
static int attached;
static char providerName[] = IDC_PROVIDER_NAME;
static char noSuchName[]   = "NOSUCH$ ";

static struct ow32_call cb;
static struct idc_request rq;           /* the request handed to the provider (in our data segment)  */
static unsigned char bytes[CLI_MAX_BYTES];
static struct cli_out result;

static unsigned short attach(void)
{
    if (!attached && ATTACHDD((WORD)providerName) == 0)
        attached = 1;
    return attached ? 0 : 1;
}

/* one IDC call with the request filled in rq; returns the provider's AX, result in rq.result */
static unsigned short ask(unsigned short op, unsigned long arg, unsigned short len)
{
    void __far *r = &rq;
    void __far *b = bytes;

    rq.op = op;
    rq.arg = arg;
    rq.len = len;
    rq.buffer = OW32_FP(b);
    rq.result = 0;
    return CALLIDC(r);
}

/* called by the client's 32-bit core through ow32_call16 */
unsigned long __cdecl ow32_down(unsigned short op, unsigned long arg)
{
    switch (op) {
    case DOWN_PING:  return ask(IDC_PING, arg, 0) ? 0xFFFFFFFFUL : rq.result;
    case DOWN_SUM:   return ask(IDC_SUM, 0, (unsigned short)arg) ? 0xFFFFFFFFUL : rq.result;
    case DOWN_CALLS: return ask(IDC_CALLS, 0, 0) ? 0xFFFFFFFFUL : rq.result;
    }
    return 0xFFFFFFFFUL;
}

static WORD doIoctl(RPIOCTL __far *io)
{
    const unsigned char __far *in = (const unsigned char __far *)io->parm;
    unsigned char __far *out = (unsigned char __far *)io->data;
    unsigned long arg;
    unsigned short len, i, bad = 0;

    if (io->category != CLI_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;

    if (io->function == CLI_ATTACH_BAD) {
        if (io->dataLen < 4) return ST_DONE | ST_ERROR | ERR_GENERAL;
        {
            static unsigned short saved[6];
            for (i = 0; i < 6; i++) saved[i] = idcTable[i];     /* keep a good table */
            arg = ATTACHDD((WORD)noSuchName);
            for (i = 0; i < 6; i++) idcTable[i] = saved[i];
        }
        *(unsigned long __far *)io->data = arg;
        return ST_DONE;
    }

    if (io->function != CLI_DIRECT && io->function != CLI_NESTED)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    if (io->parmLen < 4 || io->dataLen < sizeof result)
        return ST_DONE | ST_ERROR | ERR_GENERAL;
    len = io->parmLen - 4;
    if (len > CLI_MAX_BYTES) len = CLI_MAX_BYTES;
    arg = *(const unsigned long __far *)in;
    for (i = 0; i < len; i++) bytes[i] = in[4 + i];

    result.attachRc = attach();
    result.callRc = result.ping = result.sum = result.providerCalls = 0;
    if (result.attachRc == 0) {
        if (io->function == CLI_DIRECT) {
            bad |= ask(IDC_PING, arg, 0);   result.ping = rq.result;
            bad |= ask(IDC_SUM, 0, len);    result.sum = rq.result;
            bad |= ask(IDC_CALLS, 0, 0);    result.providerCalls = rq.result;
            result.callRc = bad;
        } else {
            void __far *r = &result;
            cb.a[0] = arg;
            cb.a[1] = len;
            cb.a[2] = OW32_FP(r);
            if (CALL32(OP_NESTED, (struct ow32_call __far *)&cb) != 0)
                result.callRc = 1;
        }
    }
    for (i = 0; i < sizeof result; i++) out[i] = ((const unsigned char *)&result)[i];
    return ST_DONE;
}

/* strategy routine, called from clhdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        drvInit((RPINIT_IN __far *)rp, "OW32IDCC");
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
