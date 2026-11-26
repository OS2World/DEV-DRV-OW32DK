/*
 * pdd.h - definitions shared by the 16-bit part (pdd16.c) and the 32-bit core (core32.c) of the sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef OW32PDD_H_INCLUDED
#define OW32PDD_H_INCLUDED

#include "ow32dk.h"

/* operations of core_dispatch */
#define OP_READ      1      /* a0 = destination 16:16, a1 = bytes wanted             -> bytes returned     */
#define OP_WRITE     2      /* a0 = source 16:16, a1 = bytes, a2 = stats 16:16       -> bytes taken        */
#define OP_GETINFO   3      /* a0 = user data 16:16, a1 = data length, a2 = stats    -> 0 or error code    */
#define OP_UPPER     4      /* a0 = parameter 16:16, a1 = parameter length, a2 = data 16:16, a3 = length   */

/* operations of ow32_down (16-bit code called from the core) */
#define DOWN_ECHO       1      /* returns arg + 1                                        */
#define DOWN_VIRTTOLIN  2      /* DevHlp VirtToLin of the 16:16 address in arg           */

/* interrupt-time operation (core_interrupt), used by timer.asm */
#define OP_TICK        20
/* operation of core_dispatch for the timer statistics */
#define OP_TIMERSTATS  5      /* a0 = user data 16:16, a1 = length, a2 = struct ow32_timer16 16:16 */

/* the timer state kept in the 16-bit data segment */
struct ow32_timer16 {
    unsigned long ticks16;          /* ticks counted by the 16-bit handler            */
    unsigned long mode;             /* 0 off, 1 16-bit only, 2 also the 32-bit core   */
    unsigned long armRc;            /* result of the last SetTimer or ResetTimer      */
};

/* data returned by OW32_TIMERSTATS */
struct ow32_timerinfo {
    struct ow32_timer16 t16;
    unsigned long ticks32;          /* calls of core_interrupt                        */
    unsigned long onOwnStack;       /* calls that ran on the private interrupt stack  */
    unsigned long irqsOn;           /* calls that found interrupts enabled (must be 0)*/
    unsigned long sum;              /* a running value updated by core_interrupt      */
};

/* operations of core_dispatch for the hardware requests (read only) */
#define OP_PCISCAN     6      /* a0 = user data 16:16, a1 = length                                  */
#define OP_MMIO        7      /* a0 = user data 16:16, a1 = length, a2 = which (OW32_MMIO_*)       */

#define OW32_PCI_MAX   32
struct ow32_pcidev {
    unsigned long bus, dev, fn;
    unsigned long id;           /* device id (high word), vendor id (low word)                      */
    unsigned long classRev;     /* class, subclass, programming interface, revision                 */
    unsigned long bar[6];
    unsigned long irq;          /* interrupt pin (bits 8..15) and line (bits 0..7)                  */
};
struct ow32_pciinfo {
    unsigned long count;
    struct ow32_pcidev d[OW32_PCI_MAX];
};
#define OW32_MMIO_AHCI  1       /* SATA AHCI controller (class 010601), registers at BAR5           */
#define OW32_MMIO_XHCI  2       /* USB xHCI controller (class 0C0330), registers at BAR0            */
struct ow32_mmioinfo {
    unsigned long found;        /* 1 if such a controller exists                                     */
    unsigned long bus, dev, fn;
    unsigned long phys;         /* physical address of its registers                                */
    unsigned long mapRc;        /* result of KernVMAlloc                                            */
    unsigned long reg[4];       /* registers at offsets 0x00, 0x04, 0x0C and 0x10 (read only)       */
};

/* the IOCtl interface of the device (generic IOCtl) */
#define OW32_CATEGORY    0xA6
#define OW32_GETINFO     0x01
#define OW32_UPPER       0x02
#define OW32_TIMER_16    0x03       /* arm the timer handler, 16-bit counting only */
#define OW32_TIMER_32    0x04       /* arm it, calling the 32-bit core too         */
#define OW32_TIMER_STOP  0x05
#define OW32_TIMERSTATS  0x06
#define OW32_PCISCAN     0x07
#define OW32_MMIO_A      0x08       /* AHCI registers */
#define OW32_MMIO_X      0x09       /* xHCI registers */

/* counters kept in the 16-bit data segment and updated by the core */
struct ow32_stats {
    unsigned long writes;           /* write requests                */
    unsigned long bytesWritten;
    unsigned long checksum;         /* sum of all bytes written      */
    unsigned long ioctls;
};

/* data returned by OW32_GETINFO */
struct ow32_info {
    unsigned long signature;        /* OW32_SIGNATURE                              */
    unsigned long pointerSize;      /* 4: the answer comes from 32-bit code        */
    struct ow32_stats stats;
    /* writable global variables of the 32-bit core */
    unsigned long coreCalls;        /* a zeroed global: calls of core_dispatch since the driver loaded  */
    unsigned long coreSeed;         /* an initialized global: OW32_SEED + the number of GETINFO calls    */
    unsigned long coreFill;         /* 1 if a large zeroed global array kept the pattern written to it   */
    /* kernel memory and locks, set up by the first request */
    unsigned long setupRc;          /* 0, or the first error of the allocations                          */
    unsigned long lockedCalls;      /* calls counted under a spinlock (equals coreCalls)                  */
    unsigned long heapKB;           /* size of the allocated block in KB                                  */
    unsigned long heapOk;           /* 1 if the block kept its pattern (checked while holding a mutex)    */
    /* calls from the core down into 16-bit code */
    unsigned long downEcho;         /* result of DOWN_ECHO with 0x12345678: 0x12345679                    */
    unsigned long linDevHlp;        /* linear address of the counters, from DevHlp VirtToLin (16-bit)     */
    unsigned long linKee;           /* the same address from KernSelToFlat (32-bit)                       */
    unsigned long downCalls;        /* calls down made so far                                             */
};
#define OW32_SEED        0x5EED0000UL
#define OW32_SIGNATURE   0x3233574FUL       /* "OW32" */

#endif
