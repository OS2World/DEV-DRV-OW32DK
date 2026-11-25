/*
 * ow32dk.h - OW32DK (Open Watcom 32-bit Driver Kit): the call between the 16-bit part and the 32-bit core.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef OW32DK_H_INCLUDED
#define OW32DK_H_INCLUDED

/* The arguments of one call.  Pointers are 16:16 values; the 32-bit core converts them (KernSelToFlat).
   The record must be in the driver's data segment (not on the stack). */
struct ow32_call {
    unsigned long a[8];
};

#ifndef __386__
/* 16-bit side (thunk.asm): enter the 32-bit core, return its 32-bit result.  Ring 0 only, never at INIT time. */
extern unsigned long far pascal CALL32(unsigned short op, void far *pcall);
/* A far pointer variable (or a far pointer field of a structure behind a far pointer) as one 16:16 value.
   The cast must be to a FAR pointer: a near one silently drops the segment of &(p) and reads through DS. */
#define OW32_FP(p)  (*(unsigned long __far *)&(p))
#else
/* 32-bit side: the function the thunk calls; every core provides it. */
unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall);

/* KEE services (imports; names with a leading underscore for C, see Makefile.wat). */
extern unsigned long KernCopyIn(void *pvKernel, const void *pvUser, unsigned long cb);
extern unsigned long KernCopyOut(void *pvUser, const void *pvKernel, unsigned long cb);
extern unsigned long KernSelToFlat(unsigned long addr16);
#define OW32_FLAT(x)  ((void *)KernSelToFlat(x))
#endif

#endif
