/*
 * svc.h - the kit services sample OW32SVC.SYS: shared by the 16-bit part (svc16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef OW32SVC_H_INCLUDED
#define OW32SVC_H_INCLUDED

#include "ow32dk.h"

#define SVC_CATEGORY   0xAE
#define SVC_INFO       0x01     /* IOCtl: fill struct svc_info                    */
#define SVC_START1     0x02     /* IOCtl: timer every tick                        */
#define SVC_START8     0x03     /* IOCtl: timer every 8 ticks                     */
#define SVC_STOP       0x04     /* IOCtl: stop the timer                          */

#define OP_PROBE       1        /* a0 = 16:16 of the probe area (16 bytes in the data segment)          */
#define OP_INFO        2        /* a0 = user 16:16, a1 = length, a2 = file buffer 16:16, a3 = its bytes,
                                   a4 = DOS error of the read, a5 = result of the 16-bit check           */
#define OP_ISETUP      3        /* before the timer is started                                          */
#define OP_TICK        20       /* core_interrupt                                                        */

#define SVC_FILEMAX    1024

struct svc_info {
    unsigned long fileRc;       /* DOS error of the read at INIT (0 = read)                              */
    unsigned long fileBytes;
    unsigned long fileSum;      /* sum of the bytes, computed by the core                                */
    unsigned long ticks;        /* timer calls of the core                                               */
    unsigned long check16;      /* 1: the 16-bit part found its data through the address from the core   */
    unsigned long to16Inside;   /* the 16:16 address the core computed                                   */
    unsigned long to16Outside;  /* for a variable of the core (must be 0)                                */
    unsigned long to16Past;     /* for two bytes over the end of the segment (must be 0)                 */
    char text[160];             /* made with ow32_snprintf                                               */
};

#endif
