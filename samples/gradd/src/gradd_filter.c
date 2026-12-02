/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/*
 * Logging pass-through filter GRADD. Forwards every command to the next GRADD in
 * the chain (entry point learned in INIT) and appends one readable record per call
 * to a log file (default C:\OGFILTER.LOG, override with SET OG_LOG=...).
 *
 * Record: seq time pid:tid gid CMD pin=.. pout=.. [pre] -> rc=N [post]
 *
 * Environment switch OG_FILTER_INITMODE (see QUESTIONS.md Q1):
 *   0           forward INIT with a copy of InitIn whose `chained` is NULL
 *   1           forward INIT with the original pointer unchanged
 *   2 (default) do not forward INIT; answer OK; classes = OG_FILTER_CLASSES (default 1, answered locally)
 */
#define INCL_DOSMISC
#define INCL_DOSDATETIME
#include <os2.h>
#include "og.h"
#include "og_log.h"
#include "og_vman.h"

static OG_ENTRY_FN next;
static OG_U32 seq;
static OG_U32 locked;
static OG_U32 lastCount;
static OG_U32 ownBase, ownClasses;   /* gids that are ours (mode 2, classes > 0) */        /* last QUERYMODES count seen from below */

static int env_initmode(void)
{
    PSZ e = 0;
    if (DosScanEnv("OG_FILTER_INITMODE", &e) == 0 && e && e[0] >= '0' && e[0] <= '2')
        return e[0] - '0';
    return 2;   /* run 1 showed forwarding INIT fails; VMAN seems to init each GRADD itself */
}

/* Pure pass-through filter provides no function class of its own (run 2: claiming 1 made
 * VMAN address gid 2 = us, and we had nothing valid to answer). Override: OG_FILTER_CLASSES. */
static OG_U32 env_classes(void)
{
    PSZ e = 0;
    if (DosScanEnv("OG_FILTER_CLASSES", &e) == 0 && e && e[0] >= '0' && e[0] <= '9')
        return (OG_U32)(e[0] - '0');
    return 1;
}

/* OG_FILTER_R0JUMP=1 arms the assembler tail-jump for ring-0 calls (off by default). */
static int env_r0jump(void)
{
    PSZ e = 0;
    return DosScanEnv("OG_FILTER_R0JUMP", &e) == 0 && e && e[0] == '1';
}

/* OG_FILTER_NOLOCK=1 disables the VHLockMem calls (experiment switch). */
static int env_nolock(void)
{
    PSZ e = 0;
    return DosScanEnv("OG_FILTER_NOLOCK", &e) == 0 && e && e[0] == '1';
}

static void decode_pre(OG_Line *l, OG_U32 cmd, void *pin, void *pout)
{
    (void)pout;
    og_line_str(l, " pin=");
    og_line_hex(l, (OG_U32)pin, 8);
    og_line_str(l, " pout=");
    og_line_hex(l, (OG_U32)pout, 8);
    /* raw contents of pin when it is a plausible pointer (T3: value vs pointer) */
    if ((OG_U32)pin >= 0x10000UL) {
        og_line_str(l, " pin*=[");
        og_line_dwords(l, pin, 4);
        og_line_str(l, "]");
    }
    (void)cmd;
}

static void decode_modes(OG_Line *l, const OG_ModeInfo *m, OG_U32 n)
{
    OG_U32 i;
    for (i = 0; i < n; i++) {
        if (l->n > 900) { og_line_flush(l); og_line_init(l); og_line_str(l, "   cont"); }
        og_line_str(l, " {id="); og_line_dec(l, m[i].modeId);
        og_line_str(l, " "); og_line_dec(l, m[i].width);
        og_line_str(l, "x"); og_line_dec(l, m[i].height);
        og_line_str(l, "x"); og_line_dec(l, m[i].bpp);
        og_line_str(l, " hz="); og_line_dec(l, m[i].refreshHz);
        og_line_str(l, " phys="); og_line_hex(l, m[i].vramPhys, 8);
        og_line_str(l, " aper="); og_line_hex(l, m[i].apertureSize, 8);
        og_line_str(l, " pitch="); og_line_dec(l, m[i].bytesPerLine);
        og_line_str(l, " fmt="); og_line_hex(l, m[i].pixelFormat, 8);
        og_line_str(l, "'");
        {
            int k;
            for (k = 0; k < 4; k++) {
                char c = (char)(m[i].pixelFormat >> (8 * k));
                char s[2]; s[0] = (c >= 32 && c < 127) ? c : '.'; s[1] = 0;
                og_line_str(l, s);
            }
        }
        og_line_str(l, "' vram="); og_line_dec(l, m[i].totalVram);
        og_line_str(l, " colors="); og_line_dec(l, m[i].colors);
        og_line_str(l, " len="); og_line_dec(l, m[i].length);
        og_line_str(l, "}");
    }
}

