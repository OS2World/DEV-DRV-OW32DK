/*
 * ramdisk.h - the RAM disk sample: shared by the 16-bit part (ram16.c) and the 32-bit core (core32.c).
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef OW32RAM_H_INCLUDED
#define OW32RAM_H_INCLUDED

#include "ow32dk.h"

/* geometry of the disk: 8 MB, FAT12 with 4 KB clusters */
#define SECTOR_BYTES     512
#define TOTAL_SECTORS    16384UL        /* 8 MB                                      */
#define SEC_PER_CLUSTER  8
#define RESERVED_SECTORS 1
#define NUM_FATS         2
#define ROOT_ENTRIES     512            /* 32 sectors                                */
#define SEC_PER_FAT      6
#define SEC_PER_TRACK    32
#define NUM_HEADS        1
#define CYLINDERS        (TOTAL_SECTORS / (SEC_PER_TRACK * NUM_HEADS))
#define MEDIA_BYTE       0xF8
#define VOLUME_LABEL     "OW32RAM    "  /* 11 characters                             */

#pragma pack(1)
/* BIOS parameter block (31 bytes) */
struct ow32_bpb {
    unsigned short bytesPerSector;
    unsigned char  sectorsPerCluster;
    unsigned short reservedSectors;
    unsigned char  fats;
    unsigned short rootEntries;
    unsigned short totalSectors;
    unsigned char  media;
    unsigned short sectorsPerFat;
    unsigned short sectorsPerTrack;
    unsigned short heads;
    unsigned long  hiddenSectors;
    unsigned long  largeTotalSectors;
    unsigned char  reserved[6];
};
#pragma pack()

#define OW32_BPB_INIT { SECTOR_BYTES, SEC_PER_CLUSTER, RESERVED_SECTORS, NUM_FATS, ROOT_ENTRIES, \
                        (unsigned short)TOTAL_SECTORS, MEDIA_BYTE, SEC_PER_FAT, SEC_PER_TRACK, NUM_HEADS, 0, 0, {0} }

/* operations of core_dispatch */
#define OP_SETUP     1      /* allocate and format the disk on the first call; returns 0 when usable */
#define OP_READ      2      /* a0 = 16:16 buffer, a1 = first sector, a2 = sectors; 0 or error       */
#define OP_WRITE     3      /* the same, from the buffer to the disk                                */

#define MAX_CHUNK_SECTORS  64       /* 32 KB per PhysToVirt window */

/* the driver's own IOCtl (on a DASD handle of the drive): how much went through it */
#define RAM_CATEGORY       0xA6
#define RAM_STATS          0x01
struct ow32_ramstats {
    unsigned long readRequests, sectorsRead, writeRequests, sectorsWritten;
};

#endif
