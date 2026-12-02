/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#include "og.h"

static const char *const names[OG_CMD_COUNT] = {
    "INIT", "INITPROC", "TERM", "TERMPROC", "QUERYCAPS", "QUERYMODES", "SETMODE",
    "PALETTE", "BITBLT", "LINE", "MOVEPTR", "SETPTR", "SHOWPTR", "VRAM", "REQUESTHW",
    "EVENT", "EXTENSION", "BANK", "TEXT", "USERCAPS", "POLYGON"
};

const char *og_cmd_name(OG_U32 c)
{
    return c < OG_CMD_COUNT ? names[c] : "INVALID";
}
