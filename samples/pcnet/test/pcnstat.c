/* pcnstat.c - show the counters of OW32PCN.SYS.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE. */
#define INCL_DOS
#include <os2.h>
#include <stdio.h>
#include <string.h>
#include "../src/pcn.h"

int main(void)
{
    static struct pcn_status s;
    HFILE h;
    ULONG action, plen = sizeof(ULONG), dlen = sizeof s, parm = 0;
    APIRET rc;
    const struct pcn_stats16 *a = &s.s16;
    const struct pcn_stats32 *b = &s.s32;

    rc = DosOpen((PCSZ)"\\DEV\\OW32PCN$", &h, &action, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    if (rc) {
        printf("OW32PCN$ is not there (DosOpen rc=%lu)\n", rc);
        return 1;
    }
    rc = DosDevIOCtl(h, PCN_CATEGORY, PCN_GETSTATUS, &parm, sizeof parm, &plen, &s, sizeof s, &dlen);
    DosClose(h);
    if (rc || s.size != sizeof s) {
        printf("status request failed: rc=%lu, size %lu (expected %lu)\n", rc, s.size, (unsigned long)sizeof s);
        return 1;
    }
    printf("bound %lu | packet filter %lu | requests %lu (last %lu) | timer ticks %lu | errors %lu\n",
           a->bound, a->filter, a->requests, a->lastRequest, a->ticks, a->errors);
    printf("transmit: calls %lu, refused %lu, with immediate data %lu, GDT blocks %lu, physical blocks %lu\n",
           a->transmits, a->txErrors, a->txImmediate, a->txGdtBlocks, a->txPhysBlocks);
    printf("receive:  indications %lu (from the interrupt %lu, from the timer %lu), refused %lu, left off %lu, busy %lu\n",
           a->indications, a->frameFromIrq, a->frameFromTimer, a->indRefused, a->indLeftOff, a->drainBusy);
    printf("          TransferData %lu (GDT %lu, physical %lu)\n", a->transfers, a->tdGdtBlocks, a->tdPhysBlocks);
    printf("interrupt line: registered %lu, the card's interrupts taken by the handler %lu\n",
           a->irqRegistered, a->irqMine);
    printf("card tx:  frames %lu (longest %lu), ring full %lu, done %lu, errors %lu\n",
           b->txFrames, b->longest, b->txFull, b->txDone, b->txErrors);
    printf("card rx:  frames %lu, bad %lu\n", b->rxFrames, b->rxErrors);
    printf("card int: %lu (transmit %lu, receive %lu, error flags %lu, missed %lu), last CSR0 %04lX\n",
           b->interrupts, b->intTint, b->intRint, b->intOther, b->intMiss, b->lastCsr0);
    return 0;
}
