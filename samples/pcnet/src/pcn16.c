/*
 * pcn16.c - the 16-bit part of OW32PCN.SYS, the OW32DK sample of a network adapter driver (an NDIS 2.0.1 MAC)
 * for the AMD PCnet-PCI II card, with DMA and a PCI interrupt.
 *
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * INIT, the PROTOCOL.INI parsing and the Protocol Manager call follow init.c of NDISWDG, and the bind follows its
 * ndis.c (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 * Interface rules: 3Com/Microsoft LAN Manager Network Driver Interface Specification 2.0.1.
 *
 * The 16-bit part is everything the network system sees: INIT and registration, the bind, the entry points the
 * protocol calls, and EVERY call into the protocol.  Frames go to the 32-bit core (core32.c) through the mailbox.
 *
 * Transmit: gather the frame into the mailbox, CALL32I(OP_TX): the core copies it into a transmit buffer of the
 * card and the card sends it by DMA.  The call returns SUCCESS at once, because the data has been copied (there is
 * no TransmitConfirm).  The protocol may call this at task time or at interrupt time.
 * Receive: the card's interrupt handler (irq.asm) asks the core to acknowledge the card, then takes the frames out
 * of the core and indicates them with ReceiveLookahead; the protocol takes the data with TransferData.  A slow
 * timer only picks up frames that the interrupt handler could not indicate (indications were off).
 * The driver never indicates from inside a call of the protocol.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "ow32dk.h"
#include "ndis.h"
#include "pcn.h"
#include "version.h"

typedef struct {
    RPHEADER    h;
    BYTE        category;
    BYTE        function;
    LPVOID      parm;
    LPVOID      data;
    WORD        sfn;
    WORD        parmLen;
    WORD        dataLen;
} RPIOCTL;

#define CMD_INIT          0
#define CMD_OPEN          13
#define CMD_CLOSE         14
#define CMD_IOCTL         16
#define ERR_BAD_COMMAND   0x0003

#define FRAMES_PER_DRAIN  32

/* ---- symbols of the assembler files -------------------------------------- */
extern WORD dgroup_sel;                 /* hdr.asm: the data selector (loader fixup)                  */
extern LPVOID fptab[7];                 /* hdr.asm: the NDIS entry points, fixed up by the loader     */
extern BYTE end_of_code;                /* tail.asm                                                   */
extern BYTE end_of_data;
extern WORD __far __pascal PHYSTOVIRT(DWORD phys, WORD cb, void __far * __far *pvirt);
extern WORD __far __pascal SETTIMER(void);
extern WORD __far __pascal SETIRQ(void);          /* irq.asm: they use pcnIrq */
extern WORD __far __pascal UNSETIRQ(void);

/* ---- DOS calls used at INIT time ----------------------------------------- */
extern WORD __far __pascal DosOpen(char __far *name, WORD __far *hf, WORD __far *action,
                                   DWORD size, WORD attr, WORD flags, WORD mode, DWORD rsvd);
extern WORD __far __pascal DosClose(WORD hf);
extern WORD __far __pascal DosWrite(WORD hf, void __far *buf, WORD len, WORD __far *done);
extern WORD __far __pascal DosDevIOCtl(void __far *data, void __far *parm, WORD func, WORD cat, WORD hf);

#define MKFP(sel, off)  ((LPVOID)(((DWORD)(WORD)(sel) << 16) | (WORD)(off)))
#define MINE(object)    MKFP(dgroup_sel, (WORD)&(object))      /* 16:16 address of our data            */

/* ---- interrupts and the mailbox lock ------------------------------------- */
extern WORD IrqOff(void);
#pragma aux IrqOff = "pushf" "cli" "pop ax" value [ax] modify exact [ax];
extern void IrqRestore(WORD flags);
#pragma aux IrqRestore = "push ax" "popf" parm [ax] modify exact [];
extern void IrqEnable(void);
#pragma aux IrqEnable = "sti" modify exact [];
extern void IrqDisable(void);
#pragma aux IrqDisable = "cli" modify exact [];
extern WORD Swap(unsigned short __near *at, WORD value);     /* XCHG with memory is atomic            */
#pragma aux Swap = "xchg ax, [bx]" parm [bx] [ax] value [ax] modify exact [ax];

