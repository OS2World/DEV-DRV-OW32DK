/*
 * usb16.c - the 16-bit part of OW32USB.SYS, the USB client sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The driver registers with the USB system (USBD$) as a class driver, accepts exactly one device (WANT_VID:WANT_PID)
 * and rejects every other one.  It only reads: the device information the USB system hands over, and, on request,
 * the standard device descriptor with a GET_DESCRIPTOR control transfer.
 *
 * usb_idc runs in the context of the USB system.  It must not block, must not call back into the USB system while a
 * device is being offered, and it only touches the driver's own data segment and the structures passed to it.
 *
 * Built with -zu (SS != DS): never pass the address of a local variable to a function.
 */
#pragma code_seg("_TEXT", "CODE")

#include "usb.h"
#include "drvinit.h"

#define CMD_INIT_COMPLETE 0x1F

extern WORD __far __pascal ATTACHUSBD(void);                /* hdr.asm */
extern void __far __pascal CALLUSBD(void __far *request);

typedef void (__far __cdecl *usb_idc_fn)(RPIOCTL __far *);
extern void __far __cdecl usb_idc_entry(RPIOCTL __far *);   /* hdr.asm: calls usb_idc with DS set */
extern unsigned short ownDS(void);
#pragma aux ownDS = "mov ax, ds" value [ax];

#pragma pack(1)
struct usb_class {                      /* registration of a class driver */
    usb_idc_fn     idc;
    unsigned short ds;
};
struct usb_serve {                      /* parameter of "accept or reject this device" */
    unsigned char __far *info;
    void __far          *filter;
};
struct usb_detach {
    unsigned char controllerId;
    unsigned char deviceAddress;
};
struct usb_rb {                         /* request block of a transfer */
    unsigned char  controllerId, deviceAddress, endPointId, status;
    unsigned short flags;
    void __far    *buffer1;
    unsigned short buffer1Length;
    void __far    *buffer2;
    unsigned short buffer2Length;
    unsigned short serviceTime;
    unsigned short maxPacketSize;
    usb_idc_fn     usbIDC;
    unsigned short usbDS;
    unsigned char  category;
    unsigned long  requestData1, requestData2, requestData3;
    unsigned char  maxErrorCount;
    struct usb_rb __far *nextRb;
    unsigned char  altInterface;
    unsigned char  isoFlags;
    unsigned short isoFrameLength, isoBuffers;
    unsigned char  Mult, HubAddr, PortNumb;
};
#pragma pack()

unsigned short usbdTable[6];            /* filled by AttachDD, used by hdr.asm */
struct ow32_usb16 st = { 1 };           /* attachRc 1: not attached yet */

static RPIOCTL regPacket;               /* one request packet per kind of call: a call may interrupt another */
static struct usb_class regData;
static RPIOCTL ioPacket;
static struct usb_rb rb;
static struct usb_setup setup;
static unsigned char xferData[18];
static volatile unsigned char xferBusy;
static struct ow32_call cb;

static void fillPacket(RPIOCTL *p, BYTE function, void __far *parm)
{
    p->h.length = sizeof *p;
    p->h.unit = 0;
    p->h.command = CMD_IOCTL;
    p->h.status = 0;
    p->category = USB_CAT_USBD;
    p->function = function;
    p->parm = parm;
    p->data = 0;
    p->sfn = 0;
    p->parmLen = 0;
    p->dataLen = 0;
}

/* register as a class driver; ring 0 only.  The USB system offers the attached devices from inside this call. */
static unsigned short registerClass(void)
{
    if (st.attachRc != 0)
        st.attachRc = ATTACHUSBD();
    if (st.attachRc != 0)
        return 0;
    if (!st.registered) {
        void __far *p = &regData;
        void __far *r = &regPacket;
        regData.idc = (usb_idc_fn)usb_idc_entry;
        regData.ds = ownDS();
        fillPacket(&regPacket, USB_FUNC_REGISTER, p);
        CALLUSBD(r);
        st.registerStatus = regPacket.h.status;
        if (st.registerStatus == USB_RC_OK)
            st.registered = 1;
    }
    return st.registered;
}

/* "may this driver serve the device?"  Only reads the information; no USB calls from here. */
static unsigned short offer(struct usb_serve __far *serve)
{
    unsigned char __far *info = serve->info;
    const struct usb_devinfo_head __far *h = (const struct usb_devinfo_head __far *)info;
    unsigned short vid = h->descriptor.idVendor, pid = h->descriptor.idProduct;
    unsigned short i, n, total;

    if (st.offers < SEEN_MAX)
        st.seen[st.offers] = vid | ((unsigned long)pid << 16);
    st.offers++;

    if (vid != WANT_VID || pid != WANT_PID || st.present) {
        st.rejected++;
        return USB_RC_REJECT;
    }

    n = DEVINFO_HEAD;
    if (info[DEVINFO_HEAD + 1] == 2) {                      /* a configuration descriptor follows */
        total = info[DEVINFO_HEAD + 2] | ((unsigned short)info[DEVINFO_HEAD + 3] << 8);
        n += total > CONFIG_COPY ? CONFIG_COPY : total;
    }
    for (i = 0; i < n; i++)
        st.info[i] = info[i];
    st.copied = n;
    st.ctrlID = h->ctrlID;
    st.devAddr = h->deviceAddress;
    st.present = 1;
    st.completions = 0;
    st.accepted++;
    /* A non-zero configuration value reserves the device (the reference).  On the test system the field already held 1,
       the first configuration, although no driver for the device was installed, so it cannot tell whether the device
       is taken: this sample goes by the vendor and product id alone.  Do not load it beside a driver for the device. */
    ((struct usb_devinfo_head __far *)info)->bConfigurationValue = n > DEVINFO_HEAD + 5 ? info[DEVINFO_HEAD + 5] : 1;
    return USB_RC_OK;
}

