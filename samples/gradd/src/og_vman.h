/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#ifndef OG_VMAN_H
#define OG_VMAN_H
#include "og.h"

/*
 * Register-convention wrappers for the VMAN helpers (SPEC 10.1).
 * Arguments are passed in EAX, EDX, ECX and ALSO pushed (arg 1 at lowest address);
 * the caller pops them.
 */
int    og_vman_load(void);                       /* 1 on success; resolves all helpers */
void  *og_VHAllocMem(OG_U32 bytes);              /* NULL on failure */
OG_U32 og_VHFreeMem(void *p);
OG_U32 og_VHPhysToVirt(OG_MemInfo *mi);
OG_U32 og_VHMapVRAM(OG_U32 phys, OG_U32 len, OG_U8 **ring3, OG_U8 **ring0);
OG_U32 og_VHGetVRAMInfo(OG_MemInfo *mi);
OG_U32 og_VHLockMem(void *p, OG_U32 len, OG_U32 isData);
OG_U32 og_VHSetMTRR(void *in, OG_U32 flag);

/* Test aid: call a system-linkage entry through a hand-written stub and report
 * the stack pointer before the pushes and after the call returns (before the
 * caller cleans up). before - after == 16 proves the callee did not pop. */
OG_U32 og_syscall4(void *fn, OG_U32 a, OG_U32 b, OG_U32 c, OG_U32 d, OG_U32 *espPair);

/* Pin the memory object containing addr (code: isData 0, data: 1). */
OG_U32 og_lock_image(const void *addr, OG_U32 isData, OG_U32 *outStart, OG_U32 *outLen);

/* Section 10.2: PCI through OEMHLP$. All return 0 on success. */
int og_pci_query(OG_U8 *mech, OG_U8 *major, OG_U8 *minor, OG_U8 *lastBus);
int og_pci_find_class(OG_U32 classCode, OG_U8 index, OG_U8 *bus, OG_U8 *devfunc);
int og_pci_find_device(OG_U16 vendor, OG_U16 device, OG_U8 index, OG_U8 *bus, OG_U8 *devfunc);
int og_pci_read(OG_U8 bus, OG_U8 devfunc, OG_U8 reg, OG_U8 size, OG_U32 *value);

/* ---- inline-assembly stubs (Open Watcom #pragma aux) ---- */
/*
 * Push the four arguments (arg 1 ends up at the lowest address), keep the first
 * three also in EAX/EDX/ECX, call through ESI, pop. The stack arguments are
 * harmless for helpers with fewer parameters because the caller removes them.
 */
extern OG_U32 og_regcall(void *fn, OG_U32 a, OG_U32 b, OG_U32 c, OG_U32 d);
#pragma aux og_regcall = \
    "push edi" \
    "push ecx" \
    "push edx" \
    "push eax" \
    "call esi" \
    "add esp,10h" \
    parm [esi] [eax] [edx] [ecx] [edi] \
    value [eax] \
    modify [eax ebx ecx edx esi edi];

/*
 * System-linkage call stub with stack bookkeeping. espPair[0] = ESP before the
 * pushes, espPair[1] = ESP right after the call returned.
 */
extern OG_U32 og_syscall4(void *fn, OG_U32 a, OG_U32 b, OG_U32 c, OG_U32 d, OG_U32 *espPair);
#pragma aux og_syscall4 = \
    "mov [ebx],esp" \
    "push edi" \
    "push ecx" \
    "push edx" \
    "push eax" \
    "call esi" \
    "mov [ebx+4],esp" \
    "add esp,10h" \
    parm [esi] [eax] [edx] [ecx] [edi] [ebx] \
    value [eax] \
    modify [eax ebx ecx edx esi edi];

#endif
