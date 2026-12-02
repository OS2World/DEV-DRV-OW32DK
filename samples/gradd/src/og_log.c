/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#define INCL_DOSFILEMGR
#define INCL_DOSMEMMGR
#define INCL_DOSMISC
#define INCL_DOSPROCESS
#include <os2.h>
#include "og.h"
#include "og_log.h"

#ifndef OG_DEFAULT_LOG
#define OG_DEFAULT_LOG "C:\OGFILTER.LOG"
#endif

OG_U32 og_pid(void)
{
    PTIB t; PPIB p;
    if (DosGetInfoBlocks(&t, &p) != 0) return 0;
    return p->pib_ulpid;
}

OG_U32 og_tid(void)
{
    PTIB t; PPIB p;
    if (DosGetInfoBlocks(&t, &p) != 0) return 0;
    return t->tib_ptib2->tib2_ultid;
}

/*
 * Pointer plausibility check WITHOUT any Dos call. Run 5-14: the stop happens at a call whose
 * ring-3 path used Dos* APIs (DosQueryMem, DosGetDateTime, DosGetInfoBlocks); the ring-0 path
 * (no Dos calls) never failed. The hot path must not call the operating system, so this only
 * rejects NULL/small values and kernel-range addresses. (Values come from VMAN and were all
 * valid in every log so far.)
 */
int og_readable(const void *p, OG_U32 len)
{
    OG_U32 a = (OG_U32)p;
    (void)len;
    return a >= 0x10000UL && a < 0xC0000000UL;
}

void og_line_init(OG_Line *l) { l->n = 0; l->buf[0] = 0; }

static void put(OG_Line *l, char c)
{
    if (l->n < OG_LINEMAX - 3) l->buf[l->n++] = c;
}

void og_line_str(OG_Line *l, const char *s)
{
    while (*s) put(l, *s++);
}

void og_line_hex(OG_Line *l, OG_U32 v, int digits)
{
    int i;
    for (i = digits - 1; i >= 0; i--)
        put(l, "0123456789ABCDEF"[(v >> (i * 4)) & 15]);
}

/*
 * No local array here on purpose: the ring-0 call path runs on a non-flat stack (SS != DS), and
 * compiled code reaches a local array through a DS-relative pointer, which faults there (run 6/7
 * trap: EAX = ESI = address inside the stack frame, command 10 being printed). Digits are written
 * straight into the (static) line buffer and reversed in place.
 */
void og_line_dec(OG_Line *l, OG_U32 v)
{
    int first = l->n, i, j;
    char c;

    if (v == 0) { put(l, '0'); return; }
    while (v) { put(l, (char)('0' + v % 10)); v /= 10; }
    for (i = first, j = l->n - 1; i < j; i++, j--) {
        c = l->buf[i]; l->buf[i] = l->buf[j]; l->buf[j] = c;
    }
}

void og_line_foreign_str(OG_Line *l, const char *p, int n)
{
    int i;
    if (!og_readable(p, 1)) { og_line_str(l, "<unreadable>"); return; }
    put(l, '"');
    for (i = 0; i < n; i++) {
        /* check page boundary crossings cheaply: re-validate on each page start */
        if (((OG_U32)(p + i) & 0xFFF) == 0 && i && !og_readable(p + i, 1)) break;
        if (!p[i]) break;
        put(l, (p[i] >= 32 && p[i] < 127) ? p[i] : '.');
    }
    put(l, '"');
}

void og_line_dwords(OG_Line *l, const void *p, int count)
{
    int i;
    if (!og_readable(p, (OG_U32)count * 4)) { og_line_str(l, "<unreadable>"); return; }
    for (i = 0; i < count; i++) {
        if (i) put(l, ' ');
        og_line_hex(l, ((const OG_U32 *)p)[i], 8);
    }
}

/*
 * Asynchronous logging. Run 4 showed the system stopping with a kernel internal error right
 * after a record was appended with DosOpen/DosWrite/DosClose from inside the GRADD call path
 * (a context where file I/O is probably not allowed). So the call path only copies the record
 * into a ring buffer (try-lock, never waits, drops when full); a writer thread started in the
 * process drains the ring to the file.
 */
#define OG_RING 262144UL

extern OG_U32 og_xchg(volatile OG_U32 *p, OG_U32 v);
#pragma aux og_xchg = "xchg [eax],edx" parm [eax] [edx] value [edx] modify exact [edx];

/* Marker first so the ring can be located in a guest memory dump. */
static const char ringmark[] = "OGRING-MARK-v1";
static char ring[OG_RING];
static OG_U32 rhead, rtail, rdropped;     /* absolute byte counters */
static volatile OG_U32 rlock;
static volatile OG_U32 wstarted;

static void write_file(const char *buf, ULONG n)
{
    HFILE h;
    ULONG act = 0, wr = 0, pos = 0;
    PSZ env = 0;
    const char *name = OG_DEFAULT_LOG;

    if (DosScanEnv("OG_LOG", &env) == 0 && env && *env) name = (const char *)env;
    if (DosOpen((PSZ)name, &h, &act, 0, 0, 0x11, 0x4041, 0) != 0) return;
    DosSetFilePtr(h, 0, 2 /* FILE_END */, &pos);
    DosWrite(h, (PVOID)buf, n, &wr);
    DosClose(h);
}

/* Drain everything currently in the ring (writer thread or final flush). */
void og_log_drain(void)
{
    char chunk[2048];
    OG_U32 n, i;

    for (;;) {
        while (og_xchg(&rlock, 1)) DosSleep(1);     /* the writer may wait; producers never do */
        n = rhead - rtail;
        if (n > sizeof chunk) n = sizeof chunk;
        for (i = 0; i < n; i++) chunk[i] = ring[(rtail + i) % OG_RING];
        rtail += n;
        rlock = 0;
        if (!n) break;
        write_file(chunk, n);
    }
    if (rdropped) {
        static const char m[] = "(log records dropped: ring full or busy)\r\n";
        rdropped = 0;
        write_file(m, sizeof m - 1);
    }
}

static void APIENTRY writer(ULONG arg)
{
    (void)arg;
    for (;;) {
        DosSleep(100);
        og_log_drain();
    }
}

static void start_writer(void)
{
    TID tid;
    if (og_xchg(&wstarted, 1)) return;
    if (DosCreateThread(&tid, writer, 0, 0, 16384) != 0) wstarted = 0;
}

#define OG_SLOTS 6
static OG_Line slots[OG_SLOTS];
static volatile OG_U32 slotBusy[OG_SLOTS];

OG_Line *og_line_alloc(void)
{
    int i;
    for (i = 0; i < OG_SLOTS; i++)
        if (!og_xchg(&slotBusy[i], 1)) return &slots[i];
    return 0;
}

void og_line_free(OG_Line *l)
{
    slotBusy[l - slots] = 0;
}

static void flush_common(OG_Line *l, int mayStart);

void og_line_flush_nostart(OG_Line *l) { flush_common(l, 0); }
void og_line_flush(OG_Line *l) { flush_common(l, 1); }

static void flush_common(OG_Line *l, int mayStart)
{
    OG_U32 i, n;

    put(l, '\r'); put(l, '\n');
    n = (OG_U32)l->n;
    l->n = 0;
    if (mayStart && !wstarted) start_writer();
    if (og_xchg(&rlock, 1)) { rdropped++; return; }        /* busy: drop, never wait */
    if (OG_RING - (rhead - rtail) < n) { rdropped++; rlock = 0; return; }
    for (i = 0; i < n; i++) ring[(rhead + i) % OG_RING] = l->buf[i];
    rhead += n;
    rlock = 0;
}
