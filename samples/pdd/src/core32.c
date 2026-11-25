/*
 * core32.c - the 32-bit core of OW32PDD.SYS (OW32DK sample).  Compiled with wcc386: flat model, cdecl, no run-time
 * library.  It is called by the thunk (ow32dk\thunk.asm) with flat addressing on the kernel's flat stack.
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#include "pdd.h"

#define ERR_FAILED   1

static unsigned long DoRead(struct ow32_call *c)
{
    static const char hello[] = "Hello from the OW32DK 32-bit core.\r\n";
    char *dst = (char *)OW32_FLAT(c->a[0]);
    unsigned long want = c->a[1], n = sizeof hello - 1, i;

    if (n > want) n = want;
    for (i = 0; i < n; i++)
        dst[i] = hello[i];
    return n;
}

static unsigned long DoWrite(struct ow32_call *c)
{
    const unsigned char *src = (const unsigned char *)OW32_FLAT(c->a[0]);
    struct ow32_stats *st = (struct ow32_stats *)OW32_FLAT(c->a[2]);
    unsigned long n = c->a[1], i, sum = 0;

    for (i = 0; i < n; i++)
        sum += src[i];
    st->writes++;
    st->bytesWritten += n;
    st->checksum += sum;
    return n;
}

static unsigned long DoGetInfo(struct ow32_call *c)
{
    struct ow32_info info;
    struct ow32_stats *st = (struct ow32_stats *)OW32_FLAT(c->a[2]);

    if (c->a[1] < sizeof info) return ERR_FAILED;
    info.signature = OW32_SIGNATURE;
    info.pointerSize = sizeof(void *);
    info.stats = *st;
    return KernCopyOut(OW32_FLAT(c->a[0]), &info, sizeof info) ? ERR_FAILED : 0;
}

static unsigned long DoUpper(struct ow32_call *c)
{
    char buf[128];
    unsigned long n = c->a[1], i;

    if (n > sizeof buf || c->a[3] < n) return ERR_FAILED;
    if (KernCopyIn(buf, OW32_FLAT(c->a[0]), n)) return ERR_FAILED;
    for (i = 0; i < n; i++)
        if (buf[i] >= 'a' && buf[i] <= 'z') buf[i] = (char)(buf[i] - 'a' + 'A');
    return KernCopyOut(OW32_FLAT(c->a[2]), buf, n) ? ERR_FAILED : 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    switch (op) {
    case OP_READ:    return DoRead(pcall);
    case OP_WRITE:   return DoWrite(pcall);
    case OP_GETINFO: return DoGetInfo(pcall);
    case OP_UPPER:   return DoUpper(pcall);
    }
    return ERR_FAILED;
}
