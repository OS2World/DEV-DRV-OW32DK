/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/*
 * Hardware-independent GRADD core: HWEntry dispatch, per-process bookkeeping,
 * mandatory commands, OG_SIMULATE policy (SPEC 5, 6, 7, 8).
 * A backend (og_backend, see og.h) supplies probe / modes / setmode.
 *
 * RING-0 RULES. VMAN calls a GRADD from ring 0 (interrupt-time pointer and drawing work),
 * in the context of any process, on a stack that is not flat (measured with the logging
 * filter, FINDINGS.md). So on every path that can be reached at ring 0:
 *   - no Dos* call and no other operating-system call;
 *   - no address of a stack variable is passed anywhere (a pointer to a local is used
 *     through DS, which is wrong when SS differs) - state lives in static data;
 *   - only code and data that INIT has pinned with VHLockMem (SPEC 10.1) are touched.
 * Commands that need the operating system (INIT, INITPROC, TERMPROC, SETMODE's start-up
 * note) are ring-3 only; at ring 0 INITPROC fails and TERMPROC does nothing.
 */
#define INCL_DOSFILEMGR
#define INCL_DOSMISC
#include <os2.h>
#include "og.h"
#include "og_vman.h"

#define OG_MAXPROC 64
#define OG_MARGIN  0x10000UL     /* extra mapped bytes after the largest frame */

typedef struct {
    OG_U32 pid;          /* 0 = free slot */
    OG_U8 *ring3;        /* framebuffer as seen by this process */
    OG_U8 *ring0;
} OG_Proc;

static struct {
    OG_U32 inited;
    OG_U32 baseGid;
    OG_U32 classCount;
    OG_U32 mode;         /* current mode id, 0 = none */
    OG_U32 locked;       /* INIT pinned code and data (once) */
    OG_ENTRY_FN chained;
} g;

OG_U32 og_core_pid(void);                 /* og_proc.c */

static OG_Proc procs[OG_MAXPROC];
static OG_U32 procVictim;
static const OG_ModeInfo *modeList;      /* set by og_backend.modes(); static: no stack address */

/* Current privilege level: 0 = ring 0. */
extern OG_U32 og_core_cs(void);
#pragma aux og_core_cs = "mov eax,cs" value [eax] modify exact [eax];
#define AT_RING0() ((og_core_cs() & 3) == 0)

/* ---- optional start-up note: SET OPENGRADD_LOG=path (ring 3, INIT/INITPROC/SETMODE only) ---- */
static char nbuf[200];
static int  nlen;

static int n_begin(const char *what)
{
    if (AT_RING0()) return 0;
    nlen = 0;
    while (*what && nlen < 120) nbuf[nlen++] = *what++;
    return 1;
}

static void n_str(const char *s)
{
    while (*s && nlen < 190) nbuf[nlen++] = *s++;
}

static void n_hex(OG_U32 v)
{
    int i;
    for (i = 7; i >= 0 && nlen < 190; i--)
        nbuf[nlen++] = "0123456789ABCDEF"[(v >> (i * 4)) & 15];
}

static void n_end(void)
{
    PSZ name = 0;
    HFILE h;
    ULONG act = 0, wr = 0, pos = 0;

    nbuf[nlen++] = '\r';
    nbuf[nlen++] = '\n';
    if (DosScanEnv("OPENGRADD_LOG", &name) != 0 || !name || !*name) return;
    if (DosOpen(name, &h, &act, 0, 0, 0x11, 0x4041, 0) != 0) return;   /* write-through */
    DosSetFilePtr(h, 0, 2 /* FILE_END */, &pos);
    DosWrite(h, nbuf, (ULONG)nlen, &wr);
    DosClose(h);
}

/* ---- per-process slots ---- */
static OG_Proc *proc_find(OG_U32 pid, int create)
{
    int i, freeSlot = -1;
    for (i = 0; i < OG_MAXPROC; i++) {
        if (procs[i].pid == pid) return &procs[i];
        if (procs[i].pid == 0 && freeSlot < 0) freeSlot = i;
    }
    if (create && freeSlot < 0) {
        /* Table full: the system never sends TERMPROC for the processes that ended (ArcaMiix run 4:
           the 33rd INITPROC failed and the system hung). Recycle slots round-robin; an evicted
           process simply maps again if it calls INITPROC again. */
        freeSlot = (int)(procVictim++ % OG_MAXPROC);
    }
    if (create && freeSlot >= 0) {
        procs[freeSlot].pid = pid;
        procs[freeSlot].ring3 = procs[freeSlot].ring0 = 0;
        return &procs[freeSlot];
    }
    return 0;
}

/* Bytes of framebuffer to map: largest visible frame plus margin, capped. */
static OG_U32 map_length(const OG_ModeInfo *m, OG_U32 n)
{
    OG_U32 i, big = 0, len;
    for (i = 0; i < n; i++) {
        OG_U32 f = m[i].bytesPerLine * m[i].height;
        if (f > big) big = f;
    }
    len = big + OG_MARGIN;
    if (m[0].totalVram && len > m[0].totalVram) len = m[0].totalVram;
    return len;
}

