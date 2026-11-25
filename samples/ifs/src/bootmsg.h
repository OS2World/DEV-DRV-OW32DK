/*
 * Sample IFS driver (Open Watcom) - boot messages and parameters.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */

#ifndef SAMPLEIFS_BOOTMSG_H_INCLUDED
#define SAMPLEIFS_BOOTMSG_H_INCLUDED

/* Handle the IFS= line parameters (/V /Q /W /AA) and print the boot messages.
   Returns 0, or an OS/2 error code if the driver must not load. */
int BootInit(char far *pcParm);

#endif
