/*
 * ow32rt.h - OW32DK: a small C runtime for the 32-bit core (kit\ow32rt.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The core is built without the compiler's libraries, so these replace the few functions a driver usually wants.
 * They have an ow32_ prefix so that they never collide with the compiler's own names.  No globals, no allocation,
 * no kernel calls: they may be used at task time and at interrupt time.  Pointers are flat 32-bit pointers; use
 * KernCopyIn / KernCopyOut for a program's memory, not these.
 *
 * Link kit\ow32rt.c as one more 32-bit object, compiled with the core's flags plus -i=$(WATCOM)\h (for stdarg.h).
 */
#ifndef OW32RT_H_INCLUDED
#define OW32RT_H_INCLUDED

#include <stdarg.h>

void *ow32_memset(void *dst, int c, unsigned long n);
void *ow32_memcpy(void *dst, const void *src, unsigned long n);      /* the areas must not overlap */
void *ow32_memmove(void *dst, const void *src, unsigned long n);     /* the areas may overlap      */
int ow32_memcmp(const void *a, const void *b, unsigned long n);
unsigned long ow32_strlen(const char *s);
int ow32_strcmp(const char *a, const char *b);
int ow32_strncmp(const char *a, const char *b, unsigned long n);
char *ow32_strchr(const char *s, int c);
/* Copies at most size - 1 characters and always ends dst with a zero (if size > 0); returns strlen(src). */
unsigned long ow32_strlcpy(char *dst, const char *src, unsigned long size);

/*
 * A subset of snprintf: %d %i %u %x %X %p %s %c %%, the flags '-' and '0', a width, a precision for %s (both may be
 * '*'), and the length letters 'l' and 'h' (int and long are both 32 bits here).  No floating point, no 64 bits.
 * The result is always zero terminated if size > 0.  Returns the length the whole text needs, as C99 does.
 */
int ow32_vsnprintf(char *buf, unsigned long size, const char *fmt, va_list ap);
int ow32_snprintf(char *buf, unsigned long size, const char *fmt, ...);

#endif
