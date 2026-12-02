/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/*
 * Console test: no display risk.
 *   ogtest wrap            - SPEC 10.1 register-convention wrappers (VMAN helpers)
 *   ogtest pci             - SPEC 10.2 PCI helper
 *   ogtest dll NAME [-p]   - load NAME.DLL, check exports, drive HWEntry through the
 *                            system-linkage stub (stack-cleanup proof); -p also runs
 *                            INITPROC (maps the framebuffer constant, never writes it)
 *   ogtest conf            - the OPENGRADD_FB parser
 *   ogtest robust NAME     - bad arguments, bad ids, re-INIT, per-process mapping
 *   ogtest initfail NAME   - INIT of NAME.DLL must fail (no/bad OPENGRADD_FB, or OGFAIL)
 *   ogtest all             - wrap, pci, conf, dll
 * `dll`, `chain` and `all` need  set OPENGRADD_FB=0xE0000000,1024,768,32,4096
 * Prints PASS/FAIL/INFO lines; exit code = number of FAILs.
 */
#define INCL_DOSMODULEMGR
#define INCL_DOSPROCESS
#define INCL_DOSMEMMGR
#include <os2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/og.h"
#include "../src/og_vman.h"
#include "../src/og_log.h"
#include "../src/og_fbconf.h"

static int fails;
#define CHECK(cond, what) do { if (cond) printf("PASS  %s\n", what); \
    else { printf("FAIL  %s\n", what); fails++; } } while (0)

static void t_wrap(void)
{
    OG_U8 *p, *r3 = 0, *r0 = 0;
    OG_MemInfo mi;
    OG_U32 rc, i;
    int ok;

    printf("-- wrappers (SPEC 10.1)\n");
    CHECK(og_vman_load(), "VMAN helpers resolved");

    p = (OG_U8 *)og_VHAllocMem(4096);
    CHECK(p != 0, "VHAllocMem(4096) returns memory (1 argument, register + stack)");
    if (p) {
        for (i = 0; i < 4096; i++) p[i] = (OG_U8)(i * 7);
        ok = 1;
        for (i = 0; i < 4096; i++) if (p[i] != (OG_U8)(i * 7)) ok = 0;
        CHECK(ok, "allocated memory is writable and holds data");
        rc = og_VHFreeMem(p);
        printf("INFO  VHFreeMem rc=%lu\n", rc);
        CHECK(rc == 0, "VHFreeMem rc 0");
    }

    memset(&mi, 0, sizeof mi);
    mi.physAddr = 0xC0000; mi.length = 0x1000;
    rc = og_VHPhysToVirt(&mi);
    printf("INFO  VHPhysToVirt rc=%lu virt=%08lX\n", rc, mi.virtAddr);
    CHECK(rc == 0 && mi.virtAddr != 0, "VHPhysToVirt(0xC0000) maps");
    if (rc == 0 && mi.virtAddr) {
        OG_U8 *v = (OG_U8 *)mi.virtAddr;
        printf("INFO  first bytes at 0xC0000: %02X %02X (expect 55 AA on a VGA ROM)\n", v[0], v[1]);
    }

    rc = og_VHMapVRAM(0xC0000, 0x1000, &r3, &r0);
    printf("INFO  VHMapVRAM rc=%lu ring3=%08lX ring0=%08lX\n", rc, (OG_U32)r3, (OG_U32)r0);
    CHECK(rc == 0 && r3 && r0, "VHMapVRAM (4 arguments, 4th on the stack only) returns two pointers");
    CHECK(r3 != r0, "ring3 and ring0 pointers differ");
    if (rc == 0 && r3)
        printf("INFO  via ring3: %02X %02X\n", r3[0], r3[1]);

    memset(&mi, 0, sizeof mi);
    rc = og_VHGetVRAMInfo(&mi);
    printf("INFO  VHGetVRAMInfo (outside a GRADD) rc=%lu (SPEC: 3 and zeros)\n", rc);
}

