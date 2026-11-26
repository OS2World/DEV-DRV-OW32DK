/*
 * ntf16.c - the 16-bit part of OW32NTF.SYS, the waiting and notification sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Two ways for a program to be told that something happened:
 *   - DosRead waits inside the driver (DevHlp ProcBlock) until the timer handler wakes it (ProcRun);
 *   - the program gives the driver a shared event semaphore.  Posting a semaphore is not allowed at interrupt time, so
 *     the timer handler arms a context hook, and the hook posts it.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "ntf.h"
#include "drvinit.h"

#define CMD_READ          4
#define ERR_CHAR_IO_INTERRUPTED 0x0011

extern WORD __far __pascal PHYSTOVIRT(DWORD phys, WORD cb, void __far * __far *pvirt);   /* kit\physvirt.asm */
extern WORD __far __pascal PROCBLOCK(DWORD event, DWORD ms);                              /* evt.asm          */
extern WORD __far __pascal PROCRUN(DWORD event);
extern WORD __far __pascal OPENSEM(DWORD handle);
extern WORD __far __pascal CLOSESEM(DWORD handle);
extern WORD __far __pascal POSTSEM(DWORD handle);
extern WORD __far __pascal ALLOCHOOK(void);
extern WORD __far __pascal ARMHOOK(void);
extern WORD __far __pascal SETTIMER(void);
extern WORD __far __pascal RESETTIMER(void);

extern void IntsOff(void);
#pragma aux IntsOff = "cli";
extern void IntsOn(void);
#pragma aux IntsOn = "sti";

typedef struct {                        /* the read request */
    RPHEADER h;
    BYTE     media;
    DWORD    address;                   /* physical address of the caller's buffer */
    WORD     count;
    DWORD    start;
    WORD     sfn;
} RPREAD;

typedef struct {                        /* open and close */
    RPHEADER h;
    WORD     sfn;
} RPOPEN;

DWORD hookHandle;                       /* written by ALLOCHOOK (evt.asm) */

/* st.produced is written by the timer handler only, st.consumed by the readers (through the core) only, so "is there
   a message?" is st.produced != st.consumed */
static struct ow32_ntfstats st;
static struct ow32_call cb;
static void __far *virt;

static WORD period;                     /* timer ticks per message; 0 = the source is stopped        */
static WORD phase;
static int  timerSet;
static DWORD timeoutMs = WAIT_FOREVER;
static volatile DWORD semHandle;        /* the registered event semaphore, 0 = none                  */
static WORD semOwner;                   /* system file number of the open that registered it         */
static int  opens;

/* ---- interrupt time -------------------------------------------------------- */
void __cdecl timer_tick(void)           /* from timer_handler (evt.asm) */
{
    st.ticks++;
    if (period == 0 || ++phase < period)
        return;
    phase = 0;
    st.produced = CALL32I(OP_PRODUCE);  /* the message goes into the core's ring */
    st.awakened += PROCRUN(READ_EVENT); /* wake the reads that wait */
    if (semHandle != 0) {
        if (ARMHOOK() == 0) st.armed++;
        else st.armRefused++;           /* still armed from before: the pending post covers this event */
    }
}

/* ---- task time, when the context hook runs -------------------------------- */
void __cdecl hook_run(void)             /* from ctx_hook (evt.asm) */
{
    DWORD h = semHandle;
    WORD rc;

    st.hookRuns++;
    if (h == 0)
        return;
    rc = POSTSEM(h);
    if (rc == 0) st.posts++;
    else if (rc == 299) st.alreadyPosted++;     /* ERROR_ALREADY_POSTED */
    else { st.postErrors++; st.lastPostRc = rc; }
}

/* ---- task time ------------------------------------------------------------- */
static void stopSource(void)
{
    period = 0;
    if (timerSet) {
        RESETTIMER();
        timerSet = 0;
    }
}

static void flushQueue(void)
{
    void __far *c = &st.consumed;

    cb.a[0] = OW32_FP(c);
    CALL32(OP_FLUSH, (struct ow32_call __far *)&cb);
}

static void forgetSemaphore(void)
{
    DWORD h = semHandle;

    if (h == 0) return;
    IntsOff();
    semHandle = 0;                      /* from here on the handler and the hook leave it alone */
    IntsOn();
    CLOSESEM(h);
    st.semCloses++;
}