static void decode_post(OG_Line *l, OG_U32 cmd, void *pin, void *pout, OG_U32 rc)
{
    if (rc != OG_OK && rc != OG_SIMULATE) return;   /* outputs not trusted on failure */
    switch (cmd) {
    case OG_CMD_INIT:
        if (og_readable(pout, sizeof(OG_InitOut))) {
            og_line_str(l, " out{len="); og_line_dec(l, ((OG_InitOut *)pout)->length);
            og_line_str(l, " classes="); og_line_dec(l, ((OG_InitOut *)pout)->classCount);
            og_line_str(l, "}");
        }
        break;
    case OG_CMD_INITPROC:
        if (og_readable(pout, sizeof(OG_InitProcOut))) {
            og_line_str(l, " out{len="); og_line_dec(l, ((OG_InitProcOut *)pout)->length);
            og_line_str(l, " vramVirt="); og_line_hex(l, ((OG_InitProcOut *)pout)->vramVirt, 8);
            og_line_str(l, "}");
        }
        break;
    case OG_CMD_QUERYCAPS:
        if (og_readable(pout, sizeof(OG_Caps))) {
            OG_Caps *c = (OG_Caps *)pout;
            og_line_str(l, " out{len="); og_line_dec(l, c->length);
            og_line_str(l, " class="); og_line_foreign_str(l, c->className, 40);
            og_line_str(l, " flags="); og_line_hex(l, c->flags, 8);
            og_line_str(l, "}");
        }
        break;
    case OG_CMD_QUERYMODES:
        {
            OG_U32 sel = 0, ok = 0;
            if ((OG_U32)pin == OG_QM_COUNT || (OG_U32)pin == OG_QM_DATA) {
                sel = (OG_U32)pin; ok = 1;
            } else if (og_readable(pin, 4)) {
                sel = *(OG_U32 *)pin; ok = 1;
            }
            og_line_str(l, ok ? " sel=" : " sel=?");
            if (ok) og_line_dec(l, sel);
            if (ok && sel == OG_QM_COUNT && og_readable(pout, 4)) {
                lastCount = *(OG_U32 *)pout;
                og_line_str(l, " count="); og_line_dec(l, lastCount);
            } else if (ok && sel == OG_QM_DATA && lastCount &&
                       og_readable(pout, lastCount * sizeof(OG_ModeInfo))) {
                decode_modes(l, (const OG_ModeInfo *)pout, lastCount > 64 ? 64 : lastCount);
            } else {
                og_line_str(l, " out*=[");
                og_line_dwords(l, pout, 4);
                og_line_str(l, "]");
            }
        }
        break;
    case OG_CMD_SETMODE:
        if (og_readable(pin, 4)) {
            og_line_str(l, " modeId="); og_line_dec(l, *(OG_U32 *)pin);
        }
        break;
    case OG_CMD_PALETTE:
        if (og_readable(pin, sizeof(OG_PaletteInfo))) {
            OG_PaletteInfo *p = (OG_PaletteInfo *)pin;
            og_line_str(l, " pal{len="); og_line_dec(l, p->length);
            og_line_str(l, " flags="); og_line_dec(l, p->flags);
            og_line_str(l, " start="); og_line_dec(l, p->start);
            og_line_str(l, " count="); og_line_dec(l, p->count);
            og_line_str(l, "}");
        }
        break;
    case OG_CMD_EVENT:
        if (og_readable(pin, sizeof(OG_EventIn))) {
            OG_EventIn *e = (OG_EventIn *)pin;
            og_line_str(l, " event{len="); og_line_dec(l, e->length);
            og_line_str(l, " id="); og_line_dec(l, e->event);
            og_line_str(l, " data="); og_line_hex(l, (OG_U32)e->data, 8);
            og_line_str(l, "}");
        }
        break;
    case OG_CMD_REQUESTHW:
        if (og_readable(pin, sizeof(OG_ReqIn))) {
            OG_ReqIn *r = (OG_ReqIn *)pin;
            og_line_str(l, " req{len="); og_line_dec(l, r->length);
            og_line_str(l, " flags="); og_line_hex(l, r->flags, 8);
            og_line_str(l, " rects="); og_line_dec(l, r->rectCount);
            og_line_str(l, "}");
        }
        break;
    default:
        break;
    }
}