/* ---- state ---------------------------------------------------------------- */
void (__far *Device_Help)(void);        /* filled by INIT, used by physvirt.asm, nictimer.asm, irq.asm  */
WORD pcnIrq;                            /* the card's PCI interrupt line, for irq.asm                  */

static struct pcn_mailbox mail;
static struct pcn_stats16 st;
static struct ow32_call cb;

static CCT        cct;                  /* common characteristics table                                */
static UPPERDISP  upper;                /* what the protocol calls                                     */
static MACSVC     svc;
static MACSTAT    status;
static MCASTLIST  mcast;
static const char vendorText[] = "OW32DK sample PCnet-PCI II network adapter";

static struct {                         /* the protocol bound above us                                 */
    WORD        bound;
    WORD        id;
    WORD        ds;
    PFN_RXLOOK  lookahead;
    PFN_INDCOMP complete;
} prot;

static volatile WORD indicationsOff;    /* IndicationOff nesting, plus one while we are indicating     */
static unsigned short indicating;       /* one indication loop at a time                               */
static volatile WORD inLookahead;       /* TransferData is allowed                                     */
static BYTE indicateFlag;
static void __far *physMap;             /* result of PhysToVirt                                        */

/* the mailbox lock: interrupts off on this processor, XCHG against the others; nothing may wait while it is held */
static WORD MailLock(void)
{
    WORD flags = IrqOff();

    while (Swap(&mail.lock, 1) != 0)
        ;
    return flags;
}

static void MailUnlock(WORD flags)
{
    Swap(&mail.lock, 0);
    IrqRestore(flags);
}

static void CopyFar(BYTE __far *to, const BYTE __far *from, WORD n)
{
    while (n--)
        *to++ = *from++;
}

/*
 * The address of a descriptor's data block.  A GDT pointer can be used as it is.  A physical address is mapped with
 * DevHlp PhysToVirt; that mapping lasts only until the next PhysToVirt call or until something waits, so it is made
 * and used with interrupts off.
 */
static BYTE __far *BlockAddress(const DATABLOCK __far *b)
{
    if (b->ptrType == PTRTYPE_GDT)
        return (BYTE __far *)b->ptr;
    if (b->ptrType == PTRTYPE_PHYSICAL &&
        PHYSTOVIRT(b->ptr, b->len, (void __far * __far *)&physMap) == 0)
        return (BYTE __far *)physMap;
    return 0;
}

/* ---- transmit ------------------------------------------------------------- */
WORD __far __pascal __loadds NicTransmitChain(WORD protId, WORD reqHandle, LPVOID txDescr, WORD macDS)
{
    const TXBUFDESC __far *d = (const TXBUFDESC __far *)txDescr;
    const DATABLOCK __far *b;
    BYTE __far *from;
    WORD flags, i, off, rc;

    (void)protId; (void)reqHandle; (void)macDS;
    flags = MailLock();
    st.transmits++;
    rc = NDIS_INVALID_PARAMETER;
    off = 0;
    if (d->immedLen > MAX_IMMEDIATE || d->count > MAX_BLOCKS)
        goto done;
    if (d->immedLen != 0) {
        st.txImmediate++;
        CopyFar((BYTE __far *)mail.tx, d->immed, d->immedLen);
        off = d->immedLen;
    }
    for (i = 0; i < d->count; i++) {
        b = &d->block[i];
        if (b->len == 0)
            continue;
        if (b->len > NIC_MAX_FRAME - off)
            goto done;
        if (b->ptrType == PTRTYPE_GDT) st.txGdtBlocks++;
        else st.txPhysBlocks++;
        from = BlockAddress(b);
        if (from == 0) {
            st.errors++;
            rc = NDIS_GENERAL_FAILURE;
            goto done;
        }
        CopyFar((BYTE __far *)mail.tx + off, from, b->len);
        off += b->len;
    }
    if (off < 14)
        goto done;
    mail.txLen = off;
    rc = CALL32I(OP_TX) ? NDIS_SUCCESS : NDIS_OUT_OF_RESOURCE;      /* 0: every transmit buffer is busy  */
done:
    if (rc != NDIS_SUCCESS)
        st.txErrors++;
    MailUnlock(flags);
    return rc;                          /* the data has been copied, so there is no TransmitConfirm    */
}

