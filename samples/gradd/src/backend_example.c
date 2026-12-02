/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
/*
 * Example backend: "static framebuffer from configuration" (SPEC 11).
 *
 * It programs no hardware. It describes a linear framebuffer that something else has
 * already set up, taken from the environment variable OPENGRADD_FB (format: og_fbconf.h),
 * and accepts that one mode (SPEC 6.5, "adopt a mode that is already set"). It is only
 * usable where such a framebuffer really is live; it cannot leave a text mode.
 *
 * A real hardware backend replaces this file: implement probe() (find the device, e.g.
 * with og_pci_find_class), modes() (build the list from what the hardware reports) and
 * setmode() (program the hardware), and define `const OG_Backend og_backend`.
 */
#define INCL_DOSMISC
#include <os2.h>
#include "og.h"
#include "og_fbconf.h"

static OG_ModeInfo mode;
static OG_U32 haveMode;

/* Called by the core during INIT. No usable setting -> "no hardware" -> INIT fails. */
static int fb_probe(void)
{
#ifdef OG_EXAMPLE_FAIL
    return 0;           /* deliberately failing INIT (test aid for T4) */
#else
    PSZ value = 0;

    haveMode = 0;
    if (DosScanEnv(OG_FB_ENVNAME, &value) != 0) return 0;
    if (og_fb_parse((const char *)value, &mode) != OG_FBE_OK) return 0;
    haveMode = 1;
    return 1;
#endif
}

static OG_U32 fb_modes(const OG_ModeInfo **list)
{
    *list = &mode;
    return haveMode;
}

static OG_U32 fb_setmode(OG_U32 id)
{
    /* nothing to program: the mode is already set */
    return (haveMode && id == OG_FB_MODEID) ? OG_OK : OG_ERR_BAD_PARAM;
}

const OG_Backend og_backend = { "static-fb", fb_probe, fb_modes, fb_setmode, 0 };
