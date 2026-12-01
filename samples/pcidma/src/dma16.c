/*
 * dma16.c - the 16-bit part of OW32DMA.SYS, the PCI and DMA sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Nothing touches the card at startup: only the requests of a program do.  A DMA test lets the card use the bus
 * for a moment, which only a program that asks for it causes.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "dma.h"
#include "drvinit.h"

static struct ow32_call cb;

extern WORD __far __pascal SETIRQ(void);        /* irq.asm; they use dmaIrq */
extern WORD __far __pascal UNSETIRQ(void);
WORD dmaIrq;                                    /* the interrupt line the handler is registered for */
static WORD irqRegistered;

/* Step 3.  Order matters: the core first saves the stack selector for interrupt time (OP_IRQPREP, task time), only
   then the handler is registered, and only then does the test let the card interrupt. */
static WORD irqTest(RPIOCTL __far *io)
{
    unsigned long line, irqUse = 0, irqRc = 0xFFFFUL;

    line = CALL32(OP_IRQPREP, (struct ow32_call __far *)&cb);
    if (line != 0xFFFFFFFFUL) {
        if (irqRegistered && dmaIrq != (WORD)line) {
            UNSETIRQ();
            irqRegistered = 0;
        }
        dmaIrq = (WORD)line;
        irqRc = 0;
        if (!irqRegistered) {
            irqRc = SETIRQ();
            irqRegistered = (irqRc == 0);
        }
        irqUse = irqRegistered;
    }
    cb.a[0] = OW32_FP(io->data);
    cb.a[1] = io->dataLen;
    cb.a[2] = irqUse;                           /* the core falls back to polling if there is no handler */
    cb.a[3] = irqRc;
    return CALL32(OP_DMATEST, (struct ow32_call __far *)&cb) == 0 ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
}

static WORD doIoctl(RPIOCTL __far *io)
{
    if (io->category != DMA_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case DMA_PROBE:
    case DMA_TEST:
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        cb.a[2] = cb.a[3] = 0;
        return CALL32(io->function == DMA_PROBE ? OP_PROBE : OP_DMATEST, (struct ow32_call __far *)&cb) == 0 ?
               ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
    case DMA_TEST_IRQ:
        return irqTest(io);
    }
    return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        drvInit((RPINIT_IN __far *)rp, "OW32DMA");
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
