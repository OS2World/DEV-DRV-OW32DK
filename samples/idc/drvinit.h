/*
 * drvinit.h - what both IDC sample drivers share: request packets and the INIT work (boot messages /V /Q /W /AA,
 * end of resident code and data).  Included once by each driver's 16-bit C file.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 * The message and parameter code follows init.c of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
 */
#ifndef OW32_DRVINIT_H_INCLUDED
#define OW32_DRVINIT_H_INCLUDED

#define VER_STRING "0.20"

typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;

extern BYTE end_of_code;
extern BYTE end_of_data;

extern WORD __far __pascal DosRead(WORD hf, void __far *buf, WORD len, WORD __far *got);
extern WORD __far __pascal DosWrite(WORD hf, void __far *buf, WORD len, WORD __far *done);
extern WORD __far __pascal DosBeep(WORD freq, WORD ms);

typedef struct {
    BYTE    length;
    BYTE    unit;
    BYTE    command;
    WORD    status;
    BYTE    reserved[8];
} RPHEADER;

typedef struct {
    RPHEADER h;
    BYTE    units;
    void __far *devHelp;
    char __far *args;
    BYTE    drive;
} RPINIT_IN;

typedef struct {
    RPHEADER h;
    BYTE    units;
    WORD    endCode;
    WORD    endData;
    void __far *bpb;
    WORD    status2;
} RPINIT_OUT;

typedef struct {
    RPHEADER h;
    BYTE    category;
    BYTE    function;
    void __far *parm;
    void __far *data;
    WORD    sfn;
    WORD    parmLen;
    WORD    dataLen;
} RPIOCTL;

#define CMD_INIT          0
#define CMD_OPEN          13
#define CMD_CLOSE         14
#define CMD_IOCTL         16

#define ST_DONE           0x0100
#define ST_ERROR          0x8000
#define ERR_BAD_COMMAND   0x0003
#define ERR_GENERAL       0x000C

void (__far *Device_Help)(void);        /* filled by INIT */

static int fQuiet, fVerbose, fWait, fBeep;
static char msgLine[100];
static char msgText[100];
static WORD msgDone, msgGot;
static BYTE msgKey;

static int upc(int c)
{
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

/* "<name>: <text>" on one line */
static void emit(const char *name, const char *text)
{
    int k = 0, i;

    if (fQuiet) return;
    for (i = 0; name[i] && k < 90; i++) msgLine[k++] = name[i];
    msgLine[k++] = ':'; msgLine[k++] = ' ';
    for (i = 0; text[i] && k < 97; i++) msgLine[k++] = text[i];
    msgLine[k++] = '\r'; msgLine[k++] = '\n';
    DosWrite(1, (void __far *)msgLine, k, (WORD __far *)&msgDone);
}

static void parseArgs(const char __far *p)
{
    if (p == 0) return;
    while (*p == ' ' || *p == '\t') p++;
    while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') p++;
    for (;;) {
        while (*p == ' ' || *p == '\t') p++;
        if (*p == 0 || *p == '\r' || *p == '\n') break;
        if (*p == '/' || *p == '-') {
            p++;
            if (upc(p[0]) == 'A' && upc(p[1]) == 'A') { fBeep = 1; p += 2; }
            else {
                switch (upc(*p)) {
                case 'V': fVerbose = 1; break;
                case 'Q': fQuiet = 1;   break;
                case 'W': fWait = 1;    break;
                default:  break;
                }
                if (*p) p++;
            }
        } else {
            while (*p && *p != ' ' && *p != '\t') p++;
        }
    }
}

static void drvInit(RPINIT_IN __far *in, const char *name)
{
    RPINIT_OUT __far *out = (RPINIT_OUT __far *)in;

    Device_Help = (void (__far *)(void))in->devHelp;
    parseArgs((const char __far *)in->args);
    if (fVerbose) {
        static const char t[] = "Version " VER_STRING " (built " __DATE__ ")";
        int i;
        for (i = 0; i < sizeof t; i++) msgText[i] = t[i];
        emit(name, msgText);
    }
    out->units   = 0;
    out->endCode = (WORD)&end_of_code;
    out->endData = (WORD)&end_of_data;
    out->h.status = ST_DONE;
    if (fWait && !fQuiet) {
        emit(name, "Press any key to continue.");
        DosRead(0, (void __far *)&msgKey, 1, (WORD __far *)&msgGot);
    }
    if (fBeep)
        DosBeep(1000, 120);
}

#endif