static void completed(const struct usb_rb __far *done)
{
    unsigned short i;

    st.xferStatus = done->status;
    st.len1 = done->buffer1Length;
    st.len2 = done->buffer2Length;
    for (i = 0; i < sizeof xferData; i++)
        st.data[i] = xferData[i];
    st.completions++;
    xferBusy = 0;
}

/* calls from the USB system (through usb_idc_entry in hdr.asm) */
void __cdecl usb_idc(RPIOCTL __far *rp)
{
    switch (rp->function) {
    case USB_FUNC_CHKSERV:
        rp->h.status = offer((struct usb_serve __far *)rp->parm);
        break;
    case USB_FUNC_DETACH: {
        const struct usb_detach __far *d = (const struct usb_detach __far *)rp->parm;
        if (st.present && d->controllerId == st.ctrlID && d->deviceAddress == st.devAddr) {
            st.present = 0;
            xferBusy = 0;
            st.detaches++;
        }
        rp->h.status = USB_RC_OK;
        break;
    }
    case USB_FUNC_PROCESS_IRQ:
        completed((const struct usb_rb __far *)rp->parm);
        rp->h.status = USB_RC_OK;
        break;
    default:                                                /* idle, power management, ... */
        st.others++;
        rp->h.status = USB_RC_OK;
        break;
    }
}

/* GET_DESCRIPTOR(device), a standard request on the default control pipe (USB 2.0, 9.4.3); task time */
static unsigned short getDescriptor(void)
{
    void __far *p;
    unsigned short i;
    unsigned char *z = (unsigned char *)&rb;

    if (!st.present || xferBusy)
        return 0;
    xferBusy = 1;
    for (i = 0; i < sizeof rb; i++) z[i] = 0;
    for (i = 0; i < sizeof xferData; i++) xferData[i] = 0;
    setup.bmRequestType = 0x80;                             /* device to host, standard, device */
    setup.bRequest = 6;                                     /* GET_DESCRIPTOR                    */
    setup.wValue = 0x0100;                                  /* device descriptor, index 0        */
    setup.wIndex = 0;
    setup.wLength = sizeof xferData;

    rb.controllerId = st.ctrlID;
    rb.deviceAddress = st.devAddr;
    rb.endPointId = 0;
    rb.flags = RB_SETUP;
    p = &setup;    rb.buffer1 = p;  rb.buffer1Length = sizeof setup;
    p = xferData;  rb.buffer2 = p;  rb.buffer2Length = sizeof xferData;
    rb.usbIDC = (usb_idc_fn)usb_idc_entry;
    rb.usbDS = ownDS();
    rb.category = USB_CAT_CLASS;
    rb.maxErrorCount = 3;

    p = &rb;
    fillPacket(&ioPacket, USB_FUNC_ACCIO, p);
    p = &ioPacket;
    CALLUSBD(p);
    st.submitStatus = ioPacket.h.status;
    if (st.submitStatus != USB_RC_OK) {
        xferBusy = 0;
        return 0;
    }
    return 1;
}

static WORD doIoctl(RPIOCTL __far *io)
{
    if (io->category != USB_CATEGORY)
        return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
    switch (io->function) {
    case USB_REGISTER:
        return registerClass() ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
    case USB_GETDESC:
        return getDescriptor() ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
    case USB_REPORT: {
        void __far *s = &st;
        if (io->dataLen < sizeof(struct ow32_usbreport))
            return ST_DONE | ST_ERROR | ERR_GENERAL;
        cb.a[0] = OW32_FP(io->data);
        cb.a[1] = io->dataLen;
        cb.a[2] = OW32_FP(s);
        return CALL32(OP_REPORT, (struct ow32_call __far *)&cb) == 0 ? ST_DONE : ST_DONE | ST_ERROR | ERR_GENERAL;
    }
    }
    return ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
}

/* strategy routine, called from hdr.asm with the request packet */
void __cdecl strategy(RPHEADER __far *rp)
{
    switch (rp->command) {
    case CMD_INIT:
        drvInit((RPINIT_IN __far *)rp, "OW32USB");
        break;
    case CMD_INIT_COMPLETE:                                 /* ring 0, after all drivers are loaded */
        registerClass();
        rp->status = ST_DONE;
        break;
    case CMD_IOCTL:
        rp->status = doIoctl((RPIOCTL __far *)rp);
        break;
    case CMD_OPEN:
    case CMD_CLOSE:
        rp->status = ST_DONE;
        break;
    default:
        rp->status = ST_DONE | ST_ERROR | ERR_BAD_COMMAND;
        break;
    }
}
