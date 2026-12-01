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
/* Only for drivers that link kit\down.asm: the core calls ow32_call16(op, arg), which runs this function of the
   driver in 16-bit code (SS != DS) and returns its result to the core.  Use it for kernel services that only have a
   16-bit interface (DevHelp). */
unsigned long __cdecl ow32_down(unsigned short op, unsigned long arg);
/* Only for drivers that link kit\intr.asm: from a 16-bit INTERRUPT-time handler into core_interrupt(op) on the
   core's private interrupt stack.  The handler saves all registers itself. */
extern unsigned long far pascal CALL32I(unsigned short op);
#else
/* 32-bit side: the function the thunk calls; every core provides it. */
unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall);

/* KEE services (imports; names with a leading underscore for C, see Makefile.wat). */
extern unsigned long KernCopyIn(void *pvKernel, const void *pvUser, unsigned long cb);
extern unsigned long KernCopyOut(void *pvUser, const void *pvKernel, unsigned long cb);
extern unsigned long KernSelToFlat(unsigned long addr16);
#define OW32_FLAT(x)  ((void *)KernSelToFlat(x))

/* Interrupt time (kit\intr.asm).  core_interrupt runs on one processor at a time (a lock guards the stack); do not
   use CALL32I while holding a spinlock that core_interrupt also takes: two processors could wait for each other.  The driver that uses CALL32I defines the stack once, with OW32_INTERRUPT_STACK in
   the core, and provides core_interrupt.  core_interrupt runs with interrupts disabled on that stack: it must be short,
   must not block, and must not call KernVMAlloc or a mutex; it may not use CALL32 or ow32_call16. */
#define OW32_ISTACK_BYTES 4096              /* keep equal to intr.asm */
#define OW32_INTERRUPT_STACK  unsigned char ow32_istack[OW32_ISTACK_BYTES]; \
    volatile unsigned long ow32_istack_lock; volatile unsigned long ow32_istack_waits; \
    volatile unsigned long ow32_istack_ss
/* The stack selector that CALL32I loads.  It cannot be Dos32FlatDS: while the system starts, that selector has
   privilege level 3 and loading it into SS traps.  The one the kernel gives a CALL32 call can be used.  So the core
   must run OW32_INTERRUPT_SETUP() inside core_dispatch (CALL32, task time) BEFORE the driver arms a timer or
   interrupt handler or otherwise uses CALL32I.  Until then CALL32I does nothing and returns 0. */
extern volatile unsigned long ow32_istack_ss;
unsigned long ow32_get_ss(void);
#pragma aux ow32_get_ss = "xor eax, eax" "mov ax, ss" value [eax] modify exact [eax];
#define OW32_INTERRUPT_SETUP()  ((void)(ow32_istack_ss = ow32_get_ss()))
extern volatile unsigned long ow32_istack_waits;        /* calls that found the stack taken by another processor */
unsigned long core_interrupt(unsigned long op);

/* From the core down into 16-bit code (kit\down.asm; the driver provides ow32_down).  Only while inside CALL32. */
extern unsigned long ow32_call16(unsigned long op, unsigned long arg);

/* ---- memory (KEE.60, KEE.61) --------------------------------------------- */
/* flags of KernVMAlloc, the VMDHA_* values of DevHlp VMAlloc */
#define OW32_VMA_FIXED    0x0002UL      /* resident, never swapped out            */
#define OW32_VMA_CONTIG   0x0008UL      /* physically contiguous                  */
#define OW32_VMA_PHYS     0x0010UL      /* map the physical address given in *physaddr (device memory); free it
                                           with KernVMFree                                                  */
/* Both return 0 on success.  physaddr receives the physical address of a contiguous block.  May block: call from
   task time only. */
extern unsigned long KernVMAlloc(unsigned long size, unsigned long flags, void **linaddr, void **physaddr,
                                 short *sel);
extern unsigned long KernVMFree(void *linaddr);

/* ---- locks (KEE.10 to KEE.13 spinlocks, KEE.20 to KEE.26 mutexes) -------- */
/* Allocate a lock once, before using it (not at INIT time: that runs in ring 3).  The kernel's "free" functions for
   locks do nothing on this kernel family, so the kit does not offer them. */
typedef unsigned long ow32_spinlock;
typedef struct { unsigned long m[2]; } ow32_mutex;

extern unsigned long KernAllocSpinLock(ow32_spinlock *sl);
extern void KernAcquireSpinLock(ow32_spinlock *sl);     /* hold it only briefly; never block while holding it */
extern void KernReleaseSpinLock(ow32_spinlock *sl);

extern unsigned long KernAllocMutexLock(ow32_mutex *ml);
extern void KernRequestExclusiveMutex(ow32_mutex *ml);  /* may block: task time only */
extern void KernReleaseExclusiveMutex(ow32_mutex *ml);
#endif

#endif