static void t_pci(void)
{
    OG_U8 mech, maj, min, last, bus, df;
    OG_U32 v = 0;
    int rc;

    printf("-- PCI via OEMHLP$ (SPEC 10.2)\n");
    rc = og_pci_query(&mech, &maj, &min, &last);
    CHECK(rc == 0, "PCI query");
    if (rc == 0) printf("INFO  mechanism %u version %u.%02X last bus %u\n", mech, maj, min, last);
    rc = og_pci_find_class(0x030000UL, 0, &bus, &df);
    CHECK(rc == 0, "find class 0x030000 index 0");
    if (rc == 0) {
        printf("INFO  bus %u devfunc %02X\n", bus, df);
        rc = og_pci_read(bus, df, 0, 4, &v);
        CHECK(rc == 0, "read config reg 0");
        if (rc == 0) printf("INFO  vendor %04lX device %04lX\n", v & 0xFFFF, v >> 16);
        if (og_pci_read(bus, df, 0x10, 4, &v) == 0) printf("INFO  BAR0 %08lX\n", v);
    }
}

/* The OPENGRADD_FB parser, tested directly (no environment, no DLL). */
static void t_conf(void)
{
    static const struct { const char *text; int want; } c[] = {
        { "0xE0000000,1024,768,32,4096", OG_FBE_OK },
        { " 0xE0000000 , 800 , 600 , 16 , 1600 ", OG_FBE_OK },
        { "3758096384,640,480,24,1920", OG_FBE_OK },
        { "0xE0000000,640,480,15,1280,R555", OG_FBE_OK },
        { "0xE0000000,1024,768,32,4096,BGR4", OG_FBE_OK },
        { 0, OG_FBE_MISSING },
        { "", OG_FBE_MISSING },
        { "   ", OG_FBE_MISSING },
        { "0xE0000000,1024,768,32", OG_FBE_SYNTAX },
        { "0xE0000000,1024,768,32,4096,RGB4,1", OG_FBE_SYNTAX },
        { "0xE0000000,1024,768,32,4096x", OG_FBE_SYNTAX },
        { "0xE0000000 1024 768 32 4096", OG_FBE_SYNTAX },
        { "0x,1024,768,32,4096", OG_FBE_SYNTAX },
        { "-1,1024,768,32,4096", OG_FBE_SYNTAX },
        { "0x100000000,1024,768,32,4096", OG_FBE_SYNTAX },
        { "4294967296,1024,768,32,4096", OG_FBE_SYNTAX },
        { "0,1024,768,32,4096", OG_FBE_PHYS },
        { "0xE0000000,0,768,32,4096", OG_FBE_SIZE },
        { "0xE0000000,1024,16385,32,4096", OG_FBE_SIZE },
        { "0xE0000000,1024,768,8,1024", OG_FBE_BPP },
        { "0xE0000000,1024,768,12,4096", OG_FBE_BPP },
        { "0xE0000000,1024,768,32,4095", OG_FBE_STRIDE },
        { "0xE0000000,1024,768,32,262145", OG_FBE_STRIDE },
        { "0xE0000000,1024,768,32,4096,XXXX", OG_FBE_FORMAT },
        { "0xE0000000,1024,768,32,4096,R565", OG_FBE_FORMAT },
        { "0xE0000000,1024,768,32,4096,RG", OG_FBE_FORMAT },
        { "0x1000,16384,16384,32,262144", OG_FBE_RANGE },
        { "0xFFFFF000,1024,768,32,4096", OG_FBE_RANGE },
        { "0xFFFFF000,16,16,32,64", OG_FBE_OK }
    };
    OG_ModeInfo m;
    unsigned i;
    int rc, bad = 0;

    printf("-- OPENGRADD_FB parser\n");
    for (i = 0; i < sizeof c / sizeof c[0]; i++) {
        memset(&m, 0x5A, sizeof m);
        rc = og_fb_parse(c[i].text, &m);
        if (rc != c[i].want) {
            printf("FAIL  case %u '%s': got %d, wanted %d\n", i,
                   c[i].text ? c[i].text : "(null)", rc, c[i].want);
            fails++; bad++;
        } else if (rc != OG_FBE_OK && m.length != 0x5A5A5A5AUL) {
            printf("FAIL  case %u changed the output on error\n", i);
            fails++; bad++;
        }
    }
    printf("INFO  %u parser cases run, %d wrong\n", i, bad);

    og_fb_parse("0xE0000000,1024,768,32,4096", &m);
    CHECK(m.length == 48 && m.modeId == 1 && m.width == 1024 && m.height == 768 &&
          m.bpp == 32 && m.bytesPerLine == 4096 && m.vramPhys == 0xE0000000UL &&
          m.pixelFormat == OG_PF_RGB4 && m.refreshHz == 0 && m.colors == 0x1000000UL &&
          m.totalVram == 0x300000UL && m.apertureSize == 0x300000UL, "parsed mode fields (32 bpp)");
    og_fb_parse("0xE0000000,801,601,16,1602", &m);
    CHECK(m.pixelFormat == OG_PF_R565 && m.colors == 0x10000UL &&
          m.totalVram == ((1602UL * 601 + 0xFFF) & ~0xFFFUL), "16 bpp default format, size rounded to a page");
}