/* ---- receive -------------------------------------------------------------- */
/* Called by the protocol from inside ReceiveLookahead: copy the frame, from FrameOffset on, into its blocks. */
WORD __far __pascal __loadds NicTransferData(LPWORD bytesCopied, WORD frameOffset, LPVOID tdDescr, WORD macDS)
{
    const TDBUFDESC __far *d = (const TDBUFDESC __far *)tdDescr;
    const DATABLOCK __far *b;
    BYTE __far *to;
    WORD flags, i, n, off, left, copied = 0, rc = NDIS_SUCCESS;

    (void)macDS;
    if (!inLookahead || frameOffset > mail.rxLen)
        return NDIS_INVALID_FUNCTION;
    st.transfers++;
    if (d->count > MAX_BLOCKS)
        return NDIS_INVALID_PARAMETER;
    off = frameOffset;
    left = mail.rxLen - frameOffset;
    for (i = 0; i < d->count && left != 0; i++) {
        b = &d->block[i];
        if (b->len == 0)
            continue;
        n = b->len < left ? b->len : left;
        if (b->ptrType == PTRTYPE_GDT) st.tdGdtBlocks++;
        else st.tdPhysBlocks++;
        flags = IrqOff();
        to = BlockAddress(b);
        if (to != 0)
            CopyFar(to, (const BYTE __far *)mail.rx + off, n);
        IrqRestore(flags);
        if (to == 0) {
            st.errors++;
            rc = NDIS_GENERAL_FAILURE;
            break;
        }
        off += n;
        left -= n;
        copied += n;
    }
    *bytesCopied = copied;
    return rc;
}

/* Take the frames out of the core and indicate them.  Called from the card's interrupt handler (irq.asm, from = 0)
   and from the slow timer (nictimer.asm, from = 1), both at interrupt time. */
static void Drain(WORD from)
{
    WORD n, len, flags, rc;

    if (!prot.bound || indicationsOff != 0)
        return;
    if (Swap(&indicating, 1) != 0) {
        st.drainBusy++;                 /* another drain is still working; the timer finds what is left   */
        return;
    }
    for (n = 0; n < FRAMES_PER_DRAIN && indicationsOff == 0; n++) {
        flags = MailLock();
        len = (WORD)CALL32I(OP_RXNEXT);
        MailUnlock(flags);
        if (len == 0)
            break;
        if (st.filter == 0)             /* the protocol asked for no frames                            */
            continue;
        if (from == 0) st.frameFromIrq++;
        else st.frameFromTimer++;
        /* The specification: indications are off while the protocol's indication runs.  mail.rx is not touched
           until this loop takes the next frame, so the protocol may transmit from inside the indication. */
        indicationsOff++;
        indicateFlag = 0xFF;
        inLookahead = 1;
        st.indications++;
        rc = prot.lookahead(cct.moduleId, len, len, MINE(mail.rx), (LPBYTE)MINE(indicateFlag), prot.ds);
        inLookahead = 0;
        if (rc != NDIS_SUCCESS)
            st.indRefused++;
        if (indicateFlag != 0)
            indicationsOff--;
        else
            st.indLeftOff++;            /* the protocol will call IndicationOn                          */
        IrqEnable();                    /* IndicationComplete is entered with interrupts enabled        */
        prot.complete(cct.moduleId, prot.ds);
        IrqDisable();
    }
    Swap(&indicating, 0);
}

/* the card's interrupt handler calls this after it has asked the core to acknowledge the card */
void __near __cdecl nicIrq(void)
{
    st.irqMine++;
    Drain(0);
}

/* the slow timer: leftovers (frames that arrived while indications were off or while another drain ran) */
void __near __cdecl nicTick(void)
{
    st.ticks++;
    Drain(1);
}

WORD __far __pascal __loadds NicReceiveRelease(WORD reqHandle, WORD macDS)
{
    (void)reqHandle; (void)macDS;
    return NDIS_INVALID_FUNCTION;       /* only used with ReceiveChain, which this driver does not call */
}

/* IndicationOn and IndicationOff return with interrupts disabled (the specification requires it). */
WORD __far __pascal __loadds NicIndicationOn(WORD macDS)
{
    (void)macDS;
    IrqDisable();
    if (indicationsOff != 0)
        indicationsOff--;
    return NDIS_SUCCESS;
}

WORD __far __pascal __loadds NicIndicationOff(WORD macDS)
{
    (void)macDS;
    IrqDisable();
    indicationsOff++;
    return NDIS_SUCCESS;
}

