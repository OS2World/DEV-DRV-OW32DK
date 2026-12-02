/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#ifndef OG_FBCONF_H
#define OG_FBCONF_H
#include "og.h"

/*
 * Static framebuffer description from configuration (SPEC 11):
 *
 *     OPENGRADD_FB=phys,width,height,bpp,stride[,format]
 *
 * phys     physical address of the framebuffer (decimal or 0x hex), not 0
 * width    pixels, 1..16384          height   lines, 1..16384
 * bpp      15, 16, 24 or 32 (8 needs palette support, which this backend does not have)
 * stride   bytes per scan line, at least width * bytes per pixel, at most 262144
 * format   optional 4-character pixel-format code; default by bpp: 15 R555, 16 R565,
 *          24 BGR3, 32 RGB4. Which code is right for 24 and 32 bpp is open (SPEC T7).
 * Spaces around fields are allowed. Anything else is rejected.
 */
#define OG_FB_ENVNAME "OPENGRADD_FB"
#define OG_FB_MODEID  1

/* Parser results. */
#define OG_FBE_OK      0
#define OG_FBE_MISSING 1   /* NULL or empty string */
#define OG_FBE_SYNTAX  2   /* wrong number of fields or not a number */
#define OG_FBE_PHYS    3
#define OG_FBE_SIZE    4   /* width or height */
#define OG_FBE_BPP     5
#define OG_FBE_STRIDE  6
#define OG_FBE_FORMAT  7   /* not a known code, or does not fit bpp */
#define OG_FBE_RANGE   8   /* framebuffer would end above 4 GB */

/* Parse `text` into *mode. On any error *mode is left unchanged. */
int og_fb_parse(const char *text, OG_ModeInfo *mode);

#endif