/* Pin this module's code and data once (SPEC 10.1). A failure is noted, not fatal: the
 * helper's result was seen to be odd in the real chain and the data lock "may fail". */
static void pin_image(void)
{
    OG_U32 cs, cl, ds, dl, rc1, rc2;

    if (g.locked) return;
    g.locked = 1;
    rc1 = og_lock_image((const void *)og_core_entry, 0, &cs, &cl);
    rc2 = og_lock_image((const void *)&g, 1, &ds, &dl);
    if (n_begin("lock code=")) {
        n_hex(cs); n_str("+"); n_hex(cl); n_str(" rc="); n_hex(rc1);
        n_str(" data="); n_hex(ds); n_str("+"); n_hex(dl); n_str(" rc="); n_hex(rc2);
        n_end();
    }
    /* Diagnostic (ArcaMiix): the code lock returns a non-zero value that looks like a handle
       (0x5 << 20 | page number), the data lock returns 0 and the data page then faulted at ring 0.
       Try the data range with the flag clear, and page-rounded with the flag set. */
    if (ds && og_vman_load()) {
        OG_U32 rc3, rc4, rl = (dl + 0xFFFUL) & ~0xFFFUL;
        *(volatile OG_U8 *)&g.locked = 1;                 /* touch (write) the page first */
        rc3 = og_VHLockMem((void *)ds, dl, 0);
        rc4 = og_VHLockMem((void *)ds, rl, 1);
        if (n_begin("lock data retries: flag0 rc=")) {
            n_hex(rc3); n_str(" rounded(") ; n_hex(rl); n_str(") flag1 rc="); n_hex(rc4);
            n_end();
        }
    }
}

static OG_U32 do_init(OG_U32 gid, void *pin, void *pout)
{
    OG_InitOut *o = (OG_InitOut *)pout;

    if (AT_RING0()) return OG_ERROR;          /* INIT needs the operating system */
    if (!o) return OG_ERR_BAD_PARAM;
    if (pin) g.chained = ((OG_InitIn *)pin)->chained;   /* primary: ignored */
    o->length = sizeof(OG_InitOut);
    o->classCount = 0;
    g.inited = 0;
    if (!og_backend.probe()) {
        if (n_begin("INIT gid=")) { n_hex(gid); n_str(" backend probe failed -> OG_ERROR"); n_end(); }
        return OG_ERROR;
    }
    g.baseGid = gid;
    g.classCount = 1;                 /* Base Function only */
    g.mode = 0;
    g.inited = 1;
    pin_image();
    o->classCount = g.classCount;
    if (n_begin("INIT gid=")) { n_hex(gid); n_str(" ok, classes=1"); n_end(); }
    return OG_OK;
}

static OG_U32 do_initproc(void *pout)
{
    OG_InitProcOut *o = (OG_InitProcOut *)pout;
    OG_U32 n, rc;
    OG_Proc *p;

    if (AT_RING0()) return OG_ERROR;          /* needs process id and mapping: ring 3 only */
    if (!o) return OG_ERR_BAD_PARAM;
    n = og_backend.modes(&modeList);
    if (n == 0) return OG_ERROR;
    p = proc_find(og_core_pid(), 1);
    if (!p) return OG_ERR_NO_MEMORY;
    if (!p->ring3) {
        /* mappings are per process: map here, once per process */
        if (!og_vman_load()) return OG_ERROR;
        rc = og_VHMapVRAM(modeList[0].vramPhys, map_length(modeList, n), &p->ring3, &p->ring0);
        if (rc != 0 || !p->ring3) {
            p->ring3 = p->ring0 = 0;
            if (n_begin("INITPROC map failed rc=")) { n_hex(rc); n_end(); }
            return OG_ERROR;
        }
        if (n_begin("INITPROC pid=")) {
            n_hex(p->pid); n_str(" phys="); n_hex(modeList[0].vramPhys);
            n_str(" ring3="); n_hex((OG_U32)p->ring3); n_str(" ring0="); n_hex((OG_U32)p->ring0);
            n_end();
        }
        og_trace_start();
    }
    o->length = sizeof(OG_InitProcOut);
    o->vramVirt = (OG_U32)p->ring3;
    return OG_OK;
}

static OG_U32 do_termproc(void)
{
    OG_Proc *p;

    if (AT_RING0()) return OG_OK;             /* nothing to release without the OS */
    p = proc_find(og_core_pid(), 0);
    /* No unmap helper exists (SPEC 10.1); just forget the slot. */
    if (p) { p->pid = 0; p->ring3 = p->ring0 = 0; }
    return OG_OK;
}

static OG_U32 do_querycaps(OG_U32 gid, void *pout)
{
    static const char cls[] = OG_BASE_FUNCTION_NAME;
    OG_Caps *c = (OG_Caps *)pout;

    if (!c) return OG_ERR_BAD_PARAM;
    if (gid - g.baseGid >= g.classCount) return OG_ERROR;
    c->length = sizeof(OG_Caps);
    c->className = cls;
    c->flags = 0;                      /* no hardware acceleration advertised */
    return OG_OK;
}

