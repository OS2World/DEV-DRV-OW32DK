/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/*
 * fbprobe - READ-ONLY. Prints what is needed for SET OPENGRADD_FB on a machine that booted
 * with a firmware framebuffer:
 *   1. every VGA-class PCI display controller with its identifiers and base address registers
 *      (SPEC 10.2, OEMHLP$);
 *   2. with -i on an Intel controller: the primary-plane registers of pipe A (Skylake-style
 *      layout), read through VMAN's mapping helper.
 * Nothing is written to hardware, to memory or to disk.
 */
#define INCL_DOSFILEMGR
#define INCL_DOSDEVICES
#define INCL_DOSDEVIOCTL
#include <os2.h>
#include <i86.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/og.h"
#include "../src/og_vman.h"

static OG_U32 gVendor, gBar0, gBar2;       /* first display controller, for -i */

static void pci_list(void)
{
    OG_U8 bus, df;
    OG_U32 v, bar;
    int idx, rc, r;

    printf("== PCI display controllers (class 0x030000)\n");
    for (idx = 0; idx < 8; idx++) {
        rc = og_pci_find_class(0x030000UL, (OG_U8)idx, &bus, &df);
        if (rc) { if (!idx) printf("none found (rc %d)\n", rc); break; }
        printf("device %d: bus %u dev %u func %u\n", idx, bus, df >> 3, df & 7);
        if (!og_pci_read(bus, df, 0x00, 4, &v)) {
            printf("  vendor %04lX device %04lX\n", v & 0xFFFF, v >> 16);
            if (!idx) gVendor = v & 0xFFFF;
        }
        if (!og_pci_read(bus, df, 0x04, 4, &v)) printf("  command %04lX status %04lX\n", v & 0xFFFF, v >> 16);
        if (!og_pci_read(bus, df, 0x2C, 4, &v)) printf("  subsystem %04lX:%04lX\n", v & 0xFFFF, v >> 16);
        for (r = 0x10; r <= 0x24; r += 4) {
            if (og_pci_read(bus, df, (OG_U8)r, 4, &bar)) continue;
            if (!idx && r == 0x10) gBar0 = bar;
            if (!idx && r == 0x18) gBar2 = bar;
            if (bar) printf("  BAR%d = %08lX  (%s%s)\n", (r - 0x10) / 4, bar,
                            (bar & 1) ? "I/O" : "memory",
                            (bar & 1) ? "" : ((bar & 8) ? ", prefetchable" : ", non-prefetchable"));
        }
    }
}

/*
 * -i: primary plane of pipe A. A tiled plane cannot be used as a linear framebuffer.
 * PLANE_STRIDE is in 64-byte units for a linear plane; the surface address is an offset into
 * the graphics aperture (BAR2), so the CPU address is BAR2 + surface.
 */
static void intel_regs(void)
{
    OG_U8 *r3 = 0, *r0 = 0;
    volatile OG_U32 *reg;
    OG_U32 src, ctl, stride, size, surf, w, h, st, tiling, phys;

    printf("== Intel display registers (pipe A, plane 1)\n");
    if (gVendor != 0x8086 || !gBar0) { printf("not an Intel controller, skipped\n"); return; }
    if (!og_vman_load() || og_VHMapVRAM(gBar0 & ~0xFUL, 0x80000UL, &r3, &r0) || !r3) {
        printf("cannot map the register window\n");
        return;
    }
    reg = (volatile OG_U32 *)r3;
    src = reg[0x6001C / 4]; ctl = reg[0x70180 / 4]; stride = reg[0x70188 / 4];
    size = reg[0x70190 / 4]; surf = reg[0x7019C / 4];
    printf("PIPE_SRC_A     (6001C) = %08lX\n", src);
    printf("PLANE_CTL_1_A  (70180) = %08lX\n", ctl);
    printf("PLANE_STRIDE   (70188) = %08lX\n", stride);
    printf("PLANE_SIZE     (70190) = %08lX\n", size);
    printf("PLANE_SURF     (7019C) = %08lX\n", surf);
    w = (size & 0xFFFF) + 1;
    h = ((size >> 16) & 0xFFFF) + 1;
    st = (stride & 0x3FF) * 64UL;
    tiling = (ctl >> 10) & 7;
    printf("pipe source %lu x %lu; plane size %lu x %lu; stride %lu bytes; plane %s; tiling field %lu (%s); format field %lu\n",
           ((src >> 16) & 0x1FFF) + 1, (src & 0x1FFF) + 1, w, h, st,
           (ctl & 0x80000000UL) ? "enabled" : "DISABLED", tiling, tiling == 0 ? "linear" : "TILED", (ctl >> 24) & 15);
    phys = (gBar2 & ~0xFUL) + (surf & 0xFFFFF000UL);
    printf("aperture BAR2 = %08lX, surface offset %08lX -> framebuffer physical %08lX\n",
           gBar2 & ~0xFUL, surf & 0xFFFFF000UL, phys);
    if (tiling == 0 && (ctl & 0x80000000UL))
        printf("SUGGESTED:  SET OPENGRADD_FB=0x%08lX,%lu,%lu,32,%lu\n", phys, w, h, st);
    else
        printf("no usable linear plane found\n");
}

