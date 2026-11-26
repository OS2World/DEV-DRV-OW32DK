/*
 * usb.h - the USB client sample: shared by the 16-bit part (usb16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * The structures follow the field tables of IBM's "Basic USB Device Driver Stack for OS/2 Warp - Programmer's
 * Reference" (version 1.1); the descriptors follow the USB 2.0 specification.  Byte packing, as confirmed by the test.
 */
#ifndef OW32USB_H_INCLUDED
#define OW32USB_H_INCLUDED

#include "ow32dk.h"

/* the one device this sample claims: a TP-Link Archer T2U Nano (a Realtek RTL8821AU Wi-Fi adapter) */
#define WANT_VID   0x2357
#define WANT_PID   0x011E

/* IDC categories and functions (programmer's reference, chapter 6) */
#define USB_CAT_USBD          0x91
#define USB_CAT_CLASS         0x92
#define USB_FUNC_ACCIO        0x41
#define USB_FUNC_REGISTER     0x43
#define USB_FUNC_PROCESS_IRQ  0x44
#define USB_FUNC_CHKSERV      0x45
#define USB_FUNC_DETACH       0x46
#define USB_FUNC_IDLE         0x52

#define USB_RC_OK             0x0100
#define USB_RC_REJECT         0x0119    /* "device can't be served": value as used by our USB Wi-Fi drivers */

/* USBRb flags: transfer type in the low byte */
#define RB_SETUP              0x0004    /* control transfer: buffer1 = setup packet, buffer2 = data         */

#pragma pack(1)
struct usb_setup {                      /* USB 2.0, 9.3 */
    unsigned char  bmRequestType;
    unsigned char  bRequest;
    unsigned short wValue;
    unsigned short wIndex;
    unsigned short wLength;
};

struct usb_devdesc {                    /* USB 2.0, 9.6.1 */
    unsigned char  bLength, bDescriptorType;
    unsigned short bcdUSB;
    unsigned char  bDeviceClass, bDeviceSubClass, bDeviceProtocol, bMaxPacketSize0;
    unsigned short idVendor, idProduct, bcdDevice;
    unsigned char  iManufacturer, iProduct, iSerialNumber, bNumConfigurations;
};

/* the start of the DeviceInfo structure the USB system passes (programmer's reference, "Accept/reject device") */
struct usb_devinfo_head {
    unsigned char      ctrlID;
    unsigned char      deviceAddress;
    unsigned char      bConfigurationValue;
    unsigned char      bInterfaceNumber;
    unsigned char      lowSpeedDevice;
    unsigned char      portNum;
    unsigned short     parentHubIndex;
    unsigned long      rmDevHandle;
    struct usb_setup   clearStalled;
    struct usb_devdesc descriptor;
    /* unsigned char   configurationData[]; the configuration descriptors follow */
};
#pragma pack()

#define DEVINFO_HEAD    38              /* bytes before configurationData                                   */
#define CONFIG_COPY     200             /* configuration bytes kept                                         */
#define DEVINFO_COPY    (DEVINFO_HEAD + CONFIG_COPY)
#define SEEN_MAX        8

/* the two structures below cross between the 16-bit and the 32-bit compiler: same packing for both */
#pragma pack(1)

/* state in the 16-bit data segment, written by the callbacks of the USB system */
struct ow32_usb16 {
    unsigned short attachRc;            /* AttachDD of USBD$                                                */
    unsigned short registerStatus;      /* status of the registration request                               */
    unsigned short registered;
    unsigned short offers, rejected, accepted, detaches, others;
    unsigned short present;             /* our device is attached                                           */
    unsigned char  ctrlID, devAddr;
    unsigned long  seen[SEEN_MAX];      /* vendor (low word) and product of devices offered                 */
    unsigned short copied;              /* bytes of DeviceInfo kept from the accepted device                */
    unsigned char  info[DEVINFO_COPY];
    /* the control transfer */
    unsigned short submitStatus;
    unsigned short completions;
    unsigned short xferStatus;          /* status byte of the completed request                             */
    unsigned short len1, len2;          /* buffer lengths in the completed request                          */
    unsigned char  data[18];            /* GET_DESCRIPTOR(device)                                           */
};

/* decoded by the 32-bit core */
struct ow32_usbreport {
    struct ow32_usb16 s;                /* the 16-bit state                                                 */
    unsigned long vid, pid, bcdUSB, devClass, maxPacket0, configs;
    unsigned long interfaces, ifClass, endpoints;
    unsigned long ep[8];                /* endpoint address | attributes << 8 | max packet size << 16       */
    unsigned long foundAt;              /* offset of the vendor and product ids in the copied DeviceInfo    */
    unsigned long transferMatches;      /* 1 if the bytes read from the device equal the descriptor         */
};
#pragma pack()

#define OP_REPORT   1       /* core: a0 = user data 16:16, a1 = length, a2 = 16:16 struct ow32_usb16        */

/* the IOCtl interface of the device OW32USB$ (generic IOCtl) */
#define USB_CATEGORY     0xA9
#define USB_REGISTER     0x01       /* register with the USB system                                          */
#define USB_REPORT       0x02       /* data: struct ow32_usbreport                                           */
#define USB_GETDESC      0x03       /* start a GET_DESCRIPTOR(device) control transfer                       */

#endif