/* wait until a message is there, then copy as many as fit */
static WORD doRead(RPREAD __far *rd)
{
    WORD want = rd->count / 4, r;
    DWORD remaining = timeoutMs, slice, got;

    rd->count = 0;
    if (want == 0) return ST_DONE;
    if (want > RING_MESSAGES) want = RING_MESSAGES;
    if (CALL32(OP_SETUP, (struct ow32_call __far *)&cb) != 0)
        return ST_DONE | ST_ERROR | ERR_GENERAL;

    for (;;) {
        /* The reference's pattern: interrupts off, check, ProcBlock (which turns them on), interrupts off, check
           again.  Interrupts off stops only THIS processor, so each wait also has a time limit (a slice): should a
           wake-up from another processor slip in between the check and the wait, the read looks again later. */
        IntsOff();
        while (st.produced == st.consumed) {
            if (remaining == 0) {
                IntsOn();
                if (timeoutMs != 0) st.timeouts++;
                return ST_DONE;                     /* nothing came in time: a read of 0 bytes */
            }
            slice = remaining < SLICE_MS ? remaining : SLICE_MS;
            st.waits++;
            if (++st.waitingNow > st.maxWaiting) st.maxWaiting = st.waitingNow;
            r = PROCBLOCK(READ_EVENT, slice);
            IntsOff();
            st.waitingNow--;
            if (r == BLOCK_WOKEN) {
                st.wokenByRun++;
                if (st.produced == st.consumed) st.beaten++;    /* other reads had taken everything */
            } else if (r == BLOCK_TIMED_OUT) {
                st.sliceEnds++;
                if (remaining != WAIT_FOREVER) remaining -= slice;
                if (st.produced != st.consumed) st.foundAfterSlice++;
            } else {                                /* the thread was signalled or is being killed */
                IntsOn();
                st.interrupted++;
                return ST_DONE | ST_ERROR | ERR_CHAR_IO_INTERRUPTED;
            }
        }
        IntsOn();

        /* map the caller's buffer only now: nothing may wait between this and the copy */
        if (PHYSTOVIRT(rd->address, want * 4, (void __far * __far *)&virt) != 0)
            return ST_DONE | ST_ERROR | ERR_GENERAL;
        {
            void __far *c = &st.consumed;
            cb.a[0] = OW32_FP(virt);
            cb.a[1] = want;
            cb.a[2] = OW32_FP(c);
        }
        got = CALL32(OP_TAKE, (struct ow32_call __far *)&cb);
        if (got != 0) {
            rd->count = (WORD)got * 4;
            return ST_DONE;
        }
        /* another read was faster: wait again */
    }
}

static WORD doIoctl(RPIOCTL __far *io)
{
    WORD ticks, rc, i;
    DWORD h;

    if (io->category != NTF_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case NTF_START:
        if (io->parmLen < 2) return ST_DONE | ST_ERROR | ERR_GENERAL;
        ticks = *(const WORD __far *)io->parm;
        if (ticks == 0 || ticks > 1000 || st.hookSetupRc != 0) return ST_DONE | ST_ERROR | ERR_GENERAL;
        if (CALL32(OP_SETUP, (struct ow32_call __far *)&cb) != 0)
            return ST_DONE | ST_ERROR | ERR_GENERAL;
        stopSource();
        flushQueue();
        phase = 0;
        period = ticks;
        if (SETTIMER() != 0) { period = 0; return ST_DONE | ST_ERROR | ERR_GENERAL; }
        timerSet = 1;
        return ST_DONE;
    case NTF_STOP:
        stopSource();
        return ST_DONE;
    case NTF_TIMEOUT:
        if (io->parmLen < 4) return ST_DONE | ST_ERROR | ERR_GENERAL;
        timeoutMs = *(const DWORD __far *)io->parm;
        return ST_DONE;
    case NTF_REGSEM:
        if (io->parmLen < 4 || semHandle != 0) return ST_DONE | ST_ERROR | ERR_GENERAL;
        h = *(const DWORD __far *)io->parm;
        rc = OPENSEM(h);
        st.lastOpenRc = rc;
        if (rc != 0) return ST_DONE | ST_ERROR | ERR_GENERAL;
        st.semOpens++;
        semOwner = io->sfn;
        IntsOff();
        semHandle = h;
        IntsOn();
        return ST_DONE;
    case NTF_UNREGSEM:
        forgetSemaphore();
        return ST_DONE;
    case NTF_STATS: {
        BYTE __far *to = (BYTE __far *)io->data;
        if (io->dataLen < sizeof st) return ST_DONE | ST_ERROR | ERR_GENERAL;
        st.dropped = CALL32(OP_DROPPED, (struct ow32_call __far *)&cb);
        for (i = 0; i < sizeof st; i++) to[i] = ((const BYTE *)&st)[i];
        st.maxWaiting = st.waitingNow;          /* "most at once" counts from one report to the next */
        return ST_DONE;
    }
    }
    return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        drvInit((RPINIT_IN __far *)rp, "OW32NTF");
        st.hookSetupRc = ALLOCHOOK();           /* allowed at INIT (reference, DevHlp service modes) */
        break;
    case CMD_READ:
        rp->status = doRead((RPREAD __far *)rp);
        break;
    case CMD_IOCTL:
        rp->status = doIoctl((RPIOCTL __far *)rp);
        break;
    case CMD_OPEN:
        opens++;
        rp->status = ST_DONE;
        break;
    case CMD_CLOSE:
        if (semHandle != 0 && ((RPOPEN __far *)rp)->sfn == semOwner)
            forgetSemaphore();                  /* also when a program ends without unregistering */
        if (opens > 0 && --opens == 0) {
            stopSource();
            if (st.produced != st.consumed)
                flushQueue();                   /* the next program must not get old messages */
        }
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
