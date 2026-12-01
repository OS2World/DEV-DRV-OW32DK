/* nicstat.c - show the counters of OW32NIC.SYS.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE. */
#define INCL_DOS
#include <os2.h>
#include <stdio.h>
#include <string.h>
#include "../src/nic.h"

int main(void)
{
    static struct nic_status s;
    HFILE h;
    ULONG action, plen = sizeof(ULONG), dlen = sizeof s, parm = 0;
    APIRET rc;
    const struct nic_stats16 *a = &s.s16;
    const struct nic_stats32 *b = &s.s32;

    rc = DosOpen((PCSZ)"\\DEV\\OW32NIC$", &h, &action, 0, 0, OPEN_ACTION_OPEN_IF_EXISTS,
                 OPEN_SHARE_DENYNONE | OPEN_ACCESS_READWRITE, NULL);
    if (rc) {
        printf("OW32NIC$ is not there (DosOpen rc=%lu)\n", rc);
        return 1;
    }
    rc = DosDevIOCtl(h, NIC_CATEGORY, NIC_GETSTATUS, &parm, sizeof parm, &plen, &s, sizeof s, &dlen);
    DosClose(h);
    if (rc || s.size != sizeof s) {
        printf("status request failed: rc=%lu, size %lu (expected %lu)\n", rc, s.size, (unsigned long)sizeof s);
        return 1;
    }
    printf("bound %lu | packet filter %lu | requests %lu (last %lu) | timer ticks %lu | errors %lu\n",
           a->bound, a->filter, a->requests, a->lastRequest, a->ticks, a->errors);
    printf("transmit: calls %lu, refused %lu, with immediate data %lu, GDT blocks %lu, physical blocks %lu\n",
           a->transmits, a->txErrors, a->txImmediate, a->txGdtBlocks, a->txPhysBlocks);
    printf("receive:  indications %lu, refused %lu, left off %lu, TransferData %lu (GDT %lu, physical %lu)\n",
           a->indications, a->indRefused, a->indLeftOff, a->transfers, a->tdGdtBlocks, a->tdPhysBlocks);
    printf("wire:     frames %lu (longest %lu), ARP answered %lu, echo answered %lu, ignored %lu\n",
           b->frames, b->longest, b->arpRequests, b->echoRequests, b->ignored);
    printf("          answers dropped %lu, delivered %lu\n", b->dropped, b->delivered);
    return 0;
}
