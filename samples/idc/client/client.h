/* client.h - between the two halves of the IDC client.  Copyright (c) 2026 OS2World.  BSD 3-clause license. */
#ifndef OW32IDC_CLIENT_H_INCLUDED
#define OW32IDC_CLIENT_H_INCLUDED

#define OP_NESTED    1      /* core: a0 = arg, a1 = number of bytes, a2 = 16:16 struct cli_out */

/* ow32_down: calls of the provider, made from 16-bit code for the core */
#define DOWN_PING    1
#define DOWN_SUM     2
#define DOWN_CALLS   3

#endif