static void begin_record(OG_Line *l, OG_U32 gid, OG_U32 cmd, void *pin, void *pout)
{
    /* no time, pid or tid: those need Dos calls, and the hot path must not make any */
    og_line_init(l);
    og_line_dec(l, ++seq);
    og_line_str(l, " gid="); og_line_dec(l, gid);
    og_line_str(l, " cmd="); og_line_dec(l, cmd);
    og_line_str(l, "/"); og_line_str(l, og_cmd_name(cmd));
    decode_pre(l, cmd, pin, pout);
}

/* Answer calls addressed to our own (empty) class, modelled on what the stock filter below
 * was observed to answer in run 2: caps class name + flags, 0 modes, events OK. */
static OG_U32 own_class(OG_U32 command, void *pin, void *pout, int safe)
{
    static const char cls[] = "Base Filter Class";
    switch (command) {
    case OG_CMD_QUERYCAPS:
        if (safe || og_readable(pout, sizeof(OG_Caps))) {
            ((OG_Caps *)pout)->length = sizeof(OG_Caps);
            ((OG_Caps *)pout)->className = cls;
            ((OG_Caps *)pout)->flags = 0x00800000UL;
        }
        return OG_OK;
    case OG_CMD_QUERYMODES:
        if (safe || og_readable(pout, 4)) *(OG_U32 *)pout = 0;
        return OG_OK;
    case OG_CMD_EVENT: case OG_CMD_INITPROC: case OG_CMD_TERMPROC: case OG_CMD_TERM:
        return OG_OK;
    default:
        return OG_UNSUPPORTED;
    }
    (void)pin;
}


/*
 * RING-0 CALLS (run 6, trap in module OGFILTER at CS=0168): VMAN also calls the chain from
 * ring 0 (pointer/blit work in interrupt context). There the stack is NOT flat (SS differs
 * from DS), so taking the address of a stack variable and using it through DS faults; and no
 * Dos* API may be called. So: the ring-0 path uses no Dos calls and no stack-variable
 * addresses (log lines come from static slots), and everything is pinned with VHLockMem.
 */
extern OG_U32 og_cs(void);
#pragma aux og_cs = "mov eax,cs" value [eax] modify exact [eax];

static OG_U32 ring0_entry(OG_U32 gid, OG_U32 command, void *pin, void *pout)
{
    OG_Line *l = og_line_alloc();
    OG_U32 rc;

    if (l) {
        og_line_init(l);
        og_line_dec(l, ++seq);
        og_line_str(l, " R0 gid="); og_line_dec(l, gid);
        og_line_str(l, " cmd="); og_line_dec(l, command);
        og_line_str(l, "/"); og_line_str(l, og_cmd_name(command));
        og_line_str(l, " pin="); og_line_hex(l, (OG_U32)pin, 8);
        og_line_str(l, " pout="); og_line_hex(l, (OG_U32)pout, 8);
    }
    if (l) {   /* breadcrumb before the call: the ring buffer memory survives a crash (VM core dump) */
        og_line_str(l, " >>");
        og_line_flush_nostart(l);
        og_line_init(l);
        og_line_dec(l, seq);
        og_line_str(l, " R0<<");
    }
    if (ownClasses && gid - ownBase < ownClasses) {
        rc = own_class(command, pin, pout, 1);
        if (l) og_line_str(l, " (own)");
    } else if (!next) {
        rc = OG_ERROR;
    } else {
        rc = next(gid, command, pin, pout);
    }
    if (l) {
        og_line_str(l, " -> rc="); og_line_dec(l, rc);
        og_line_flush_nostart(l);
        og_line_free(l);
    }
    return rc;
}

