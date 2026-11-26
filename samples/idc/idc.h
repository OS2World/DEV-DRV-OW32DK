/*
 * idc.h - the interface between the two drivers of the inter-device-driver communication (IDC) sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The OS/2 reference leaves the IDC calling convention to the drivers.  This sample's convention:
 *   - the caller loads DS with the provider's data selector (from AttachDD) and makes a far call to its IDC entry;
 *   - ES:BX points to a struct idc_request in the caller's data segment (a GDT selector);
 *   - the entry keeps all registers except AX, which returns 0 (done) or 1 (unknown operation or failure);
 *   - results are written into the request.
 * It is called from task time in ring 0 only.
 */
#ifndef OW32IDC_H_INCLUDED
#define OW32IDC_H_INCLUDED

#define IDC_PROVIDER_NAME   "OW32IDC$"      /* the provider's device name (8 characters) */

#define IDC_PING        1       /* result = arg + 1, computed by the provider's 32-bit core          */
#define IDC_SUM         2       /* result = sum of len bytes at buffer (16:16)                       */
#define IDC_CALLS       3       /* result = calls the provider's core has served                     */

struct idc_request {
    unsigned short op;
    unsigned short len;
    unsigned long  arg;
    unsigned long  buffer;      /* 16:16                                                             */
    unsigned long  result;
};

/* the IOCtl interface of the client device OW32CLI$ (generic IOCtl) */
#define CLI_CATEGORY    0xA8
#define CLI_DIRECT      0x01    /* the client's 16-bit code calls the provider                       */
#define CLI_NESTED      0x02    /* the client's 32-bit core goes down to 16-bit and calls the provider */
#define CLI_ATTACH_BAD  0x03    /* AttachDD of a driver that does not exist (must fail)              */

#define CLI_MAX_BYTES   1024

struct cli_in  { unsigned long arg; unsigned char bytes[CLI_MAX_BYTES]; };
struct cli_out {
    unsigned long attachRc;     /* 0 if AttachDD found the provider                                   */
    unsigned long callRc;       /* 0 if all IDC calls returned 0                                      */
    unsigned long ping;         /* IDC_PING of arg                                                    */
    unsigned long sum;          /* IDC_SUM of the bytes                                               */
    unsigned long providerCalls;/* IDC_CALLS                                                          */
};

#endif
