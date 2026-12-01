/*
 * dma.h - the PCI and DMA sample: shared by the 16-bit part (dma16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * A test driver for the AMD PCnet-PCI II controller (Am79C970A), used here as a spare device in a virtual machine.
 * Register facts: AMD's Am79C970A data sheet (publication 19436).  It is NOT a network driver.
 */
#ifndef OW32DMA_H_INCLUDED
#define OW32DMA_H_INCLUDED

#include "ow32dk.h"

#define PCNET_VENDOR     0x1022
#define PCNET_DEVICE     0x2000
#define PCNET_PARTID     0x2621         /* the chip's own part number in CSR88 and CSR89                   */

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
#define CSR0_TXON        0x0010
#define CSR0_RXON        0x0020
#define CSR0_IDON        0x0100         /* write ONE to clear                                              */
#define CSR0_IENA        0x0040         /* interrupt enable: the card drives its INTA line                 */
#define CSR0_INTR        0x0080         /* an interrupt is pending (read only: the OR of the flags below)  */
#define CSR0_TINT        0x0200         /* a transmit completed                                            */
#define CSR0_RINT        0x0400         /* a receive completed                                             */
#define CSR0_FLAGS       0x7F00         /* IDON, TINT, RINT, MERR, MISS, CERR, BABL: write ONE to clear     */
#define CSR0_ERR         0x8000

#define CSR4_APAD_XMT    0x0800         /* pad short frames to 64 bytes including the FCS                  */
#define BCR20_SWSTYLE2   0x0002         /* 32-bit structures, the "PCnet-PCI" descriptor layout            */

/* MODE (the init block's copy of CSR15): LOOP | INTL | MENDECL = internal loopback without MENDEC: what the
   card sends comes straight back into its receiver, nothing reaches the network */
#define MODE_LOOPBACK    0x0444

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

/* core_dispatch */
#define OP_PROBE     1      /* find the card and reset it; a0 = user data 16:16, a1 = length               */
#define OP_DMATEST   2      /* one frame through the card's internal loopback; a0, a1 as above;
                               a2 = 1: use the card's interrupt instead of polling, a3 = result of SETIRQ   */
#define OP_IRQPREP   3      /* step 3: find the card, save the stack selector for interrupts; returns the
                               PCI interrupt line, or 0xFFFFFFFF                                           */
#define OP_IRQ       20     /* core_interrupt: the card's interrupt (interrupt time)                       */

/* the IOCtl interface of the device OW32DMA$ (generic IOCtl) */
#define DMA_CATEGORY     0xAB
#define DMA_PROBE        0x01   /* data: struct ow32_dmaprobe                                              */
#define DMA_TEST         0x02   /* data: struct ow32_dmatest, the card is polled                           */
#define DMA_TEST_IRQ     0x03   /* the same, but the card's interrupt is used (step 3)                     */

/* stages of OP_DMATEST that can fail (struct ow32_dmatest.stage) */
#define ST_OK            0
#define ST_NO_CARD       1
#define ST_NO_IO         2
#define ST_ALLOC         3
#define ST_INIT_TIMEOUT  4      /* the card did not finish reading the init block (IDON)                   */
#define ST_DMA_TIMEOUT   5      /* the descriptors were not handed back                                    */
#define ST_COMPARE       6      /* a frame came back but it is not the one sent                            */
#define ST_BUSY          7
#define ST_BAD_ARG       8
#define ST_NO_IRQ        9      /* the frame went through but no interrupt was counted                     */

#define TEST_MIN_FRAME   60     /* without the FCS */
#define TEST_MAX_FRAME   1514

struct ow32_dmaprobe {
    unsigned long found;            /* 1 if a PCnet card was found                                          */
    unsigned long bus, dev, fn;
    unsigned long classRev;         /* class, subclass, interface, revision                                 */
    unsigned long command;          /* PCI command register                                                 */
    unsigned long ioBase;
    unsigned long irqLine, irqPin;
    unsigned long ioUsable;         /* 1: I/O decoding is on and BAR0 is an I/O address; only then the rest */
    unsigned long aprom[4];         /* the 16 bytes of the address PROM                                     */
    unsigned long csr0;             /* after the reset: the STOP bit must be set                            */
    unsigned long csr88, csr89;     /* chip identification, low and high half                               */
    unsigned long partId, version;  /* decoded from them                                                    */
};

/* DMA_TEST: the first two fields go in, the rest comes out */
struct ow32_dmatest {
    unsigned long frameLen;         /* in: 60 to 1514 bytes, without the FCS                                */
    unsigned long seed;             /* in: changes the data of the frame                                    */
    unsigned long mode;             /* in: CSR15 value for the init block, 0 = MODE_LOOPBACK                */
    unsigned long stage;            /* ST_OK or the stage that failed                                       */
    unsigned long physBase;         /* physical address of the DMA block                                    */
    unsigned long csrInit, csrEnd;  /* CSR0 after the init block was read, and after the test (STOP set)    */
    unsigned long txStatus;         /* the transmit descriptor's second word after the card gave it back    */
    unsigned long txStatus2;        /* its third word (error bits)                                          */
    unsigned long rxStatus;         /* the receive descriptor's second word                                 */
    unsigned long rxCount;          /* bytes the card stored: the frame plus its 4-byte FCS                 */
    unsigned long diffAt;           /* offset of the first byte that differs, or 0xFFFFFFFF                 */
    unsigned long masterWas;        /* bus mastering was on before the test (1) or was turned on by it (0)  */
    unsigned long polls;            /* polls until the descriptors came back                                */
    unsigned long csrRun;           /* CSR0 as the test ended, before the card was stopped                  */
    unsigned long csr4, csr15, csr58;   /* read back                                                        */
    unsigned long rdra, crda, crba; /* receive ring base, current receive descriptor, its buffer (CSR24-29)  */
    unsigned long rx1Status;        /* the second receive descriptor's status word                          */
    unsigned long rxWord0, rxWord1; /* first dwords of the two receive buffers (0xEEEEEEEE = untouched)     */
    unsigned long pciCmd;           /* the PCI command register read back while the test ran                */
    unsigned long useIrq;           /* out: 1 = the test used the card's interrupt, 0 = it polled           */
    unsigned long irqLine, irqRc;   /* out: the PCI interrupt line, and the result of SETIRQ (0 = good)     */
    unsigned long irqCalls, irqTint, irqRint, irqOther;  /* out: calls of the handler for this card, and the
                                                             flags it found                              */
    unsigned long irqCsr;           /* out: the last CSR0 the handler saw                                   */
    unsigned long irqAsked;         /* out: how often the handler was entered at all (card's or not)        */
};

#endif
