/* nic.h - shared between the 16-bit part, the 32-bit core and the status tool of the OW32DK network sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE. */
#ifndef NIC_H_INCLUDED
#define NIC_H_INCLUDED

#define NIC_MAX_FRAME   1514        /* Ethernet frame without the checksum                                */

/* core_dispatch operations (CALL32, task time) */
#define OP_SETUP        1           /* a[0] = 16:16 address of the mailbox                                */
#define OP_GETSTATS     2           /* a[0] = caller's buffer, a[1] = its size, a[2] = the 16-bit counters */

/* core_interrupt operations (CALL32I, any time, with the mailbox lock held) */
#define OP_TX           20          /* the frame to send is in mailbox.tx; returns 1, or 0 before OP_SETUP */
#define OP_RXNEXT       21          /* copies the next received frame to mailbox.rx; returns its length    */

/*
 * The mailbox: how frames cross between the two parts.  It lives in the 16-bit data segment, which is resident.
 * CALL32I takes only an operation number, so the 16-bit part fills the mailbox, calls, and frees the lock.
 * tx is used only while the lock is held.  rx is filled under the lock and read afterwards by the one caller that
 * is indicating (there is never more than one).
 */
struct nic_mailbox {
    unsigned short lock;
    unsigned short txLen;
    unsigned short rxLen;
    unsigned short reserved;
    unsigned char  tx[NIC_MAX_FRAME + 2];
    unsigned char  rx[NIC_MAX_FRAME + 2];
};

/* the pretend neighbour: the only other station on the pretend wire */
#define PEER_IP0        10
#define PEER_IP1        99
#define PEER_IP2        99
#define PEER_IP3        2

/* counters of the 16-bit part (all unsigned long, so that every compiler lays them out the same way) */
struct nic_stats16 {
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
    unsigned long ticks;            /* timer ticks since the bind                                         */
    unsigned long requests;         /* general requests                                                   */
    unsigned long lastRequest;      /* opcode of the last one                                             */
    unsigned long filter;           /* packet filter set by the protocol                                  */
};

/* counters of the 32-bit core */
struct nic_stats32 {
    unsigned long frames;           /* frames given to the pretend wire                                   */
    unsigned long arpRequests;      /* ARP requests for the neighbour (answered)                          */
    unsigned long echoRequests;     /* ICMP echo requests to the neighbour (answered)                     */
    unsigned long ignored;          /* every other frame                                                  */
    unsigned long dropped;          /* answers lost because the receive queue was full                    */
    unsigned long delivered;        /* frames taken from the receive queue                                */
    unsigned long longest;          /* longest frame sent                                                 */
};

struct nic_status {
    unsigned long size;
    struct nic_stats16 s16;
    struct nic_stats32 s32;
};

/* generic IOCtl of the device OW32NIC$ */
#define NIC_CATEGORY    0xAB
#define NIC_GETSTATUS   0x01

#endif
