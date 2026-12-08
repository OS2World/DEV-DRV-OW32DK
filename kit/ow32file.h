/*
 * ow32file.h - OW32DK: read a file while a DEVICE= driver initializes (16-bit part).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * ONLY from the INIT request of a driver loaded with DEVICE=: that runs in ring 3 and may call DosOpen, DosRead and
 * DosClose.  Not from any other request, and not in a base device driver (BASEDEV=, IFS=): those cannot call them.
 *
 * Read into a buffer in the driver's data segment.  The 32-bit core cannot be entered at INIT; give it the data in
 * the first ordinary request (OW32_FP of a far pointer to the buffer).  Link $(WATCOM)\lib286\os2\os2.lib.
 */
#ifndef OW32FILE_H_INCLUDED
#define OW32FILE_H_INCLUDED

extern unsigned short __far __pascal DosOpen(const char __far *name, unsigned short __far *hf,
                                             unsigned short __far *action, unsigned long size,
                                             unsigned short attribute, unsigned short openFlags,
                                             unsigned short openMode, unsigned long reserved);
extern unsigned short __far __pascal DosRead(unsigned short hf, void __far *buf, unsigned short len,
                                             unsigned short __far *got);
extern unsigned short __far __pascal DosClose(unsigned short hf);

/* static, not on the stack: the 16-bit part is built with -zu (SS != DS) */
static unsigned short ow32_fh, ow32_faction, ow32_fgot;

/*
 * Read at most max bytes of the file into buf.  Returns 0 or the error number of DosOpen / DosRead; *got is the
 * number of bytes read (a longer file is cut off).  The name must be a full path: there is no current directory to
 * rely on while the system starts, and the drive must already be accessible at that point of CONFIG.SYS.
 */
static unsigned short ow32_read_file(const char __far *name, char __far *buf, unsigned short max,
                                     unsigned short __far *got)
{
    unsigned short rc;

    *got = 0;
    /* open if it exists, fail if not; read only, deny none, report errors to us instead of a popup */
    rc = DosOpen(name, (unsigned short __far *)&ow32_fh, (unsigned short __far *)&ow32_faction, 0UL, 0, 0x0001,
                 0x2040, 0UL);
    if (rc) return rc;
    while (*got < max) {
        rc = DosRead(ow32_fh, buf + *got, (unsigned short)(max - *got), (unsigned short __far *)&ow32_fgot);
        if (rc || !ow32_fgot) break;
        *got = (unsigned short)(*got + ow32_fgot);
    }
    DosClose(ow32_fh);
    return rc;
}

#endif
