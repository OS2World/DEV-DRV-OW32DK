/*
 * core32.c - the 32-bit core of the USB client sample: decodes what the USB system told the driver.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The callbacks of the USB system run in contexts where the core must not be entered; they only store data in the
 * 16-bit data segment.  The core reads it at task time, from an IOCtl.
 */
#include "usb.h"

#define ERR_FAILED 1

static struct ow32_usbreport rep;       /* too big for the thunk stack */

static unsigned long Word(const unsigned char *p)
{
    return p[0] | ((unsigned long)p[1] << 8);
}

/* walk the configuration descriptors: count interfaces and endpoints (USB 2.0, 9.5, 9.6) */
static void DecodeConfig(const unsigned char *c, unsigned long len)
{
    unsigned long off = 0, total;

    if (len < 9 || c[1] != 2) return;
    total = Word(c + 2);
    if (total > len) total = len;
    while (off + 2 <= total && c[off] >= 2 && off + c[off] <= total) {
        if (c[off + 1] == 4 && c[off] >= 9) {                 /* interface */
            if (!rep.interfaces) rep.ifClass = ((unsigned long)c[off + 5] << 16) | ((unsigned long)c[off + 6] << 8) | c[off + 7];
            rep.interfaces++;
        } else if (c[off + 1] == 5 && c[off] >= 7) {          /* endpoint */
            if (rep.endpoints < 8)
                rep.ep[rep.endpoints] = c[off + 2] | ((unsigned long)c[off + 3] << 8) | (Word(c + off + 4) << 16);
            rep.endpoints++;
        }
        off += c[off];
    }
}

static unsigned long Report(struct ow32_call *call)
{
    const struct ow32_usb16 *s = (const struct ow32_usb16 *)OW32_FLAT(call->a[2]);
    const struct usb_devinfo_head *h;
    unsigned long i;

    if (call->a[1] < sizeof rep) return ERR_FAILED;
    for (i = 0; i < sizeof rep / 4; i++) ((unsigned long *)&rep)[i] = 0;
    rep.s = *s;
    rep.foundAt = 0xFFFFFFFFUL;
    if (rep.s.copied >= DEVINFO_HEAD) {
        h = (const struct usb_devinfo_head *)rep.s.info;
        rep.vid = h->descriptor.idVendor;
        rep.pid = h->descriptor.idProduct;
        rep.bcdUSB = h->descriptor.bcdUSB;
        rep.devClass = ((unsigned long)h->descriptor.bDeviceClass << 16) | ((unsigned long)h->descriptor.bDeviceSubClass << 8)
                       | h->descriptor.bDeviceProtocol;
        rep.maxPacket0 = h->descriptor.bMaxPacketSize0;
        rep.configs = h->descriptor.bNumConfigurations;
        for (i = 0; i + 4 <= rep.s.copied && i < 64; i++)
            if (Word(rep.s.info + i) == WANT_VID && Word(rep.s.info + i + 2) == WANT_PID) { rep.foundAt = i; break; }
        DecodeConfig(rep.s.info + DEVINFO_HEAD, rep.s.copied - DEVINFO_HEAD);
        if (rep.s.completions) {
            const unsigned char *d = (const unsigned char *)&h->descriptor;
            rep.transferMatches = 1;
            for (i = 0; i < 18; i++)
                if (rep.s.data[i] != d[i]) rep.transferMatches = 0;
        }
    }
    return KernCopyOut(OW32_FLAT(call->a[0]), &rep, sizeof rep) ? ERR_FAILED : 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    return op == OP_REPORT ? Report(pcall) : ERR_FAILED;
}
