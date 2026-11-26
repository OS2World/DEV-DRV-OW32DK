/*
 * ntf.h - the waiting and notification sample: shared by the 16-bit part (ntf16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * A timer handler is the event source.  Each event puts one numbered message (a ULONG) into a ring buffer owned by the
 * core.  A program gets the messages with DosRead, which waits for them, or is told through its own event semaphore
 * and then reads them.
 */
#ifndef OW32NTF_H_INCLUDED
#define OW32NTF_H_INCLUDED

#include "ow32dk.h"

#define RING_MESSAGES   256             /* a power of two */

/* core_dispatch (task time) */
#define OP_SETUP    1           /* one-time setup                                                       */
#define OP_FLUSH    2           /* drop what is queued; a0 = 16:16 of the 16-bit "consumed" counter      */
#define OP_TAKE     3           /* a0 = destination 16:16, a1 = most messages, a2 = "consumed" counter;
                                   returns the number of messages copied                                 */
#define OP_DROPPED  4           /* returns the messages lost because the ring was full                   */
/* core_interrupt (CALL32I from the timer handler) */
#define OP_PRODUCE  20          /* queue one message; returns the number of messages ever queued         */

/* a read waits in slices of this length: a wake-up that got lost costs at most one slice */
#define SLICE_MS        500UL
#define WAIT_FOREVER    0xFFFFFFFFUL
#define READ_EVENT      0x4E544652UL    /* the event id of ProcBlock and ProcRun                          */

/* results of PROCBLOCK */
#define BLOCK_WOKEN        0
#define BLOCK_TIMED_OUT    1
#define BLOCK_INTERRUPTED  2

/* the IOCtl interface of the device OW32NTF$ (generic IOCtl) */
#define NTF_CATEGORY    0xAA
#define NTF_START       0x01    /* parameter: USHORT period in timer ticks (1 to 1000)                   */
#define NTF_STOP        0x02
#define NTF_TIMEOUT     0x03    /* parameter: ULONG milliseconds a read waits; 0 none, FFFFFFFFh forever */
#define NTF_REGSEM      0x04    /* parameter: ULONG handle of a SHARED event semaphore                   */
#define NTF_UNREGSEM    0x05
#define NTF_STATS       0x06    /* data: struct ow32_ntfstats                                            */

/* counters, kept by the 16-bit part (all ULONG) */
struct ow32_ntfstats {
    unsigned long ticks;            /* timer ticks seen                                                  */
    unsigned long produced;         /* messages queued                                                   */
    unsigned long consumed;         /* messages taken                                                    */
    unsigned long dropped;          /* messages lost, ring full                                          */
    unsigned long waits;            /* ProcBlock calls of reads                                          */
    unsigned long wokenByRun;       /* ended by ProcRun                                                  */
    unsigned long sliceEnds;        /* ended by the slice running out                                    */
    unsigned long foundAfterSlice;  /* ... and then a message was there (a wake-up may have been lost)   */
    unsigned long timeouts;         /* reads that gave up after the time limit                           */
    unsigned long interrupted;      /* reads ended because the thread was signalled or killed            */
    unsigned long awakened;         /* sum of the counts ProcRun returned                                */
    unsigned long semOpens, semCloses, lastOpenRc;
    unsigned long armed, armRefused;    /* ArmCtxHook accepted, and refused (mostly: already armed)      */
    unsigned long hookRuns, posts, alreadyPosted, postErrors, lastPostRc;
    unsigned long hookSetupRc;      /* AllocateCtxHook at INIT: 0 = done                                 */
    unsigned long waitingNow, maxWaiting;   /* reads waiting in the driver at the same time             */
    unsigned long beaten;           /* reads that woke but found that another read had taken everything  */
};

#endif
