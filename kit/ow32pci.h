/*
 * ow32pci.h - OW32DK: I/O ports and PCI configuration space from the 32-bit core.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * PCI configuration mechanism #1: write the address to port 0xCF8, read or write the data at 0xCFC.  The address and
 * data ports are shared by the whole system: call ow32_pci_read32 while holding a spinlock (that also keeps
 * interrupts off on this processor).  The previous value of 0xCF8 is restored.  Other drivers do not use the kit's
 * lock, so on several processors an access can still collide with theirs.
 */
#ifndef OW32PCI_H_INCLUDED
#define OW32PCI_H_INCLUDED

#ifdef __386__

unsigned long ow32_inl(unsigned short port);
#pragma aux ow32_inl = "in eax, dx" parm [dx] value [eax] modify exact [eax];

void ow32_outl(unsigned short port, unsigned long value);
#pragma aux ow32_outl = "out dx, eax" parm [dx] [eax] modify exact [];

unsigned char ow32_inb(unsigned short port);
#pragma aux ow32_inb = "in al, dx" parm [dx] value [al] modify exact [al];

void ow32_outb(unsigned short port, unsigned char value);
#pragma aux ow32_outb = "out dx, al" parm [dx] [al] modify exact [];

#define OW32_PCI_ADDRESS  0x0CF8
#define OW32_PCI_DATA     0x0CFC

/* a 32-bit register of the configuration space (reg is rounded down to a multiple of 4) */
static __inline unsigned long ow32_pci_read32(unsigned long bus, unsigned long dev, unsigned long fn, unsigned long reg)
{
    unsigned long saved, value;

    saved = ow32_inl(OW32_PCI_ADDRESS);
    ow32_outl(OW32_PCI_ADDRESS, 0x80000000UL | (bus << 16) | (dev << 11) | (fn << 8) | (reg & 0xFCUL));
    value = ow32_inl(OW32_PCI_DATA);
    ow32_outl(OW32_PCI_ADDRESS, saved);
    return value;
}

#endif
#endif