/* ---- general requests: all synchronous ----------------------------------- */
WORD __far __pascal __loadds NicRequest(WORD protId, WORD reqHandle, WORD param1, DWORD param2, WORD opcode,
                                        WORD macDS)
{
    (void)protId; (void)reqHandle; (void)macDS; (void)param2;
    st.requests++;
    st.lastRequest = opcode;
    switch (opcode) {
    case REQ_SET_STATION_ADDRESS:       /* would mean re-initializing the card: not supported here     */
        return NDIS_NOT_SUPPORTED;
    case REQ_SET_PACKET_FILTER:
        status.filter = param1;
        st.filter = param1;
        return NDIS_SUCCESS;
    case REQ_ADD_MULTICAST:             /* accepted, but the card's multicast filter stays empty        */
    case REQ_DELETE_MULTICAST:
    case REQ_UPDATE_STATISTICS:
    case REQ_CLEAR_STATISTICS:
    case REQ_SET_LOOKAHEAD:             /* the whole frame is always offered as lookahead              */
        return NDIS_SUCCESS;
    }
    return NDIS_INVALID_FUNCTION;
}

/* ---- binding -------------------------------------------------------------- */
/* Bind from the protocol above, at task time in ring 0: the first moment the 32-bit core may be called. */
static WORD Bind(LPVOID protTab, LPVOID tabAddr)
{
    const CCT __far *p = (const CCT __far *)protTab;
    const LOWERDISP __far *ld;
    static LPVOID mailAddress;
    WORD i, flags;

    if (prot.bound || protTab == 0 || tabAddr == 0)
        return NDIS_GENERAL_FAILURE;    /* a MAC accepts one bind                                      */
    ld = (const LOWERDISP __far *)p->lowerDisp;
    if (ld == 0)
        return NDIS_GENERAL_FAILURE;

    /* 1. the core finds the card, gives it memory and loads its initialization block (it is not started yet) */
    mailAddress = MINE(mail);
    cb.a[0] = OW32_FP(mailAddress);
    if (CALL32(OP_SETUP, (struct ow32_call __far *)&cb) != 0)
        return NDIS_GENERAL_FAILURE;
    for (i = 0; i < 6; i++)             /* the station address is the card's own, read from its address PROM */
        svc.permAddr[i] = svc.curAddr[i] = mail.mac[i];
    /* 2. our interrupt handler goes in BEFORE the card is allowed to interrupt (a level triggered line without a
          handler would storm) */
    pcnIrq = mail.irq;
    if (SETIRQ() != 0) {
        CALL32(OP_ABORT, (struct ow32_call __far *)&cb);
        return NDIS_GENERAL_FAILURE;
    }
    st.irqRegistered = 1;
    if (SETTIMER() != 0)
        return NDIS_GENERAL_FAILURE;    /* the card has not been started: nothing can interrupt           */

    prot.id        = p->moduleId;
    prot.ds        = p->moduleDS;
    prot.lookahead = ld->receiveLookahead;
    prot.complete  = ld->indicationComplete;
    *(LPVOID __far *)tabAddr = MINE(cct);
    status.macStatus |= 0x00000008UL;   /* bound */
    prot.bound = 1;
    st.bound = 1;
    /* 3. now the card may run and interrupt */
    flags = MailLock();
    CALL32I(OP_START);
    MailUnlock(flags);
    return NDIS_SUCCESS;
}

WORD __far __pascal __loadds SysReq(LPVOID p1, LPVOID p2, WORD p3, WORD opcode, WORD ds)
{
    (void)p3; (void)ds;
    if (opcode == SYSREQ_BIND)
        return Bind(p1, p2);
    return NDIS_INVALID_FUNCTION;       /* a MAC binds nothing below it                                */
}

/* ---- INIT (ring 3) -------------------------------------------------------- */
static int fVerbose;
static WORD done, hProtman, action;
static char line[100];
static PMREQ pmReq;

