/*
 * pcore32.c - the 32-bit core of the IDC provider: serves requests of other drivers.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "idc.h"
#include "ow32dk.h"

#define OP_SERVE    1

static unsigned long served;            /* the provider's own global */

unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    struct idc_request *rq;
    const unsigned char *p;
    unsigned long i, sum;

    if (op != OP_SERVE) return 1;
    rq = (struct idc_request *)OW32_FLAT(c->a[0]);     /* in the caller's data segment */
    served++;
    switch (rq->op) {
    case IDC_PING:
        rq->result = rq->arg + 1;
        return 0;
    case IDC_SUM:
        p = (const unsigned char *)OW32_FLAT(rq->buffer);
        for (i = 0, sum = 0; i < rq->len; i++)
            sum += p[i];
        rq->result = sum;
        return 0;
    case IDC_CALLS:
        rq->result = served;
        return 0;
    }
    return 1;
}
