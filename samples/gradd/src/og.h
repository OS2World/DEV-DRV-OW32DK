/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#ifndef OG_H
#define OG_H

/* Own fixed-size types (32-bit flat model, Open Watcom). */
typedef unsigned long OG_U32;
typedef unsigned char OG_U8;
typedef unsigned short OG_U16;

/* The single entry point uses the system linkage (SPEC 2). */
#define OG_API __syscall
typedef OG_U32 (OG_API *OG_ENTRY_FN)(OG_U32 gid, OG_U32 command, void *pin, void *pout);

/* Return codes (SPEC 2). */
#define OG_OK                0
#define OG_SIMULATE          1
#define OG_UNSUPPORTED       2
#define OG_ERROR             3
#define OG_ERR_IN_BACKGROUND 4
#define OG_ERR_NO_HANDLE     5
#define OG_ERR_NOT_FOUND     6
#define OG_ERR_BAD_PARAM     7
#define OG_ERR_NO_MEMORY     8
#define OG_DISABLED          9
#define OG_ENABLED           10

/* Command ids (SPEC 5). */
#define OG_CMD_INIT        0
#define OG_CMD_INITPROC    1
#define OG_CMD_TERM        2
#define OG_CMD_TERMPROC    3
#define OG_CMD_QUERYCAPS   4
#define OG_CMD_QUERYMODES  5
#define OG_CMD_SETMODE     6
#define OG_CMD_PALETTE     7
#define OG_CMD_BITBLT      8
#define OG_CMD_LINE        9
#define OG_CMD_MOVEPTR     10
#define OG_CMD_SETPTR      11
#define OG_CMD_SHOWPTR     12
#define OG_CMD_VRAM        13
#define OG_CMD_REQUESTHW   14
#define OG_CMD_EVENT       15
#define OG_CMD_EXTENSION   16
#define OG_CMD_BANK        17
#define OG_CMD_TEXT        18
#define OG_CMD_USERCAPS    19
#define OG_CMD_POLYGON     20
#define OG_CMD_COUNT       21

/* QUERYMODES selectors, PALETTE flags, EVENT ids (SPEC 6, 7). */
#define OG_QM_COUNT   1
#define OG_QM_DATA    2
#define OG_PAL_READ   1
#define OG_PAL_WRITE  2
#define OG_EV_FOREGROUND 1
#define OG_EV_BACKGROUND 2
#define OG_EV_CHAININFO  3

/* Structures (SPEC 9). Only 32-bit fields: no padding. */
typedef struct { OG_U32 length; OG_ENTRY_FN chained; } OG_InitIn;      /* 8  */
typedef struct { OG_U32 length; OG_U32 classCount; } OG_InitOut;       /* 8  */
typedef struct { OG_U32 length; OG_U32 vramVirt; } OG_InitProcOut;     /* 8  */
typedef struct { OG_U32 length; const char *className; OG_U32 flags; } OG_Caps; /* 12 */

typedef struct {
    OG_U32 length;        /*  0 sizeof = 48 */
    OG_U32 modeId;        /*  4 */
    OG_U32 bpp;           /*  8 */
    OG_U32 width;         /* 12 */
    OG_U32 height;        /* 16 */
    OG_U32 refreshHz;     /* 20 */
    OG_U32 vramPhys;      /* 24 */
    OG_U32 apertureSize;  /* 28 */
    OG_U32 bytesPerLine;  /* 32 */
    OG_U32 pixelFormat;   /* 36 */
    OG_U32 totalVram;     /* 40 */
    OG_U32 colors;        /* 44 */
} OG_ModeInfo;

typedef struct { OG_U32 length, flags, start, count; void *entries; } OG_PaletteInfo; /* 20 */
typedef struct { OG_U32 length, event; void *data; } OG_EventIn;                      /* 12 */
typedef struct { OG_U32 length, flags, rectCount; void *rects; } OG_ReqIn;            /* 16 */
/* Post-mortem call trace, filled by the core with plain stores (ring-0 safe), written to a file by
   og_proc.c when OPENGRADD_TRACE is set. ent = (sequence << 8) | command; rc = 0xFFFFFFFF until it returned. */
typedef struct { OG_U32 n, cnt[24], ent[32], rc[32]; } OG_Trace;
extern OG_Trace og_trace;
void og_trace_start(void);

typedef struct OG_MemInfo {
    OG_U32 physAddr, length, virtAddr;
    struct OG_MemInfo *next;
} OG_MemInfo;                                                                          /* 16 */

/* Pixel-format four-character codes, first character in the lowest byte. */
#define OG_FOURCC(a,b,c,d) ((OG_U32)(unsigned char)(a) | ((OG_U32)(unsigned char)(b) << 8) | \
                            ((OG_U32)(unsigned char)(c) << 16) | ((OG_U32)(unsigned char)(d) << 24))
#define OG_PF_LUT8 OG_FOURCC('L','U','T','8')
#define OG_PF_R565 OG_FOURCC('R','5','6','5')
#define OG_PF_R555 OG_FOURCC('R','5','5','5')
#define OG_PF_RGB3 OG_FOURCC('R','G','B','3')
#define OG_PF_BGR3 OG_FOURCC('B','G','R','3')
#define OG_PF_RGB4 OG_FOURCC('R','G','B','4')
#define OG_PF_BGR4 OG_FOURCC('B','G','R','4')

#define OG_BASE_FUNCTION_NAME "Base Function"

/* ---- backend interface (SPEC 11): a hardware family implements these ---- */
typedef struct {
    const char *name;
    /* hardware discovery; return 1 if present (and fill internal state), else 0 */
    int    (*probe)(void);
    /* fixed mode list; returns count, *list stays valid and unchanged */
    OG_U32 (*modes)(const OG_ModeInfo **list);
    /* put hardware into the mode; OG_OK or an OG_ERR_* code */
    OG_U32 (*setmode)(OG_U32 modeId);
    /* optional (NULL if the backend has no palettised mode) */
    OG_U32 (*palette)(OG_PaletteInfo *pi);
} OG_Backend;

/* Every backend object defines exactly this one symbol; the link picks the backend. */
extern const OG_Backend og_backend;

/* ---- core ---- */
OG_U32 OG_API og_core_entry(OG_U32 gid, OG_U32 command, void *pin, void *pout);
const char *og_cmd_name(OG_U32 command);

/* Current process id (0 if unknown). */
OG_U32 og_pid(void);
OG_U32 og_tid(void);

#endif
