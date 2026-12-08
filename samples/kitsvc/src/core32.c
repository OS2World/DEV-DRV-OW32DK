/*
 * core32.c - the 32-bit core of the kit services sample: ow32rt, ow32seg and the kit timer.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "svc.h"
#include "ow32rt.h"
#include "ow32seg.h"

OW32_INTERRUPT_STACK;
static volatile unsigned long ticks;
static struct svc_info info;            /* the IOCtls of one driver come one at a time */
static unsigned long outside;           /* a variable of the core: not in the 16-bit data segment */

unsigned long core_interrupt(unsigned long op)
{
    if (op != OP_TICK) return 0;
    ticks++;
    return 1;
}

/* Write a mark into the 16-bit data segment and store, in its first four bytes, the 16:16 address of the mark. */
static unsigned long Probe(struct ow32_call *c)
{
    struct ow32_dseg d;
    unsigned char *area = (unsigned char *)OW32_FLAT(c->a[0]);
    unsigned long back;

    ow32_dseg_init(&d, c->a[0]);
    ow32_memcpy(area + 4, "ow32", 5);
    back = ow32_to16(&d, area + 4, 5);
    *(unsigned long *)area = back;
    info.to16Inside = back;
    info.to16Outside = ow32_to16(&d, &outside, 4);
    info.to16Past = ow32_to16(&d, (const void *)(d.base + 0xFFFFUL), 2);
    return 0;
}

static unsigned long Info(struct ow32_call *c)
{
    const unsigned char *file = (const unsigned char *)OW32_FLAT(c->a[2]);
    unsigned long n = c->a[3], i, sum = 0;
    char first[32];

    for (i = 0; i < n; i++) sum += file[i];
    ow32_memset(first, 0, sizeof first);
    for (i = 0; i < n && i < sizeof first - 1 && file[i] != '\r' && file[i] != '\n'; i++) first[i] = (char)file[i];

    info.fileRc = c->a[4];
    info.fileBytes = n;
    info.fileSum = sum;
    info.ticks = ticks;
    info.check16 = c->a[5];
    ow32_snprintf(info.text, sizeof info.text, "file rc=%lu, %lu bytes, sum %08lX, first line \"%.31s\", %u ticks",
                  info.fileRc, n, sum, first, (unsigned)ticks);
    if (c->a[1] < sizeof info) return 1;
    return KernCopyOut(OW32_FLAT(c->a[0]), &info, sizeof info) ? 2 : 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *c)
{
    switch (op) {
    case OP_PROBE:  return Probe(c);
    case OP_INFO:   return Info(c);
    case OP_ISETUP: OW32_INTERRUPT_SETUP(); return 0;
    }
    return 0xFFFFFFFFUL;
}
