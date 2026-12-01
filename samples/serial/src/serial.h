/*
 * serial.h - the serial port sample: shared by the 16-bit part (ser16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * A small driver for a 16550 UART used through real hardware interrupts.  It is a test driver, not a replacement for
 * COM.SYS: do not load it on a port that another driver uses.
 */
#ifndef OW32SERIAL_H_INCLUDED
#define OW32SERIAL_H_INCLUDED

#include "ow32dk.h"

#define UART_BASE    0x3F8          /* COM1 */
#define UART_IRQ     4

/* operations of core_dispatch (task time) */
#define OP_OPEN      1      /* a0 = OPEN_* flags: program the chip, enable its interrupts                       */
#define OP_CLOSE     2      /* disable the chip's interrupts                                                  */
#define OP_SEND      3      /* a0 = user data 16:16, a1 = bytes -> bytes queued, or ERR_SEND                    */
#define OP_RECEIVE   4      /* a0 = user buffer 16:16, a1 = size, a2 = result record 16:16 (bytes received)     */
#define OP_STATS     5      /* a0 = user data 16:16, a1 = length, a2 = struct ow32_ser16 16:16                  */
/* operation of core_interrupt */
#define OP_ISETUP       30      /* OW32_INTERRUPT_SETUP, before the interrupt handler is set */
#define OP_UART_IRQ  20     /* returns 1 if the UART caused the interrupt, 0 if not                             */

/* the IOCtl interface of the device OW32SER$ (generic IOCtl) */
#define SER_CATEGORY     0xA7
#define SER_OPEN         0x01       /* parameter: one byte of OPEN_* flags                                        */
#define OPEN_LOOPBACK    0x01       /* the UART's internal loopback                                              */
#define OPEN_NO_FIFO     0x02       /* FIFOs off                                                                 */
#define OPEN_ONE_BYTE    0x04       /* one byte per "transmitter empty" interrupt                                */
#define SER_CLOSE        0x02
#define SER_SEND         0x03       /* parameter: the bytes; data: a ULONG, the number queued                    */
#define SER_RECEIVE      0x04       /* data: the received bytes; parameter: a ULONG, how many (out)             */
#define SER_STATS        0x05

/* state kept in the 16-bit data segment */
struct ow32_ser16 {
    unsigned long armed;            /* the interrupt is registered                       */
    unsigned long irqRc;            /* result of the last SetIRQ / UnSetIRQ              */
    unsigned long handlerCalls;     /* times the 16-bit handler ran                      */
    unsigned long claimed;          /* ... of which the interrupt was the UART's         */
};

struct ow32_serstats {
    struct ow32_ser16 s16;
    unsigned long irqs;             /* core_interrupt calls                              */
    unsigned long txIrqs;           /* "transmitter empty" events                        */
    unsigned long rxIrqs;           /* "data received" events                            */
    unsigned long lineIrqs;         /* line status events                                */
    unsigned long txBytes;          /* bytes written to the chip                         */
    unsigned long rxBytes;          /* bytes read from the chip                          */
    unsigned long overruns;         /* overrun errors reported by the chip               */
    unsigned long dropped;          /* bytes lost because the receive buffer was full    */
    unsigned long storms;           /* times the handler gave up and disabled the chip   */
    unsigned long txQueued;         /* bytes still waiting to be sent                    */
};

#endif
