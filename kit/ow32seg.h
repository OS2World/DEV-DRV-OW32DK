/*
 * ow32seg.h - OW32DK: flat addresses back to 16:16, for buffers in the driver's 16-bit data segment (32-bit core).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * 16-bit interfaces (DevHelp, NDIS, USB, IDC) want a 16:16 address.  The core can compute one for anything that lies
 * in the driver's own data segment, because that segment is one piece of linear memory: take one 16:16 address the
 * 16-bit part passes down (any object in its data segment), keep its selector and the flat address of offset 0.
 *
 * This works for the 16-bit data segment only.  It does not work for the core's own variables (they are in another
 * object), for memory from KernVMAlloc, or for a program's buffers.
 */
#ifndef OW32SEG_H_INCLUDED
#define OW32SEG_H_INCLUDED

#include "ow32dk.h"

struct ow32_dseg {
    unsigned long sel16;        /* selector in the high word, offset 0    */
    unsigned long base;         /* the flat address of offset 0           */
};

/* any16: a 16:16 address of something in the driver's data segment (OW32_FP of a far pointer to it). */
static __inline void ow32_dseg_init(struct ow32_dseg *d, unsigned long any16)
{
    d->sel16 = any16 & 0xFFFF0000UL;
    d->base = KernSelToFlat(d->sel16);
}

/* The 16:16 address of cb bytes at p, or 0 if they are not all inside the data segment. */
static __inline unsigned long ow32_to16(const struct ow32_dseg *d, const void *p, unsigned long cb)
{
    unsigned long off = (unsigned long)p - d->base;

    if (off > 0xFFFFUL || cb > 0x10000UL - off) return 0;
    return d->sel16 | off;
}

#endif