/* A GRADD whose backend cannot start (no or bad OPENGRADD_FB, or OGFAIL) must fail INIT. */
static void t_initfail(const char *name)
{
    HMODULE h = 0;
    char err[128];
    PFN entry = 0;
    OG_U32 esp[2], rc, id = 1;
    OG_InitIn in;
    OG_InitOut out;

    printf("-- INIT must fail: %s.DLL\n", name);
    if (DosLoadModule((PSZ)err, sizeof err, (PSZ)name, &h) ||
        DosQueryProcAddr(h, 0, "HWEntry", &entry)) { CHECK(0, "load"); return; }
    memset(&in, 0, sizeof in); in.length = sizeof in;
    memset(&out, 0, sizeof out);
    rc = og_syscall4((void *)entry, 100, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR && out.classCount == 0, "INIT returns OG_ERROR and reports no class");
    rc = og_syscall4((void *)entry, 100, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_ERROR, "later commands are refused");
}

static void t_dll(const char *name, int initproc)
{
    HMODULE h = 0;
    char err[128];
    PFN entry = 0, byOrd = 0;
    OG_U32 esp[2], rc;
    OG_InitIn in;
    OG_InitOut out;
    OG_Caps caps;
    OG_U32 count = 0, sel, id;
    OG_ModeInfo modes[8];
    OG_InitProcOut pp;
    OG_U32 c;

    printf("-- dispatch through %s.DLL\n", name);
    CHECK(DosLoadModule((PSZ)err, sizeof err, (PSZ)name, &h) == 0, "DosLoadModule");
    if (!h) return;
    CHECK(DosQueryProcAddr(h, 0, "HWEntry", &entry) == 0 && entry, "export HWEntry by name");
    CHECK(DosQueryProcAddr(h, 1, 0, &byOrd) == 0 && byOrd == entry, "ordinal 1 is HWEntry");
    if (!entry) return;

    memset(&in, 0, sizeof in); in.length = sizeof in;
    memset(&out, 0, sizeof out);
    rc = og_syscall4((void *)entry, 100, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    printf("INFO  INIT rc=%lu classCount=%lu len=%lu\n", rc, out.classCount, out.length);
    CHECK(esp[0] - esp[1] == 16, "system linkage: callee does not pop its arguments");
    CHECK(rc == OG_OK && out.classCount == 1, "INIT ok, 1 class");

    memset(&caps, 0, sizeof caps);
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYCAPS, 0, (OG_U32)&caps, esp);
    CHECK(rc == OG_OK && caps.length == 12 && caps.className &&
          strcmp(caps.className, "Base Function") == 0 && caps.flags == 0, "QUERYCAPS Base Function");
    rc = og_syscall4((void *)entry, 101, OG_CMD_QUERYCAPS, 0, (OG_U32)&caps, esp);
    CHECK(rc == OG_ERROR, "QUERYCAPS with a foreign gid -> OG_ERROR");

    /* QUERYMODES: selector as value, and as pointer */
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, 1, (OG_U32)&count, esp);
    CHECK(rc == OG_OK && count == 1, "QUERYMODES count (selector by value)");
    sel = 1; c = 0;
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, (OG_U32)&sel, (OG_U32)&c, esp);
    CHECK(rc == OG_OK && c == 1, "QUERYMODES count (selector by pointer)");
    memset(modes, 0, sizeof modes);
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, 2, (OG_U32)modes, esp);
    CHECK(rc == OG_OK && modes[0].length == 48 && modes[0].width == 1024 &&
          modes[0].bytesPerLine == 4096 && modes[0].vramPhys == 0xE0000000UL && modes[1].length == 0,
          "QUERYMODES data (the configured mode, and only it)");
    printf("INFO  sizeof(ModeInfo)=%u sizeof(Caps)=%u\n", (unsigned)sizeof(OG_ModeInfo), (unsigned)sizeof(OG_Caps));
    CHECK(sizeof(OG_ModeInfo) == 48 && sizeof(OG_Caps) == 12 && sizeof(OG_PaletteInfo) == 20 &&
          sizeof(OG_ReqIn) == 16 && sizeof(OG_MemInfo) == 16, "structure sizes match SPEC 9");

    id = modes[0].modeId;
    rc = og_syscall4((void *)entry, 100, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_OK, "SETMODE known id");
    id = 99;
    rc = og_syscall4((void *)entry, 100, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "SETMODE unknown id -> BAD_PARAM");

    rc = og_syscall4((void *)entry, 100, OG_CMD_PALETTE, 0, 0, esp);
    CHECK(rc == OG_UNSUPPORTED, "PALETTE without palettised mode -> UNSUPPORTED");

    for (c = 0; c < 25; c++) {
        OG_U32 want;
        if (c == OG_CMD_INIT || c == OG_CMD_INITPROC || c == OG_CMD_TERM || c == OG_CMD_TERMPROC ||
            c == OG_CMD_QUERYCAPS || c == OG_CMD_QUERYMODES || c == OG_CMD_SETMODE ||
            c == OG_CMD_PALETTE || c == OG_CMD_EVENT)
            continue;
        if (c == 8 || c == 9 || c == 10 || c == 11 || c == 12 || c == 17 || c == 18 || c == 20)
            want = OG_SIMULATE;
        else
            want = OG_UNSUPPORTED;
        rc = og_syscall4((void *)entry, 100, c, 0, 0, esp);
        if (rc != want) { printf("FAIL  command %lu returned %lu, wanted %lu\n", c, rc, want); fails++; }
    }
    printf("INFO  dispatch policy table checked for commands 8-24\n");

    memset(&pp, 0, sizeof pp);
    if (initproc) {
        rc = og_syscall4((void *)entry, 100, OG_CMD_INITPROC, 0, (OG_U32)&pp, esp);
        printf("INFO  INITPROC rc=%lu vramVirt=%08lX\n", rc, pp.vramVirt);
        CHECK(rc == OG_OK && pp.vramVirt != 0, "INITPROC maps the framebuffer");
        rc = og_syscall4((void *)entry, 100, OG_CMD_TERMPROC, 0, 0, esp);
        CHECK(rc == OG_OK, "TERMPROC");
    } else {
        printf("INFO  INITPROC skipped (use -p)\n");
    }
    rc = og_syscall4((void *)entry, 100, OG_CMD_TERM, 0, 0, esp);
    CHECK(rc == OG_OK, "TERM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_ERROR, "after TERM, commands are refused");
}