static int upc(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

static int sieq(const char __far *a, const char *b)
{
    while (*a && *b) {
        if (upc(*a) != upc(*b)) return 0;
        a++; b++;
    }
    return *a == *b;
}

static void emit(const char *text)
{
    int k = 0, i;
    const char *prefix = DRIVER_NAME ": ";

    for (i = 0; prefix[i]; i++) line[k++] = prefix[i];
    for (i = 0; text[i] && k < (int)sizeof line - 2; i++) line[k++] = text[i];
    line[k++] = '\r';
    line[k++] = '\n';
    DosWrite(1, (void __far *)line, k, (WORD __far *)&done);
}

static void parseArgs(const char __far *p)
{
    if (p == 0) return;
    for (; *p; p++)
        if ((*p == '/' || *p == '-') && upc(p[1]) == 'V')
            fVerbose = 1;
}

/* ---- PROTOCOL.INI image (spec chapter 4, "Configuration Memory Image") ---- */
static const char __far *firstString(const KEYWORD __far *k)
{
    const WORD __far *p;

    if (k->numParams == 0) return 0;
    p = (const WORD __far *)((const BYTE __far *)k + sizeof(KEYWORD));
    return p[0] == PARAM_STRING ? (const char __far *)(p + 2) : 0;
}

/* the section whose DRIVERNAME is our device name, or 0 */
static const MODCFG __far *findOurSection(LPVOID image)
{
    const MODCFG __far *m;
    const KEYWORD __far *k;
    const char __far *s;

    for (m = (const MODCFG __far *)image; m != 0; m = (const MODCFG __far *)m->next) {
        k = (const KEYWORD __far *)((const BYTE __far *)m + sizeof(MODCFG));
        if (m->next == (LPVOID)k)
            continue;                   /* a section without keywords                                  */
        for (; k != 0; k = (const KEYWORD __far *)k->next)
            if (sieq(k->keyword, "DRIVERNAME") && (s = firstString(k)) != 0 && sieq(s, DEVICE_NAME))
                return m;
    }
    return 0;
}

static WORD pmCall(WORD opcode, LPVOID p1, LPVOID p2)
{
    WORD rc;

    pmReq.opcode   = opcode;
    pmReq.status   = 0;
    pmReq.pointer1 = p1;
    pmReq.pointer2 = p2;
    pmReq.word1    = 0;
    rc = DosDevIOCtl(0, (void __far *)&pmReq, PM_IOCTL_FUNCTION, PM_IOCTL_CATEGORY, hProtman);
    return rc != 0 ? rc : pmReq.status;
}

/* The tables must hold ring 0 selectors although this runs at ring 3: the data selector comes from hdr.asm and the
   entry points from fptab, both written by the loader. */
static void buildTables(void)
{
    WORD i;

    mcast.maxAddrs = 0;
    mcast.curAddrs = 0;

    svc.length   = sizeof(MACSVC);
    for (i = 0; i < 10; i++) svc.typeName[i] = "DIX+802.3"[i];
    svc.addrLen  = 6;
    for (i = 0; i < 6; i++) svc.permAddr[i] = svc.curAddr[i] = 0;        /* the card's address: set at the bind */
    svc.mcastList = MINE(mcast);
    svc.linkSpeed = 10000000UL;
    svc.flags    = 0x00000001UL         /* broadcast                                                   */
                 | 0x00000002UL         /* multicast (accepted, never received)                        */
                 | 0x00000020UL         /* statistics always current                                   */
                 | 0x00008000UL;        /* several TransferData calls in one indication                */
    svc.maxFrame = NIC_MAX_FRAME;
    svc.txBufCap = NIC_MAX_FRAME;
    svc.txBlock  = NIC_MAX_FRAME;
    svc.rxBufCap = 16UL * 1536;
    svc.rxBlock  = NIC_MAX_FRAME;
    svc.vendorCode[0] = 0xFF; svc.vendorCode[1] = 0xFF; svc.vendorCode[2] = 0xFF;
    svc.vendorDesc = MINE(vendorText);
    svc.txQueueDepth = 1;
    svc.maxBlocks    = MAX_BLOCKS;

    status.length    = sizeof(MACSTAT);
    status.diagTime  = 0xFFFFFFFFUL;
    status.macStatus = 0x00000007UL | 0x00000010UL;      /* fully operational, open                    */
    status.clearTime = 0xFFFFFFFFUL;
    for (i = 0; i < 24; i++)
        status.stat[i] = 0xFFFFFFFFUL;  /* not kept here: see the sample's own counters                */

    cct.size       = sizeof(CCT);
    cct.ndisMajor  = 0x02;
    cct.ndisMinor  = 0x00;
    cct.modMajor   = VER_MAJOR_BCD;
    cct.modMinor   = VER_MINOR_BCD;
    cct.flags      = MODFLAG_BINDS_UPPER;
    cct.upperLevel = LEVEL_MAC;
    cct.upperIface = IFACE_MAC;
    cct.lowerLevel = 0;                 /* physical */
    cct.lowerIface = IFACE_MAC;
    cct.moduleDS   = dgroup_sel;
    cct.sysReq     = (PFN_SYSREQ)fptab[0];
    cct.svcChars   = MINE(svc);
    cct.svcStatus  = MINE(status);
    cct.upperDisp  = MINE(upper);
    cct.lowerDisp  = 0;

    upper.cct            = MINE(cct);
    upper.request        = (PFN_REQUEST)fptab[1];
    upper.transmitChain  = (PFN_TXCHAIN)fptab[2];
    upper.transferData   = (PFN_XFER)fptab[3];
    upper.receiveRelease = (PFN_RXREL)fptab[4];
    upper.indicationOn   = (PFN_INDCTL)fptab[5];
    upper.indicationOff  = (PFN_INDCTL)fptab[6];
}

static int registerModule(void)
{
    const MODCFG __far *section;
    WORD rc, i;

    if (DosOpen((char __far *)"\\DEV\\PROTMAN$", (WORD __far *)&hProtman, (WORD __far *)&action,
                0, 0, 0x0001, 0x0040, 0) != 0) {
        emit("not loaded: cannot open PROTMAN$ (load PROTMAN.OS2 first)");
        return 0;
    }
    rc = pmCall(PM_GET_INFO, 0, 0);
    if (rc != 0 || pmReq.pointer1 == 0) {
        emit("not loaded: GetProtocolManagerInfo failed");
        DosClose(hProtman);
        return 0;
    }
    section = findOurSection(pmReq.pointer1);
    if (section == 0) {
        emit("not loaded: PROTOCOL.INI has no section with DRIVERNAME = " DEVICE_NAME);
        DosClose(hProtman);
        return 0;
    }
    for (i = 0; i < 15 && section->name[i]; i++)
        cct.name[i] = section->name[i];
    cct.name[i] = 0;
    buildTables();
    rc = pmCall(PM_REGISTER_MODULE, MINE(cct), 0);      /* no list of bindings: nothing below a MAC    */
    DosClose(hProtman);
    if (rc != 0) {
        emit("not loaded: RegisterModule failed");
        return 0;
    }
    return 1;
}

static void initDriver(RPINIT_IN __far *in)
{
    RPINIT_OUT __far *out = (RPINIT_OUT __far *)in;

    Device_Help = (void (__far *)(void))in->devHelp;
    parseArgs((const char __far *)in->args);
    if (fVerbose)
        emit("Version " VER_STRING " (built " __DATE__ "), AMD PCnet-PCI II with DMA and interrupt");
    out->units = 0;
    if (registerModule()) {
        out->endCode = (WORD)&end_of_code;
        out->endData = (WORD)&end_of_data;
        out->h.status = RPSTAT_DONE;
    } else {
        out->endCode = 0;               /* nothing stays resident                                      */
        out->endData = 0;
        out->h.status = RPSTAT_DONE | RPSTAT_ERROR | RPERR_GENERAL;
    }
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    RPIOCTL __far *io;
    static void __far *p16;

    switch (rp->command) {
    case CMD_INIT:
        initDriver((RPINIT_IN __far *)rp);
        break;
    case CMD_IOCTL:
        io = (RPIOCTL __far *)rp;
        if (io->category == PCN_CATEGORY && io->function == PCN_GETSTATUS) {
            p16 = (void __far *)&st;
            cb.a[0] = OW32_FP(io->data);
            cb.a[1] = io->dataLen;
            cb.a[2] = OW32_FP(p16);
            rp->status = CALL32(OP_GETSTATS, (struct ow32_call __far *)&cb) == 0 ?
                         RPSTAT_DONE : (RPSTAT_DONE | RPSTAT_ERROR | RPERR_GENERAL);
        } else {
            rp->status = RPSTAT_DONE | RPSTAT_ERROR | ERR_BAD_COMMAND;
        }
        break;
    case CMD_OPEN:
    case CMD_CLOSE:
        rp->status = RPSTAT_DONE;
        break;
    default:
        rp->status = RPSTAT_DONE;
        break;
    }
}
