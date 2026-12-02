/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#define INCL_DOSMODULEMGR
#define INCL_DOSMEMMGR
#define INCL_DOSERRORS
#include <os2.h>
#include "og_vman.h"

static void *pfn[16];       /* indexed by the VMAN ordinal */
static int   loaded;

static const struct { const char *name; ULONG ord; } helpers[] = {
    { "VHAllocMem", 2 }, { "VHFreeMem", 3 }, { "VHPhysToVirt", 4 },
    { "VHGetVRAMInfo", 5 }, { "VHLockMem", 6 }, { "VHUnLockMem", 7 },
    { "VHMapVRAM", 8 }, { "VHSetMTRR", 14 }
};

int og_vman_load(void)
{
    HMODULE h = 0;
    char err[64];
    unsigned i;
    PFN p;

    if (loaded)
        return 1;
    /* DosQueryModuleHandle gave a handle that DosQueryProcAddr rejected (rc 6) when
     * VMAN was not already loaded by us; always load explicitly instead. */
    if (DosLoadModule((PSZ)err, sizeof err, "VMAN", &h) != 0)
        return 0;
    for (i = 0; i < sizeof helpers / sizeof helpers[0]; i++) {
        p = 0;
        if (DosQueryProcAddr(h, 0, (PSZ)helpers[i].name, &p) != 0 &&
            DosQueryProcAddr(h, helpers[i].ord, 0, &p) != 0)
            p = 0;
        pfn[i] = (void *)p;
    }
    loaded = 1;
    return pfn[0] != 0;
}

#define H_ALLOC 0
#define H_FREE  1
#define H_P2V   2
#define H_INFO  3
#define H_LOCK  4
#define H_MAP   6
#define H_MTRR  7

void *og_VHAllocMem(OG_U32 n)
{
    if (!pfn[H_ALLOC]) return 0;
    return (void *)og_regcall(pfn[H_ALLOC], n, 0, 0, 0);
}
OG_U32 og_VHFreeMem(void *p)
{
    if (!pfn[H_FREE]) return OG_ERROR;
    return og_regcall(pfn[H_FREE], (OG_U32)p, 0, 0, 0);
}
OG_U32 og_VHPhysToVirt(OG_MemInfo *mi)
{
    if (!pfn[H_P2V]) return OG_ERROR;
    return og_regcall(pfn[H_P2V], (OG_U32)mi, 0, 0, 0);
}
OG_U32 og_VHMapVRAM(OG_U32 phys, OG_U32 len, OG_U8 **r3, OG_U8 **r0)
{
    if (!pfn[H_MAP]) return OG_ERROR;
    return og_regcall(pfn[H_MAP], phys, len, (OG_U32)r3, (OG_U32)r0);
}
OG_U32 og_VHGetVRAMInfo(OG_MemInfo *mi)
{
    if (!pfn[H_INFO]) return OG_ERROR;
    return og_regcall(pfn[H_INFO], (OG_U32)mi, 0, 0, 0);
}
OG_U32 og_VHLockMem(void *p, OG_U32 len, OG_U32 isData)
{
    if (!pfn[H_LOCK]) return OG_ERROR;
    return og_regcall(pfn[H_LOCK], (OG_U32)p, len, isData, 0);
}
OG_U32 og_VHSetMTRR(void *in, OG_U32 flag)
{
    if (!pfn[H_MTRR]) return OG_ERROR;
    return og_regcall(pfn[H_MTRR], (OG_U32)in, flag, 0, 0);
}

/*
 * Find the page-aligned extent of the memory object that contains `addr` (walk back to
 * the start of the region, forward to its end) and pin it with VHLockMem. SPEC 10.1: a
 * vendor sample locks its data (TRUE) and its code (FALSE) once at first init.
 * Returns VHLockMem's rc (or 0xFFFF0000 + step on a local failure); outStart and outLen
 * report what was locked.
 */
OG_U32 og_lock_image(const void *addr, OG_U32 isData, OG_U32 *outStart, OG_U32 *outLen)
{
    ULONG cb = 0x10000000UL, fl = 0, cb2, fl2;
    OG_U32 s = (OG_U32)addr & ~0xFFFUL, e;

    *outStart = *outLen = 0;
    if (DosQueryMem((PVOID)s, &cb, &fl) != 0) return 0xFFFF0001UL;
    e = s + cb;
    for (;;) {
        if (s < 0x20000UL) break;
        cb2 = 0x10000000UL; fl2 = 0;
        if (DosQueryMem((PVOID)(s - 0x1000), &cb2, &fl2) != 0) break;
        if ((s - 0x1000) + cb2 != e || fl2 != fl) break;
        s -= 0x1000;
    }
    *outStart = s; *outLen = e - s;
    if (!og_vman_load()) return 0xFFFF0002UL;
    return og_VHLockMem((void *)s, e - s, isData);
}
