/* SPDX-License-Identifier: BSD-3-Clause */
/* Copyright (c) 2026, OpenGRADD contributors */
#ifndef OG_LOG_H
#define OG_LOG_H
#include "og.h"

#define OG_LINEMAX 600

typedef struct { int n; char buf[OG_LINEMAX]; } OG_Line;

void og_line_init(OG_Line *l);
void og_line_str(OG_Line *l, const char *s);
void og_line_hex(OG_Line *l, OG_U32 v, int digits);   /* digits 1..8 */
void og_line_dec(OG_Line *l, OG_U32 v);
/* Append a NUL-terminated string from foreign memory (checked readable, max n chars). */
void og_line_foreign_str(OG_Line *l, const char *p, int n);
/* Append "w0 w1 w2 w3" (hex dwords) from foreign memory if readable, else "<unreadable>". */
void og_line_dwords(OG_Line *l, const void *p, int count);
void og_line_flush(OG_Line *l);                        /* queue + CRLF for the log file */
/* Static line slots (no stack addresses; usable from ring 0) and a flush that never starts a thread. */
OG_Line *og_line_alloc(void);
void og_line_free(OG_Line *l);
void og_line_flush_nostart(OG_Line *l);

/* Write out everything queued (call from a safe context, e.g. a test program before exit). */
void og_log_drain(void);

/* 1 if [p, p+len) is readable user memory. */
int og_readable(const void *p, OG_U32 len);

#endif