/* Bad and missing arguments, bad ids, re-INIT, per-process mapping. Needs a good OPENGRADD_FB. */
static void t_robust(const char *name)
{
    HMODULE h = 0;
    char err[128];
    PFN entry = 0;
    OG_U32 esp[2], rc, sel, id, i;
    OG_InitIn in;
    OG_InitOut out;
    OG_InitProcOut pp1, pp2;
    static const OG_U32 oddCmds[] = { 21, 22, 100, 255, 0xFFFFFFFFUL };

    printf("-- robustness: %s.DLL\n", name);
    if (DosLoadModule((PSZ)err, sizeof err, (PSZ)name, &h) ||
        DosQueryProcAddr(h, 0, "HWEntry", &entry)) { CHECK(0, "load"); return; }
    memset(&in, 0, sizeof in); in.length = sizeof in;
    memset(&out, 0, sizeof out);

    rc = og_syscall4((void *)entry, 100, OG_CMD_INIT, (OG_U32)&in, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "INIT without an output block -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYCAPS, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR, "any command before INIT -> OG_ERROR");

    rc = og_syscall4((void *)entry, 100, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    CHECK(rc == OG_OK && out.classCount == 1, "INIT ok");

    rc = og_syscall4((void *)entry, 100, OG_CMD_INITPROC, 0, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "INITPROC without an output block -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYCAPS, 0, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "QUERYCAPS without an output block -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, 1, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "QUERYMODES without an output block -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "QUERYMODES without a selector -> BAD_PARAM");
    sel = 3;
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, (OG_U32)&sel, (OG_U32)&out, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "QUERYMODES selector 3 -> BAD_PARAM");
    sel = 0;
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYMODES, (OG_U32)&sel, (OG_U32)&out, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "QUERYMODES selector 0 -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_SETMODE, 0, 0, esp);
    CHECK(rc == OG_ERR_BAD_PARAM, "SETMODE without an id -> BAD_PARAM");
    rc = og_syscall4((void *)entry, 100, OG_CMD_PALETTE, 0, 0, esp);
    CHECK(rc == OG_UNSUPPORTED, "PALETTE without a block -> UNSUPPORTED");

    for (i = 0; i < sizeof oddCmds / sizeof oddCmds[0]; i++) {
        rc = og_syscall4((void *)entry, 100, oddCmds[i], 0, 0, esp);
        if (rc != OG_UNSUPPORTED) { printf("FAIL  command %lu -> %lu\n", oddCmds[i], rc); fails++; }
    }
    printf("INFO  invalid command ids 21, 22, 100, 255, 0xFFFFFFFF checked\n");
    rc = og_syscall4((void *)entry, 99, OG_CMD_QUERYCAPS, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR, "gid below the base -> OG_ERROR");
    rc = og_syscall4((void *)entry, 0xFFFFFFFFUL, OG_CMD_QUERYCAPS, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR, "gid 0xFFFFFFFF -> OG_ERROR");
    rc = og_syscall4((void *)entry, 101, OG_CMD_QUERYCAPS, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR, "gid above the last class -> OG_ERROR");

    /* a second INIT starts over */
    rc = og_syscall4((void *)entry, 200, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    CHECK(rc == OG_OK && out.classCount == 1, "second INIT (new base gid 200) ok");
    rc = og_syscall4((void *)entry, 100, OG_CMD_QUERYCAPS, 0, (OG_U32)&out, esp);
    CHECK(rc == OG_ERROR, "old base gid is refused after re-INIT");
    id = 1;
    rc = og_syscall4((void *)entry, 200, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_OK, "SETMODE works after re-INIT");

    /* per-process mapping: same pointer for the same process, works again after TERMPROC */
    memset(&pp1, 0, sizeof pp1); memset(&pp2, 0, sizeof pp2);
    rc = og_syscall4((void *)entry, 200, OG_CMD_INITPROC, 0, (OG_U32)&pp1, esp);
    CHECK(rc == OG_OK && pp1.vramVirt != 0 && pp1.length == 8, "INITPROC maps the framebuffer");
    rc = og_syscall4((void *)entry, 200, OG_CMD_INITPROC, 0, (OG_U32)&pp2, esp);
    CHECK(rc == OG_OK && pp2.vramVirt == pp1.vramVirt, "INITPROC again, same process: same pointer, no second mapping");
    rc = og_syscall4((void *)entry, 200, OG_CMD_TERMPROC, 0, 0, esp);
    CHECK(rc == OG_OK, "TERMPROC");
    rc = og_syscall4((void *)entry, 200, OG_CMD_TERMPROC, 0, 0, esp);
    CHECK(rc == OG_OK, "TERMPROC twice is harmless");
    rc = og_syscall4((void *)entry, 200, OG_CMD_INITPROC, 0, (OG_U32)&pp2, esp);
    CHECK(rc == OG_OK && pp2.vramVirt != 0, "INITPROC after TERMPROC maps again");
    og_syscall4((void *)entry, 200, OG_CMD_TERMPROC, 0, 0, esp);
    rc = og_syscall4((void *)entry, 200, OG_CMD_TERM, 0, 0, esp);
    CHECK(rc == OG_OK, "TERM");
}

/* The start-up note (SET OPENGRADD_LOG=file): lines written by the DLL during the tests above. */
static void t_note(void)
{
    const char *path = getenv("OPENGRADD_LOG");
    static char text[4096];
    FILE *f;
    size_t n;

    printf("-- start-up note file\n");
    if (!path) { printf("INFO  OPENGRADD_LOG not set, skipped\n"); return; }
    f = fopen(path, "rb");
    CHECK(f != 0, "note file exists");
    if (!f) return;
    n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    printf("INFO  note file (%u bytes):\n%s", (unsigned)n, text);
    CHECK(strstr(text, "ok, classes=1") != 0, "note: INIT ok");
    CHECK(strstr(text, "lock code=") != 0, "note: code and data lock results");
    CHECK(strstr(text, "SETMODE id=00000001 rc=00000000") != 0, "note: SETMODE");
    CHECK(strstr(text, "INITPROC pid=") != 0, "note: INITPROC mapping");
}

/* Chain test without touching the display: filter in front of the example GRADD. */
static void t_chain(void)
{
    HMODULE hf = 0, he = 0;
    char err[128];
    PFN f = 0, e = 0;
    OG_U32 esp[2], rc, count = 0, id = 1;
    OG_InitIn in; OG_InitOut out; OG_Caps caps; OG_ModeInfo modes[8]; OG_InitProcOut pp;

    printf("-- chain: OGFILTER in front of OGEXAMPL (log: see OG_LOG)\n");
    { ULONG lrc = DosLoadModule((PSZ)err, sizeof err, "OGFILTER", &hf); if (lrc) printf("DosLoadModule OGFILTER rc=%lu (%s)\n", lrc, err); CHECK(lrc == 0, "load OGFILTER"); }
    CHECK(DosLoadModule((PSZ)err, sizeof err, "OGEXAMPL", &he) == 0, "load OGEXAMPL");
    if (!hf || !he) return;
    DosQueryProcAddr(hf, 0, "HWEntry", &f);
    DosQueryProcAddr(he, 0, "HWEntry", &e);
    if (!f || !e) { CHECK(0, "entries"); return; }
    /* VMAN inits every GRADD itself: example first (gid 100), then the filter (gid 200) */
    memset(&in, 0, sizeof in); in.length = sizeof in;
    memset(&out, 0, sizeof out);
    rc = og_syscall4((void *)e, 100, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    CHECK(rc == OG_OK, "INIT example directly");
    in.chained = (OG_ENTRY_FN)e;
    memset(&out, 0, sizeof out);
    rc = og_syscall4((void *)f, 200, OG_CMD_INIT, (OG_U32)&in, (OG_U32)&out, esp);
    CHECK(rc == OG_OK && out.classCount == 1 && esp[0] - esp[1] == 16, "INIT through filter");
    memset(&caps, 0, sizeof caps);
    rc = og_syscall4((void *)f, 100, OG_CMD_QUERYCAPS, 0, (OG_U32)&caps, esp);
    CHECK(rc == OG_OK && caps.className && !strcmp(caps.className, "Base Function"), "QUERYCAPS through filter");
    rc = og_syscall4((void *)f, 100, OG_CMD_QUERYMODES, 1, (OG_U32)&count, esp);
    CHECK(rc == OG_OK && count == 1, "QUERYMODES count through filter");
    memset(modes, 0, sizeof modes);
    rc = og_syscall4((void *)f, 100, OG_CMD_QUERYMODES, 2, (OG_U32)modes, esp);
    CHECK(rc == OG_OK && modes[0].width == 1024, "QUERYMODES data through filter");
    rc = og_syscall4((void *)f, 100, OG_CMD_SETMODE, (OG_U32)&id, 0, esp);
    CHECK(rc == OG_OK, "SETMODE through filter");
    memset(&pp, 0, sizeof pp);
    rc = og_syscall4((void *)f, 100, OG_CMD_INITPROC, 0, (OG_U32)&pp, esp);
    CHECK(rc == OG_OK && pp.vramVirt, "INITPROC through filter");
    rc = og_syscall4((void *)f, 100, OG_CMD_BITBLT, 0, 0, esp);
    CHECK(rc == OG_SIMULATE, "BITBLT through filter -> SIMULATE");
    rc = og_syscall4((void *)f, 100, OG_CMD_REQUESTHW, 0, 0, esp);
    CHECK(rc == OG_UNSUPPORTED, "REQUESTHW through filter -> UNSUPPORTED (as the example does)");
    rc = og_syscall4((void *)f, 200, OG_CMD_QUERYCAPS, 0, (OG_U32)&caps, esp);
    CHECK(rc == OG_OK && caps.className && !strcmp(caps.className, "Base Filter Class"), "own class answered by the filter");
    og_syscall4((void *)f, 100, OG_CMD_TERMPROC, 0, 0, esp);
    og_syscall4((void *)f, 100, OG_CMD_TERM, 0, 0, esp);
}

/* VHLockMem return values for different kinds of memory (diagnostic, SPEC T11-style). */
static char lkBss[8192];
static char lkData[4096] = { 1 };

static void lk_try(const char *what, void *p, OG_U32 len)
{
    OG_U32 r0, r1, r0b;

    if (!p) { printf("%-28s (no block)\n", what); return; }
    r0 = og_VHLockMem(p, len, 0);
    r0b = og_VHLockMem(p, len, 0);
    r1 = og_VHLockMem(p, len, 1);
    printf("%-28s addr %08lX len %5lu  flag0 %08lX again %08lX  flag1 %08lX\n", what, (OG_U32)p, len, r0, r0b, r1);
}

static void t_lock(void)
{
    char stk[256];
    PVOID dm = 0;
    void *heap;

    printf("-- VHLockMem on different memory (rc values; nothing is unlocked)\n");
    if (!og_vman_load()) { printf("FAIL  cannot load VMAN\n"); return; }
    memset(stk, 1, sizeof stk);
    heap = og_VHAllocMem(8192);
    lk_try("VHAllocMem heap", heap, 8192);
    lk_try("VHAllocMem heap (4096)", heap, 4096);
    if (DosAllocMem(&dm, 8192, PAG_COMMIT | PAG_READ | PAG_WRITE) == 0) { ((char *)dm)[0] = 1; lk_try("DosAllocMem", dm, 8192); }
    lk_try("static BSS array", lkBss, sizeof lkBss);
    lk_try("static initialised data", lkData, sizeof lkData);
    lk_try("stack block", stk, sizeof stk);
    lk_try("code (this function)", (void *)t_lock, 256);
}

int main(int argc, char **argv)
{
    int i, p = 0;
    const char *what = argc > 1 ? argv[1] : "all";

    for (i = 1; i < argc; i++) if (!strcmp(argv[i], "-p")) p = 1;
    if (!strcmp(what, "wrap") || !strcmp(what, "all")) t_wrap();
    if (!strcmp(what, "pci") || !strcmp(what, "all")) t_pci();
    if (!strcmp(what, "conf") || !strcmp(what, "all")) t_conf();
    if (!strcmp(what, "initfail")) t_initfail(argc > 2 ? argv[2] : "OGEXAMPL");
    if (!strcmp(what, "dll")) { t_dll(argc > 2 ? argv[2] : "OGEXAMPL", p); if (p) t_note(); }
    if (!strcmp(what, "robust")) t_robust(argc > 2 ? argv[2] : "OGEXAMPL");
    if (!strcmp(what, "chain")) t_chain();
    if (!strcmp(what, "lock")) t_lock();
    if (!strcmp(what, "all")) t_dll("OGEXAMPL", 0);
    DosSleep(500);   /* let the filter DLL's writer thread drain its ring */
    printf("== %d failure(s)\n", fails);
    return fails;
}