/* Written by the C code, read by the assembler trampoline (og_r0.asm). Undecorated names. */
extern volatile OG_U32 og_r0_next, og_r0_base, og_r0_count;
#pragma aux og_r0_next "*"
#pragma aux og_r0_base "*"
#pragma aux og_r0_count "*"
extern OG_U32 OG_API HWEntry(OG_U32 gid, OG_U32 command, void *pin, void *pout);   /* og_r0.asm */

OG_U32 OG_API HWEntry3(OG_U32 gid, OG_U32 command, void *pin, void *pout)
{
    OG_Line *l;
    OG_U32 rc;
    OG_InitIn copy;
    void *fwdIn = pin;
    int mode = 0;

    if ((og_cs() & 3) == 0)
        return ring0_entry(gid, command, pin, pout);

    l = og_line_alloc();               /* static slot; NULL = log nothing, still route */
    if (l) begin_record(l, gid, command, pin, pout);

    if (command == OG_CMD_INIT) {
        mode = env_initmode();
        if (og_readable(pin, sizeof(OG_InitIn))) {
            OG_InitIn *ii = (OG_InitIn *)pin;
            next = ii->chained;
            og_r0_next = (OG_U32)next;   /* ring-0 pass-through with serial breadcrumbs (og_r0.asm) */
            if (l) {
                og_line_str(l, " init{len="); og_line_dec(l, ii->length);
                og_line_str(l, " chained="); og_line_hex(l, (OG_U32)ii->chained, 8);
                og_line_str(l, " mode="); og_line_dec(l, (OG_U32)mode);
                og_line_str(l, "}");
            }
            copy = *ii;
            copy.chained = 0;
            if (mode == 0) fwdIn = &copy;
        }
    }

    /* write the call record first so a crash inside the next GRADD still leaves a trace */
    if (l) {
        og_line_str(l, " >>");
        og_line_flush(l);
        og_line_init(l);
        og_line_dec(l, seq);
        og_line_str(l, " <<");
    }

    if (command == OG_CMD_INIT && !locked && !env_nolock()) {
        OG_U32 cs, cl, ds, dl, rc1, rc2;
        locked = 1;
        rc1 = og_lock_image((const void *)HWEntry, 0, &cs, &cl);
        rc2 = og_lock_image((const void *)&seq, 1, &ds, &dl);
        if (l) {
            og_line_str(l, " lock{code="); og_line_hex(l, cs, 8); og_line_str(l, "+"); og_line_hex(l, cl, 8);
            og_line_str(l, " rc="); og_line_hex(l, rc1, 8);
            og_line_str(l, " data="); og_line_hex(l, ds, 8); og_line_str(l, "+"); og_line_hex(l, dl, 8);
            og_line_str(l, " rc="); og_line_hex(l, rc2, 8);
            og_line_str(l, "}");
        }
    }

    if (command == OG_CMD_INIT && mode == 2) {
        if (og_readable(pout, sizeof(OG_InitOut))) {
            ((OG_InitOut *)pout)->length = sizeof(OG_InitOut);
            ownClasses = env_classes();
            ownBase = gid;
            og_r0_base = gid;
            og_r0_count = ownClasses;
            ((OG_InitOut *)pout)->classCount = ownClasses;
        }
        rc = OG_OK;
    } else if (command != OG_CMD_INIT && ownClasses && gid - ownBase < ownClasses) {
        rc = own_class(command, pin, pout, 0);
        if (l) og_line_str(l, " (own class)");
    } else if (!next) {
        rc = OG_ERROR;                 /* nothing below us */
        if (l) og_line_str(l, " (no next entry)");
    } else {
        rc = next(gid, command, fwdIn, pout);
    }

    if (l) {
        og_line_str(l, " -> rc="); og_line_dec(l, rc);
        decode_post(l, command, pin, pout, rc);
        og_line_flush(l);
        og_line_free(l);
    }
    return rc;
}
