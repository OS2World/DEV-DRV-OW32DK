/*
 * pcnet.h - the AMD PCnet-PCI II (Am79C970A) registers and descriptors used by the core of the PCnet network sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * Register facts: AMD's Am79C970A data sheet (publication 19436).
 */
#ifndef PCNET_H_INCLUDED
#define PCNET_H_INCLUDED

#define PCNET_VENDOR     0x1022
#define PCNET_DEVICE     0x2000

/* I/O offsets in word I/O mode (the mode after a reset) */
#define IO_APROM         0x00           /* 16 bytes: the first six are the station address                 */
#define IO_RDP           0x10           /* data of the CSR selected by RAP                                 */
#define IO_RAP           0x12
#define IO_RESET         0x14           /* reading it resets the chip                                      */
#define IO_BDP           0x16           /* data of the BCR selected by RAP                                 */

#define CSR0_INIT        0x0001
#define CSR0_STRT        0x0002
#define CSR0_STOP        0x0004
#define CSR0_TDMD        0x0008
#define CSR0_IENA        0x0040         /* interrupt enable: the card drives its INTA line                 */
#define CSR0_INTR        0x0080         /* an interrupt is pending (read only)                             */
#define CSR0_IDON        0x0100         /* write ONE to clear                                              */
#define CSR0_TINT        0x0200         /* a transmit completed                                            */
#define CSR0_RINT        0x0400         /* a receive completed                                             */
#define CSR0_MISS        0x1000         /* a frame was lost: no receive descriptor                         */
#define CSR0_FLAGS       0x7F00         /* IDON, TINT, RINT, MERR, MISS, CERR, BABL: write ONE to clear     */

#define CSR4_DMAPLUS     0x4000         /* keep bus mastership for a whole burst (PCI)                     */
#define CSR4_APAD_XMT    0x0800         /* pad short frames to 64 bytes including the FCS                  */
#define BCR20_SWSTYLE2   0x0002         /* 32-bit structures, the "PCnet-PCI" descriptor layout            */

/* descriptors, SWSTYLE = 2 (four 32-bit words): [0] buffer address, [1] status and length, [2] status or count */
#define MD1_OWN          0x80000000UL
#define MD1_ERR          0x40000000UL
#define TMD1_ADD_FCS     0x20000000UL
#define MD1_STP          0x02000000UL
#define MD1_ENP          0x01000000UL
#define MD1_ONES         0x0000F000UL   /* four bits that must be written as ONEs                          */
#define MD1_BCNT         0x00000FFFUL   /* two's complement of the buffer size                             */

/* PCI command register */
#define PCI_CMD_IO       0x0001
#define PCI_CMD_MASTER   0x0004

#endif
