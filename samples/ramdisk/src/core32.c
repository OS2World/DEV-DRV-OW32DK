/*
 * core32.c - the 32-bit core of the OW32DK RAM disk sample: owns the disk memory, formats it and copies sectors.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 *
 * Built with wcc386 -zc -nd=C32 (see doc\ARCHITECTURE.md).
 */
#include "ramdisk.h"

#define ERR_FAILED   1
#define DISK_BYTES   (TOTAL_SECTORS * SECTOR_BYTES)

static unsigned char *disk;             /* DISK_BYTES of fixed kernel memory; set when formatted */
static unsigned long  setupFailed;

static void Fill(unsigned char *p, unsigned long n, unsigned char v)
{
    unsigned long i;
    for (i = 0; i < n; i++) p[i] = v;
}

static void Put(unsigned char *p, const void *src, unsigned long n)
{
    unsigned long i;
    for (i = 0; i < n; i++) p[i] = ((const unsigned char *)src)[i];
}

/* an empty FAT12 file system with a volume label */
static void Format(unsigned char *disk)
{
    static const struct ow32_bpb bpb = OW32_BPB_INIT;
    unsigned char *boot = disk, *fat, *root;
    unsigned long f;

    Fill(disk, DISK_BYTES, 0);

    boot[0] = 0xEB; boot[1] = 0x3C; boot[2] = 0x90;     /* jump and no-operation               */
    Put(boot + 3, "OW32RAM ", 8);                       /* OEM name                            */
    Put(boot + 11, &bpb, 25);                           /* the BPB up to the large sector count */
    boot[36] = 0x80;                                    /* drive number                        */
    boot[38] = 0x29;                                    /* extended boot signature             */
    boot[39] = 0x32; boot[40] = 0x33; boot[41] = 0x57; boot[42] = 0x4F;   /* volume serial     */
    Put(boot + 43, VOLUME_LABEL, 11);
    Put(boot + 54, "FAT12   ", 8);
    boot[510] = 0x55; boot[511] = 0xAA;

    for (f = 0; f < NUM_FATS; f++) {                    /* the two FATs: media byte and end mark */
        fat = disk + (RESERVED_SECTORS + f * SEC_PER_FAT) * SECTOR_BYTES;
        fat[0] = MEDIA_BYTE; fat[1] = 0xFF; fat[2] = 0xFF;
    }

    root = disk + (RESERVED_SECTORS + NUM_FATS * SEC_PER_FAT) * SECTOR_BYTES;
    Put(root, VOLUME_LABEL, 11);                        /* root directory: the volume label    */
    root[11] = 0x08;
}

/* Called before every disk operation.  Memory cannot be allocated at INIT time (ring 3).  The allocation may wait,
   and another request can enter then: whoever comes back first publishes the disk, a second one frees its memory.
   Nothing between the last check and the publishing can wait. */
static unsigned long Setup(void)
{
    void *lin = 0, *phys = 0;

    if (disk) return 0;
    if (setupFailed) return setupFailed;
    setupFailed = KernVMAlloc(DISK_BYTES, OW32_VMA_FIXED, &lin, &phys, 0);
    if (disk) {                             /* another request was faster */
        if (!setupFailed) KernVMFree(lin);
        return 0;
    }
    if (setupFailed) return setupFailed;
    Format((unsigned char *)lin);
    disk = (unsigned char *)lin;
    return 0;
}

static unsigned long Transfer(struct ow32_call *c, int writing)
{
    unsigned long sector = c->a[1], count = c->a[2], i, n;
    unsigned long *mem, *buf;

    if (Setup()) return ERR_FAILED;
    if (sector >= TOTAL_SECTORS || count > TOTAL_SECTORS - sector) return ERR_FAILED;
    mem = (unsigned long *)(disk + sector * SECTOR_BYTES);
    buf = (unsigned long *)OW32_FLAT(c->a[0]);
    n = count * (SECTOR_BYTES / 4);
    if (writing)
        for (i = 0; i < n; i++) mem[i] = buf[i];
    else
        for (i = 0; i < n; i++) buf[i] = mem[i];
    return 0;
}

unsigned long core_dispatch(unsigned long op, struct ow32_call *pcall)
{
    switch (op) {
    case OP_SETUP: return Setup();
    case OP_READ:  return Transfer(pcall, 0);
    case OP_WRITE: return Transfer(pcall, 1);
    }
    return ERR_FAILED;
}
