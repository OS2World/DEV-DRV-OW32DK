/* pcn.h - shared between the 16-bit part, the 32-bit core and the status tool of the OW32DK PCnet network sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE. */
#ifndef PCN_H_INCLUDED
#define PCN_H_INCLUDED

#define NIC_MAX_FRAME   1514        /* Ethernet frame without the checksum                                */

/* core_dispatch operations (CALL32, task time) */
#define OP_SETUP        1           /* a[0] = 16:16 address of the mailbox; finds and initializes the card,
                                       fills mailbox.mac and mailbox.irq; returns 0 or an OPERR_ code      */
#define OP_GETSTATS     2           /* a[0] = caller's buffer, a[1] = its size, a[2] = the 16-bit counters */
#define OP_ABORT        3           /* the bind failed after OP_SETUP: stop the card, bus mastering off    */

/* core_interrupt operations (CALL32I, any time) */
#define OP_TX           20          /* the frame to send is in mailbox.tx; returns 1, or 0 (ring full)    */
#define OP_RXNEXT       21          /* copies the next received frame to mailbox.rx; returns its length    */
#define OP_START        22          /* start the card and let it interrupt: after SetIRQ                   */
#define OP_IRQ          23          /* the card's interrupt: returns 1 if it was the card's, else 0        */

/* the results of OP_SETUP */
#define OPERR_NO_CARD   2
#define OPERR_NO_IO     3
#define OPERR_NO_MEMORY 4
#define OPERR_NO_INIT   5           /* the card did not accept its initialization block                    */

/*
 * The mailbox: how frames cross between the two parts.  It lives in the 16-bit data segment, which is resident.
 * CALL32I takes only an operation number, so the 16-bit part fills the mailbox, calls, and frees the lock.
 * tx is used only while the lock is held.  rx is filled under the lock and read afterwards by the one caller that
 * is indicating (there is never more than one).
 */
struct pcn_mailbox {
    unsigned short lock;
    unsigned short txLen;
    unsigned short rxLen;
    unsigned short irq;             /* the card's PCI interrupt line (out of OP_SETUP)                    */
    unsigned char  mac[6];          /* the card's station address (out of OP_SETUP)                       */
    unsigned char  tx[NIC_MAX_FRAME + 2];
    unsigned char  rx[NIC_MAX_FRAME + 2];
};

/* counters of the 16-bit part (all unsigned long, so that every compiler lays them out the same way) */
struct pcn_stats16 {
    unsigned long bound;            /* a protocol is bound                                                */
    unsigned long transmits;        /* TransmitChain calls                                                */
    unsigned long txErrors;         /* TransmitChain refused                                              */
    unsigned long txImmediate;      /* frames with immediate data                                         */
    unsigned long txGdtBlocks;      /* transmit data blocks with a GDT (virtual) pointer                  */
    unsigned long txPhysBlocks;     /* transmit data blocks with a physical address                       */
    unsigned long indications;      /* ReceiveLookahead calls                                             */
    unsigned long indRefused;       /* ... the protocol did not return SUCCESS                            */
    unsigned long indLeftOff;       /* ... the protocol left indications off                              */
    unsigned long transfers;        /* TransferData calls                                                 */
    unsigned long tdGdtBlocks;
    unsigned long tdPhysBlocks;
    unsigned long errors;           /* bad descriptors, PhysToVirt failures                               */
    unsigned long ticks;            /* timer ticks since the bind (the timer only picks up leftovers)     */
    unsigned long requests;         /* general requests                                                   */
    unsigned long lastRequest;      /* opcode of the last one                                             */
    unsigned long filter;           /* packet filter set by the protocol                                  */
    unsigned long irqRegistered;    /* SetIRQ worked                                                      */
    unsigned long irqMine;          /* the card's interrupts that the handler took (OP_IRQ said "mine")   */
    unsigned long frameFromIrq;     /* frames indicated from the interrupt handler                        */
    unsigned long frameFromTimer;   /* frames indicated from the timer (leftovers)                        */
    unsigned long drainBusy;        /* a drain found another one running                                  */
};

/* counters of the 32-bit core */
struct pcn_stats32 {
    unsigned long txFrames;         /* frames handed to the card                                          */
    unsigned long txFull;           /* refused: no free transmit descriptor                               */
    unsigned long txDone;           /* transmit descriptors given back by the card                        */
    unsigned long txErrors;         /* ... with an error                                                  */
    unsigned long rxFrames;         /* good frames taken from the receive ring                            */
    unsigned long rxErrors;         /* frames the card marked as bad, or that were too long or short      */
    unsigned long interrupts;       /* the card's interrupts handled                                      */
    unsigned long intTint;          /* ... with a transmit completed                                      */
    unsigned long intRint;          /* ... with a receive completed                                       */
    unsigned long intOther;         /* ... with an error flag (MISS, BABL, MERR)                          */
    unsigned long intMiss;          /* ... of which: a frame was lost for lack of a receive buffer        */
    unsigned long longest;          /* longest frame sent                                                 */
    unsigned long lastCsr0;         /* the last CSR0 the handler saw                                      */
};

struct pcn_status {
    unsigned long size;
    struct pcn_stats16 s16;
    struct pcn_stats32 s32;
};

/* generic IOCtl of the device OW32PCN$ */
#define PCN_CATEGORY    0xAB
#define PCN_GETSTATUS   0x01

#endif