static OG_U32 do_querymodes(void *pin, void *pout)
{
    OG_U32 n, sel, i;
    OG_ModeInfo *out;

    if (!pout) return OG_ERR_BAD_PARAM;
    /* The selector arrives as a POINTER to a ULONG (measured, FINDINGS.md T3). The spec's
     * defensive rule is kept: a real pointer is never 1 or 2. */
    if ((OG_U32)pin == OG_QM_COUNT || (OG_U32)pin == OG_QM_DATA)
        sel = (OG_U32)pin;
    else if (pin)
        sel = *(OG_U32 *)pin;
    else
        return OG_ERR_BAD_PARAM;

    n = og_backend.modes(&modeList);
    if (sel == OG_QM_COUNT) {
        *(OG_U32 *)pout = n;
        return OG_OK;
    }
    if (sel == OG_QM_DATA) {
        out = (OG_ModeInfo *)pout;
        for (i = 0; i < n; i++) {
            out[i] = modeList[i];
            out[i].length = sizeof(OG_ModeInfo);
        }
        return OG_OK;
    }
    return OG_ERR_BAD_PARAM;
}

static OG_U32 do_setmode(void *pin)
{
    OG_U32 n, id, i, rc;

    if (!pin) return OG_ERR_BAD_PARAM;
    id = *(OG_U32 *)pin;
    n = og_backend.modes(&modeList);
    for (i = 0; i < n; i++)
        if (modeList[i].modeId == id) {
            rc = og_backend.setmode(id);
            if (rc == OG_OK) g.mode = id;
            if (n_begin("SETMODE id=")) { n_hex(id); n_str(" rc="); n_hex(rc); n_end(); }
            return rc;
        }
    return OG_ERR_BAD_PARAM;
}

static OG_U32 core_dispatch(OG_U32 gid, OG_U32 command, void *pin, void *pout)
{
    if (command >= OG_CMD_COUNT)
        return OG_UNSUPPORTED;                       /* SPEC 5 */

    if (command == OG_CMD_INIT)
        return do_init(gid, pin, pout);

    if (!g.inited || gid - g.baseGid >= g.classCount)
        return OG_ERROR;                             /* not a gid we were given */

    switch (command) {
    case OG_CMD_INITPROC:   return do_initproc(pout);
    case OG_CMD_TERM:       g.inited = 0; return OG_OK;
    case OG_CMD_TERMPROC:   return do_termproc();
    case OG_CMD_QUERYCAPS:  return do_querycaps(gid, pout);
    case OG_CMD_QUERYMODES: return do_querymodes(pin, pout);
    case OG_CMD_SETMODE:    return do_setmode(pin);
    case OG_CMD_PALETTE:
        if (og_backend.palette && pin) return og_backend.palette((OG_PaletteInfo *)pin);
        return OG_UNSUPPORTED;
    case OG_CMD_EVENT:      return OG_OK;            /* nothing to do (T5 open) */
    case OG_CMD_REQUESTHW:  return OG_UNSUPPORTED;   /* SPEC 5: no accelerator (run 2 hung with OG_OK) */

    case OG_CMD_BITBLT: case OG_CMD_LINE: case OG_CMD_MOVEPTR: case OG_CMD_SETPTR:
    case OG_CMD_SHOWPTR: case OG_CMD_BANK: case OG_CMD_TEXT: case OG_CMD_POLYGON:
        return OG_SIMULATE;                          /* software renderer draws */

    default:                /* VRAM, EXTENSION, USERCAPS */
        return OG_UNSUPPORTED;
    }
}

/* Entry point: records every call in og_trace (plain stores only: no calls, no stack addresses). */
OG_U32 OG_API og_core_entry(OG_U32 gid, OG_U32 command, void *pin, void *pout)
{
    OG_U32 i, rc;

    /* Stateless answers first. These commands (pointer moves, drawing) arrive from interrupt and
       arbitrary-process context at ring 0, where this DLL's data page may not be mapped: ArcaMiix
       runs 1 and 3 trapped (page fault, CR2 in our data object) on MOVEPTR. So no data (no trace,
       no gid check) is touched for them. Masks: SIMULATE for 8-12,17,18,20; UNSUPPORTED for 13,14,16,19. */
#ifndef OG_NOFAST   /* OG_NOFAST: experiment build that touches its data on every call (see FINDINGS) */
    if (command < 21) {
        if ((0x161F00UL >> command) & 1) return OG_SIMULATE;
        if ((0x096000UL >> command) & 1) return OG_UNSUPPORTED;
        if (command == OG_CMD_EVENT) return OG_OK;
    } else
        return OG_UNSUPPORTED;
#endif
    i = og_trace.n++;
    if (command < 24) og_trace.cnt[command]++;
    og_trace.ent[i & 31] = (i << 8) | (command & 0xFF);
    og_trace.rc[i & 31] = 0xFFFFFFFFUL;
    rc = core_dispatch(gid, command, pin, pout);
    og_trace.rc[i & 31] = rc;
    return rc;
}
