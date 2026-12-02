/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/* Diagnostic: show why VMAN helper resolution fails. */
#define INCL_DOSMODULEMGR
#include <os2.h>
#include <stdio.h>

int main(void)
{
    HMODULE h = 0;
    char err[128] = "";
    PFN p = 0;
    ULONG rc;
    static const char *n[] = { "VHAllocMem", "VHMapVRAM", "VHSetMTRR", 0 };
    int i;

    rc = DosQueryModuleHandle("VMAN", &h);
    printf("DosQueryModuleHandle rc=%lu h=%lu\n", rc, (unsigned long)h);
    if (1) {
        rc = DosLoadModule((PSZ)err, sizeof err, "VMAN", &h);
        printf("DosLoadModule rc=%lu h=%lu err='%s'\n", rc, (unsigned long)h, err);
    }
    for (i = 0; n[i]; i++) {
        p = 0;
        rc = DosQueryProcAddr(h, 0, (PSZ)n[i], &p);
        printf("%s by name rc=%lu p=%p\n", n[i], rc, (void *)p);
    }
    p = 0; rc = DosQueryProcAddr(h, 2, 0, &p);
    printf("ordinal 2 rc=%lu p=%p\n", rc, (void *)p);
    return 0;
}
