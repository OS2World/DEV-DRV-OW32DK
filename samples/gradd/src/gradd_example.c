/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#include "og.h"

/* The one exported function (SPEC 3). */
OG_U32 OG_API HWEntry(OG_U32 gid, OG_U32 command, void *pin, void *pout)
{
    return og_core_entry(gid, command, pin, pout);
}