/* -s phys width height stride: read a few pixels of that framebuffer (reads only). */
static void sample(OG_U32 phys, OG_U32 w, OG_U32 h, OG_U32 stride)
{
    OG_U8 *r3 = 0, *r0 = 0;
    OG_U32 len = stride * h, x, y, i, distinct = 0, v, seen[64];
    OG_U32 xs[8], ys[8];

    printf("== sample framebuffer %08lX %lux%lu stride %lu\n", phys, w, h, stride);
    if (!og_vman_load() || og_VHMapVRAM(phys, len, &r3, &r0) || !r3) { printf("cannot map\n"); return; }
    xs[0] = 0;      ys[0] = 0;
    xs[1] = w - 1;  ys[1] = 0;
    xs[2] = w / 2;  ys[2] = h / 2;
    xs[3] = 0;      ys[3] = h - 1;
    xs[4] = w - 1;  ys[4] = h - 1;
    xs[5] = w / 4;  ys[5] = h / 4;
    xs[6] = 3 * w / 4; ys[6] = h / 4;
    xs[7] = w / 3;  ys[7] = 3 * h / 4;
    for (i = 0; i < 8; i++)
        printf("pixel (%4lu,%4lu) = %08lX\n", xs[i], ys[i], *(volatile OG_U32 *)(r3 + ys[i] * stride + xs[i] * 4));
    /* distinct values over a coarse grid: a blank or unmapped area has very few */
    for (y = 0; y < h; y += h / 8)
        for (x = 0; x < w; x += w / 8) {
            v = *(volatile OG_U32 *)(r3 + y * stride + x * 4);
            for (i = 0; i < distinct && seen[i] != v; i++) ;
            if (i == distinct && distinct < 64) seen[distinct++] = v;
        }
    printf("distinct pixel values on an 8x8 grid: %lu\n", distinct);
}

/* -S phys len: step through the area one dword per 4 KiB page, report non-white pages (reads only). */
static void scan(OG_U32 phys, OG_U32 len)
{
    OG_U8 *r3 = 0, *r0 = 0;
    OG_U32 off, v, nonwhite = 0, first = 0, last = 0, other = 0;

    printf("== scan %08lX length %lu\n", phys, len);
    if (!og_vman_load() || og_VHMapVRAM(phys, len, &r3, &r0) || !r3) { printf("cannot map\n"); return; }
    for (off = 0; off + 4 <= len; off += 4096) {
        v = *(volatile OG_U32 *)(r3 + off);
        if (v != 0x00FFFFFFUL && v != 0xFFFFFFFFUL) {
            if (!nonwhite) first = off;
            last = off; nonwhite++;
            if (nonwhite <= 6) printf("  offset %08lX = %08lX\n", off, v);
            if (v != 0) other++;
        }
    }
    printf("pages sampled %lu, not white %lu (not zero too: %lu), first %08lX last %08lX\n", len / 4096, nonwhite, other, first, last);
}

int main(int argc, char **argv)
{
    if (argc > 3 && argv[1][0] == '-' && argv[1][1] == 'S') {
        scan(strtoul(argv[2], 0, 0), strtoul(argv[3], 0, 0));
        return 0;
    }
    if (argc > 5 && argv[1][0] == '-' && argv[1][1] == 's') {
        sample(strtoul(argv[2], 0, 0), strtoul(argv[3], 0, 0), strtoul(argv[4], 0, 0), strtoul(argv[5], 0, 0));
        return 0;
    }
    pci_list();
    if (argc > 1 && argv[1][0] == '-' && argv[1][1] == 'i') intel_regs();
    return 0;
}
