/*
 * ow32rt.c - OW32DK: a small C runtime for the 32-bit core, see ow32rt.h.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Plain C with no dependencies, so the same file is also compiled into an ordinary program to test it
 * (samples\kitsvc\test\rttest.c).
 */
#include "ow32rt.h"

void *ow32_memset(void *dst, int c, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;

    while (n--) *d++ = (unsigned char)c;
    return dst;
}

void *ow32_memcpy(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    while (n--) *d++ = *s++;
    return dst;
}

void *ow32_memmove(void *dst, const void *src, unsigned long n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    if (d <= s) {
        while (n--) *d++ = *s++;
    } else {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

int ow32_memcmp(const void *a, const void *b, unsigned long n)
{
    const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;

    for (; n; n--, x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

unsigned long ow32_strlen(const char *s)
{
    const char *p = s;

    while (*p) p++;
    return (unsigned long)(p - s);
}

int ow32_strncmp(const char *a, const char *b, unsigned long n)
{
    for (; n; n--, a++, b++) {
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        if (!*a) break;
    }
    return 0;
}

int ow32_strcmp(const char *a, const char *b)
{
    return ow32_strncmp(a, b, 0xFFFFFFFFUL);
}

char *ow32_strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (!*s) return 0;
    }
}

unsigned long ow32_strlcpy(char *dst, const char *src, unsigned long size)
{
    unsigned long len = ow32_strlen(src);

    if (size) {
        unsigned long n = len < size - 1 ? len : size - 1;
        ow32_memcpy(dst, src, n);
        dst[n] = 0;
    }
    return len;
}

/* ---- formatting ------------------------------------------------------------ */
struct out {
    char *buf;
    unsigned long size, len;
};

static void put(struct out *o, char c)
{
    if (o->size && o->len < o->size - 1) o->buf[o->len] = c;
    o->len++;
}

static void pad(struct out *o, char c, long n)
{
    while (n-- > 0) put(o, c);
}

/* one field: an optional sign, the text, padded to width */
static void field(struct out *o, const char *sign, const char *text, long len, long width, int left, int zero)
{
    long all = len + (sign ? 1 : 0);

    if (!left && !zero) pad(o, ' ', width - all);
    if (sign) put(o, *sign);
    if (!left && zero) pad(o, '0', width - all);
    while (len--) put(o, *text++);
    if (left) pad(o, ' ', width - all);
}

int ow32_vsnprintf(char *buf, unsigned long size, const char *fmt, va_list ap)
{
    struct out o;
    char digits[12];

    o.buf = buf;
    o.size = size;
    o.len = 0;
    while (*fmt) {
        int left = 0, zero = 0, upper = 0, negative = 0;
        long width = 0, precision = -1;
        unsigned long v, base;
        const char *text;
        long len;
        char c = *fmt++;

        if (c != '%') { put(&o, c); continue; }
        for (;; fmt++) {
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else break;
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) { left = 1; width = -width; }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        }
        if (*fmt == '.') {
            fmt++;
            precision = 0;
            if (*fmt == '*') { precision = va_arg(ap, int); fmt++; }
            else while (*fmt >= '0' && *fmt <= '9') precision = precision * 10 + (*fmt++ - '0');
        }
        while (*fmt == 'l' || *fmt == 'h') fmt++;
        c = *fmt;
        if (c) fmt++;
        switch (c) {
        case 'c':
            digits[0] = (char)va_arg(ap, int);
            field(&o, 0, digits, 1, width, left, 0);
            continue;
        case 's':
            text = va_arg(ap, const char *);
            if (!text) text = "(null)";
            for (len = 0; (precision < 0 || len < precision) && text[len]; len++) ;
            field(&o, 0, text, len, width, left, 0);
            continue;
        case 'd':
        case 'i':
            v = (unsigned long)va_arg(ap, int);
            if (v & 0x80000000UL) { negative = 1; v = 0UL - v; }
            v &= 0xFFFFFFFFUL;
            base = 10;
            break;
        case 'u':
            v = va_arg(ap, unsigned int);
            base = 10;
            break;
        case 'X':
            upper = 1;
            /* fall through */
        case 'x':
            v = va_arg(ap, unsigned int);
            base = 16;
            break;
        case 'p':
            v = (unsigned long)va_arg(ap, void *);
            base = 16;
            width = 8;
            zero = 1;
            left = 0;
            break;
        case '%':
            put(&o, '%');
            continue;
        default:                                /* unknown: show it, so that the mistake is seen */
            put(&o, '%');
            if (c) put(&o, c);
            continue;
        }
        len = 0;
        do {
            unsigned long d = v % base;
            digits[sizeof digits - 1 - len] = (char)(d < 10 ? '0' + d : (upper ? 'A' : 'a') + d - 10);
            len++;
            v /= base;
        } while (v);
        field(&o, negative ? "-" : 0, digits + sizeof digits - len, len, width, left, zero && !left);
    }
    if (o.size) o.buf[o.len < o.size - 1 ? o.len : o.size - 1] = 0;
    return (int)o.len;
}

int ow32_snprintf(char *buf, unsigned long size, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = ow32_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
