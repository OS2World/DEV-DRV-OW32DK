/*
 * prov16.c - the 16-bit part of OW32IDCP.SYS, the provider of the IDC sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * The message and parameter code follows init.c of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "idc.h"
#include "ow32dk.h"
#include "drvinit.h"

#define OP_SERVE    1       /* core: a0 = 16:16 request */

static struct ow32_call cb;

/* called by the IDC entry (prov.asm) with the caller's request; runs on the caller's thread in ring 0 */
unsigned short __cdecl idc_dispatch(struct idc_request __far *rq)
{
    cb.a[0] = OW32_FP(rq);
    return (unsigned short)CALL32(OP_SERVE, (struct ow32_call __far *)&cb);
}

/* strategy routine, called from prov.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        drvInit((RPINIT_IN __far *)rp, "OW32IDCP");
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
