/*
 * ccore32.c - the 32-bit core of the IDC client: calls the provider through 16-bit code (ow32_call16).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "idc.h"
#include "ow32dk.h"
#include "client.h"

static unsigned long nestedRuns;        /* the client's own global, to show it survives the nested calls */

unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    struct cli_out *out;
    unsigned long arg, len, ping, sum, calls, before;

    if (op != OP_NESTED) return 1;
    arg = c->a[0];
    len = c->a[1];
    out = (struct cli_out *)OW32_FLAT(c->a[2]);
    before = ++nestedRuns;

    ping = ow32_call16(DOWN_PING, arg);     /* core -> 16-bit -> provider 16-bit -> provider core */
    sum = ow32_call16(DOWN_SUM, len);
    calls = ow32_call16(DOWN_CALLS, 0);

    /* the client's stack and globals must be untouched by the nested transitions */
    if (before != nestedRuns) return 1;
    out->ping = ping;
    out->sum = sum;
    out->providerCalls = calls;
    return (ping == 0xFFFFFFFFUL || sum == 0xFFFFFFFFUL || calls == 0xFFFFFFFFUL) ? 1 : 0;
}
