/* fsc32.c - ask the 32-bit sample IFS (FSD name SAMPLE32) to run its 32-bit core: DosFSCtl function 0x8001.
   Expected return code 1246 (0x04DE): 32-bit code ran on the flat stack and came back. */
#define INCL_DOS
#define INCL_DOSERRORS
#define INCL_DOSFILEMGR
#include <os2.h>
#include <stdio.h>

int main(void)
{
    char data[16] = {0};
    ULONG dl = 0, pl = 0;
    USHORT parm = 0;
    ULONG rc;

    pl = sizeof parm;
    rc = DosFSCtl(data, sizeof data, &dl, &parm, sizeof parm, &pl, 0x8001, (PCSZ) "SAMPLE32", (HFILE) -1, FSCTL_FSDNAME);
    printf("DosFSCtl(0x8001) rc=%lu (0x%lX)\n", rc, rc);
    return (int) rc;
}
