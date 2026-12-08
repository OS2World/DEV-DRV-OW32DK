# Makefile.wat - Open Watcom 2.0 build of the OW32DK samples.  Run from the project root (compile_wat.cmd does this).
#
# samples\pdd: OW32PDD.SYS, a character device driver with a 32-bit core.
# samples\ifs: SAMPLE32.IFS, a file system with a 32-bit core (files over 4 GB).
# samples\ramdisk: OW32RAM.SYS, a RAM disk block device driver with a 32-bit core.
# samples\idc: OW32IDCP.SYS and OW32IDCC.SYS, driver-to-driver calls (AttachDD).
# samples\serial: OW32SER.SYS, a serial port test driver using hardware interrupts, with a 32-bit core.
# samples\usb: OW32USB.SYS, a USB client driver (a class driver of the USB system), with a 32-bit core.
# samples\notify: OW32NTF.SYS, waiting reads and event semaphore notification driven by an interrupt.
# One mixed 16/32-bit LX physical device driver: the 16-bit part (wcc, wasm), the 32-bit core (wcc386) and the
# thunk between them (wasm).

WATCOM = C:\WATCOM
CC = $(WATCOM)\binp\wcc.exe
CC32 = $(WATCOM)\binp\wcc386.exe
ASM = $(WATCOM)\binp\wasm.exe
LINK = $(WATCOM)\binp\wlink.exe

KIT = kit
SRC = samples\pdd\src
BIN = bin\pdd
DRV = $(BIN)\ow32pdd.sys

CFLAGS = -i=$(SRC) -i=$(KIT) -bt=os2 -ms -2 -s -zu -zl -zp1 -zq -wx
CFLAGS32 = -i=$(SRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
AFLAGS = -zq

# hdr.obj must be first (device header at offset 0); tail.obj ends the resident 16-bit part.
OBJS = $(BIN)\hdr.obj $(BIN)\pdd16.obj $(BIN)\devhlp.obj $(BIN)\thunk.obj $(BIN)\down.obj $(BIN)\physvirt.obj $(BIN)\intr.obj $(BIN)\timer.obj $(BIN)\core32.obj $(BIN)\tail.obj

HDRS = $(SRC)\pdd.h $(SRC)\version.h $(KIT)\ow32dk.h $(KIT)\ow32pci.h

# ---- samples\ifs -------------------------------------------------------------
ISRC = samples\ifs\src
IBIN = bin\ifs
IFS = $(IBIN)\sample32.ifs
ICFLAGS = -i=$(WATCOM)\h\os21x -i=$(ISRC) -i=$(KIT) -bt=os2 -ms -s -zdp -zff -zgf -zu -zl -zq -wx
ICFLAGS32 = -i=$(ISRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
IOBJS = $(IBIN)\sample.obj $(IBIN)\bootmsg.obj $(IBIN)\thunk.obj $(IBIN)\core32.obj
IHDRS = $(ISRC)\ifs32.h $(ISRC)\fsd.h $(ISRC)\version.h $(ISRC)\bootmsg.h $(KIT)\ow32dk.h

# ---- samples\ramdisk ----------------------------------------------------------
RSRC = samples\ramdisk\src
RBIN = bin\ramdisk
RDRV = $(RBIN)\ow32ram.sys
RCFLAGS = -i=$(RSRC) -i=$(KIT) -bt=os2 -ms -2 -s -zu -zl -zp1 -zq -wx
RCFLAGS32 = -i=$(RSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
ROBJS = $(RBIN)\hdr.obj $(RBIN)\ram16.obj $(RBIN)\physvirt.obj $(RBIN)\thunk.obj $(RBIN)\core32.obj $(RBIN)\tail.obj
RHDRS = $(RSRC)\ramdisk.h $(RSRC)\version.h $(KIT)\ow32dk.h

# ---- samples\serial -----------------------------------------------------------
SSRC = samples\serial\src
SBIN = bin\serial
SDRV = $(SBIN)\ow32ser.sys
SCFLAGS = -i=$(SSRC) -i=$(KIT) -bt=os2 -ms -2 -s -zu -zl -zp1 -zq -wx
SCFLAGS32 = -i=$(SSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
SOBJS = $(SBIN)\hdr.obj $(SBIN)\ser16.obj $(SBIN)\irq.obj $(SBIN)\intr.obj $(SBIN)\thunk.obj $(SBIN)\core32.obj $(SBIN)\tail.obj
SHDRS = $(SSRC)\serial.h $(SSRC)\version.h $(KIT)\ow32dk.h $(KIT)\ow32pci.h

# ---- samples\idc ---------------------------------------------------------------
DSRC = samples\idc
DBIN = bin\idc
DPRV = $(DBIN)\ow32idcp.sys
DCLI = $(DBIN)\ow32idcc.sys
DCFLAGS = -i=$(DSRC) -i=$(DSRC)\client -i=$(KIT) -bt=os2 -ms -2 -s -zu -zl -zp1 -zq -wx
DCFLAGS32 = -i=$(DSRC) -i=$(DSRC)\client -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
DPOBJS = $(DBIN)\prov.obj $(DBIN)\prov16.obj $(DBIN)\thunk.obj $(DBIN)\pcore32.obj $(DBIN)\tail.obj
DCOBJS = $(DBIN)\clhdr.obj $(DBIN)\cli16.obj $(DBIN)\clidc.obj $(DBIN)\thunk.obj $(DBIN)\down.obj $(DBIN)\ccore32.obj $(DBIN)\tail.obj
DHDRS = $(DSRC)\idc.h $(DSRC)\drvinit.h $(DSRC)\client\client.h $(KIT)\ow32dk.h

# ---- samples\usb ---------------------------------------------------------------
USRC = samples\usb\src
UBIN = bin\usb
UDRV = $(UBIN)\ow32usb.sys
UCFLAGS = -i=$(USRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
UCFLAGS32 = -i=$(USRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
UOBJS = $(UBIN)\hdr.obj $(UBIN)\usb16.obj $(UBIN)\thunk.obj $(UBIN)\core32.obj $(UBIN)\tail.obj
UHDRS = $(USRC)\usb.h $(USRC)\drvinit.h $(KIT)\ow32dk.h

# ---- samples\notify -------------------------------------------------------------
NSRC = samples\notify\src
NBIN = bin\notify
NDRV = $(NBIN)\ow32ntf.sys
NCFLAGS = -i=$(NSRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
NCFLAGS32 = -i=$(NSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
NOBJS = $(NBIN)\hdr.obj $(NBIN)\ntf16.obj $(NBIN)\evt.obj $(NBIN)\physvirt.obj $(NBIN)\thunk.obj $(NBIN)\intr.obj $(NBIN)\core32.obj $(NBIN)\tail.obj
NHDRS = $(NSRC)\ntf.h $(NSRC)\drvinit.h $(KIT)\ow32dk.h

# ---- samples\ndis --------------------------------------------------------------
MSRC = samples\ndis\src
MBIN = bin\ndis
MDRV = $(MBIN)\ow32nic.sys
MCFLAGS = -i=$(MSRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
MCFLAGS32 = -i=$(MSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
MOBJS = $(MBIN)\hdr.obj $(MBIN)\nic16.obj $(MBIN)\nictimer.obj $(MBIN)\physvirt.obj $(MBIN)\thunk.obj $(MBIN)\intr.obj $(MBIN)\core32.obj $(MBIN)\tail.obj
MHDRS = $(MSRC)\nic.h $(MSRC)\ndis.h $(MSRC)\version.h $(KIT)\ow32dk.h

# ---- samples\pcnet --------------------------------------------------------------
PSRC = samples\pcnet\src
PBIN = bin\pcnet
PDRV = $(PBIN)\ow32pcn.sys
PCFLAGS = -i=$(PSRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
PCFLAGS32 = -i=$(PSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
POBJS = $(PBIN)\hdr.obj $(PBIN)\pcn16.obj $(PBIN)\nictimer.obj $(PBIN)\irq.obj $(PBIN)\physvirt.obj $(PBIN)\thunk.obj $(PBIN)\intr.obj $(PBIN)\core32.obj $(PBIN)\tail.obj
PHDRS = $(PSRC)\pcn.h $(PSRC)\pcnet.h $(KIT)\ow32pci.h $(PSRC)\ndis.h $(PSRC)\version.h $(KIT)\ow32dk.h

# ---- samples\pcidma ------------------------------------------------------------
GSRC = samples\pcidma\src
GBIN = bin\pcidma
GDRV = $(GBIN)\ow32dma.sys
GCFLAGS = -i=$(GSRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
GCFLAGS32 = -i=$(GSRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
GOBJS = $(GBIN)\hdr.obj $(GBIN)\dma16.obj $(GBIN)\irq.obj $(GBIN)\intr.obj $(GBIN)\thunk.obj $(GBIN)\core32.obj $(GBIN)\tail.obj
GHDRS = $(GSRC)\dma.h $(GSRC)\drvinit.h $(KIT)\ow32dk.h $(KIT)\ow32pci.h

# ---- samples\kitsvc -----------------------------------------------------------
VSRC = samples\kitsvc\src
VBIN = bin\kitsvc
VDRV = $(VBIN)\ow32svc.sys
VCFLAGS = -i=$(VSRC) -i=$(KIT) -bt=os2 -ms -3 -s -zu -zl -zp1 -zq -wx
VCFLAGS32 = -i=$(VSRC) -i=$(KIT) -i=$(WATCOM)\h -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
VOBJS = $(VBIN)\hdr.obj $(VBIN)\svc16.obj $(VBIN)\timer.obj $(VBIN)\intr.obj $(VBIN)\thunk.obj $(VBIN)\core32.obj $(VBIN)\ow32rt.obj $(VBIN)\tail.obj
VHDRS = $(VSRC)\svc.h $(VSRC)\drvinit.h $(KIT)\ow32dk.h $(KIT)\ow32rt.h $(KIT)\ow32seg.h $(KIT)\ow32timer.h $(KIT)\ow32file.h

# ---- samples\gradd -------------------------------------------------------------
# OpenGRADD: a GRADD display driver DLL (flat 32-bit, no 16-bit part, no thunk), its failing twin, a logging filter
# (experimental), and the console test programs. Built with the DLL and program flags below, not with the driver flags.
OGSRC = samples\gradd\src
OGTST = samples\gradd\test
OGBIN = bin\gradd
OGDLL = $(OGBIN)\ogexampl.dll
OGFAIL = $(OGBIN)\ogfail.dll
OGFLT = $(OGBIN)\ogfilter.dll
OGTEST = $(OGBIN)\ogtest.exe
OGPROBE = $(OGBIN)\fbprobe.exe
OGDFLAGS = -i=$(OGSRC) -i=$(WATCOM)\h -i=$(WATCOM)\h\os2 -bt=os2 -bd -zq -s -os -w3
OGEFLAGS = -i=$(OGSRC) -i=$(WATCOM)\h -i=$(WATCOM)\h\os2 -bt=os2 -zq -w3
OGHDRS = $(OGSRC)\og.h $(OGSRC)\og_vman.h $(OGSRC)\og_fbconf.h $(OGSRC)\og_log.h
# example driver: code and data shared, resident and preloaded; the filter: shared
OGEXATTR = segment type data shared resident preload segment type code shared resident preload
OGFLATTR = segment type data shared segment type code shared
OGCORE = $(OGBIN)\d\og_fbconf.obj $(OGBIN)\d\og_core.obj $(OGBIN)\d\og_proc.obj $(OGBIN)\d\og_vman.obj $(OGBIN)\d\og_pci.obj $(OGBIN)\d\og_names.obj
OGCOREL = $(OGBIN)\d\og_fbconf.obj,$(OGBIN)\d\og_core.obj,$(OGBIN)\d\og_proc.obj,$(OGBIN)\d\og_vman.obj,$(OGBIN)\d\og_pci.obj,$(OGBIN)\d\og_names.obj

all: $(DRV) $(IFS) $(RDRV) $(SDRV) $(DPRV) $(DCLI) $(UDRV) $(NDRV) $(MDRV) $(GDRV) $(PDRV) $(VDRV) $(OGDLL) $(OGFAIL) $(OGFLT) $(OGTEST) $(OGPROBE) .SYMBOLIC

$(DRV): $(OBJS)
	$(LINK) @<<
format os2 lx phys
name $(DRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(BIN)\ow32pdd.map
option description '@#OS2World:0.24#@OW32DK sample device driver with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyIn KEE.50
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
import _KernVMAlloc KEE.60
import _KernVMFree KEE.61
import _KernAllocSpinLock KEE.10
import _KernAcquireSpinLock KEE.12
import _KernReleaseSpinLock KEE.13
import _KernAllocMutexLock KEE.20
import _KernRequestExclusiveMutex KEE.25
import _KernReleaseExclusiveMutex KEE.26
file $(BIN)\hdr.obj
file $(BIN)\pdd16.obj
file $(BIN)\devhlp.obj
file $(BIN)\thunk.obj
file $(BIN)\down.obj
file $(BIN)\physvirt.obj
file $(BIN)\intr.obj
file $(BIN)\timer.obj
file $(BIN)\core32.obj
file $(BIN)\tail.obj
<<

$(BIN)\hdr.obj: $(SRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SRC)\hdr.asm

$(BIN)\devhlp.obj: $(SRC)\devhlp.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SRC)\devhlp.asm

$(BIN)\tail.obj: $(SRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SRC)\tail.asm

$(BIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(BIN)\down.obj: $(KIT)\down.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\down.asm

$(BIN)\physvirt.obj: $(KIT)\physvirt.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\physvirt.asm

$(BIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(BIN)\timer.obj: $(SRC)\timer.asm
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SRC)\timer.asm

$(BIN)\pdd16.obj: $(SRC)\pdd16.c $(HDRS)
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(CC) $(CFLAGS) -fo=$@ $(SRC)\pdd16.c

$(BIN)\core32.obj: $(SRC)\core32.c $(HDRS)
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(CC32) $(CFLAGS32) -fo=$@ $(SRC)\core32.c

$(IFS): $(IOBJS) $(ISRC)\sample_exports.lnk
	$(LINK) @<<
format os2 lx phys
name $(IFS)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(IBIN)\sample32.map
option description '@#OS2World:0.24#@OW32DK sample file system with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
file $(IBIN)\sample.obj
file $(IBIN)\bootmsg.obj
file $(IBIN)\thunk.obj
file $(IBIN)\core32.obj
@$(ISRC)\sample_exports.lnk
<<

$(IBIN)\sample.obj: $(ISRC)\sample.c $(IHDRS)
	@if not exist bin mkdir bin
	@if not exist $(IBIN) mkdir $(IBIN)
	$(CC) $(ICFLAGS) -fo=$@ $(ISRC)\sample.c

$(IBIN)\bootmsg.obj: $(ISRC)\bootmsg.c $(IHDRS)
	@if not exist bin mkdir bin
	@if not exist $(IBIN) mkdir $(IBIN)
	$(CC) $(ICFLAGS) -fo=$@ $(ISRC)\bootmsg.c

$(IBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(IBIN) mkdir $(IBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(IBIN)\core32.obj: $(ISRC)\core32.c $(IHDRS)
	@if not exist bin mkdir bin
	@if not exist $(IBIN) mkdir $(IBIN)
	$(CC32) $(ICFLAGS32) -fo=$@ $(ISRC)\core32.c

$(RDRV): $(ROBJS)
	$(LINK) @<<
format os2 lx phys
name $(RDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(RBIN)\ow32ram.map
option description '@#OS2World:0.24#@OW32DK sample RAM disk with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernVMAlloc KEE.60
import _KernVMFree KEE.61
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
file $(RBIN)\hdr.obj
file $(RBIN)\ram16.obj
file $(RBIN)\physvirt.obj
file $(RBIN)\thunk.obj
file $(RBIN)\core32.obj
file $(RBIN)\tail.obj
<<

$(RBIN)\hdr.obj: $(RSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(RSRC)\hdr.asm

$(RBIN)\tail.obj: $(RSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(RSRC)\tail.asm

$(RBIN)\physvirt.obj: $(KIT)\physvirt.asm
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\physvirt.asm

$(RBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(RBIN)\ram16.obj: $(RSRC)\ram16.c $(RHDRS)
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(CC) $(RCFLAGS) -fo=$@ $(RSRC)\ram16.c

$(RBIN)\core32.obj: $(RSRC)\core32.c $(RHDRS)
	@if not exist bin mkdir bin
	@if not exist $(RBIN) mkdir $(RBIN)
	$(CC32) $(RCFLAGS32) -fo=$@ $(RSRC)\core32.c

$(SDRV): $(SOBJS)
	$(LINK) @<<
format os2 lx phys
name $(SDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(SBIN)\ow32ser.map
option description '@#OS2World:0.24#@OW32DK sample serial port driver with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyIn KEE.50
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
import _KernAllocSpinLock KEE.10
import _KernAcquireSpinLock KEE.12
import _KernReleaseSpinLock KEE.13
file $(SBIN)\hdr.obj
file $(SBIN)\ser16.obj
file $(SBIN)\irq.obj
file $(SBIN)\intr.obj
file $(SBIN)\thunk.obj
file $(SBIN)\core32.obj
file $(SBIN)\tail.obj
<<

$(SBIN)\hdr.obj: $(SSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SSRC)\hdr.asm

$(SBIN)\tail.obj: $(SSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SSRC)\tail.asm

$(SBIN)\irq.obj: $(SSRC)\irq.asm
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(SSRC)\irq.asm

$(SBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(SBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(SBIN)\ser16.obj: $(SSRC)\ser16.c $(SHDRS)
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(CC) $(SCFLAGS) -fo=$@ $(SSRC)\ser16.c

$(SBIN)\core32.obj: $(SSRC)\core32.c $(SHDRS)
	@if not exist bin mkdir bin
	@if not exist $(SBIN) mkdir $(SBIN)
	$(CC32) $(SCFLAGS32) -fo=$@ $(SSRC)\core32.c

$(DPRV): $(DPOBJS)
	$(LINK) @<<
format os2 lx phys
name $(DPRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
option map=$(DBIN)\ow32idcp.map
option description '@#OS2World:0.24#@OW32DK IDC sample, provider'
file $(DBIN)\prov.obj
file $(DBIN)\prov16.obj
file $(DBIN)\thunk.obj
file $(DBIN)\pcore32.obj
file $(DBIN)\tail.obj
<<

$(DCLI): $(DCOBJS)
	$(LINK) @<<
format os2 lx phys
name $(DCLI)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
option map=$(DBIN)\ow32idcc.map
option description '@#OS2World:0.24#@OW32DK IDC sample, client'
file $(DBIN)\clhdr.obj
file $(DBIN)\cli16.obj
file $(DBIN)\clidc.obj
file $(DBIN)\thunk.obj
file $(DBIN)\down.obj
file $(DBIN)\ccore32.obj
file $(DBIN)\tail.obj
<<

$(DBIN)\prov.obj: $(DSRC)\provider\prov.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(DSRC)\provider\prov.asm

$(DBIN)\clhdr.obj: $(DSRC)\client\clhdr.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(DSRC)\client\clhdr.asm

$(DBIN)\clidc.obj: $(DSRC)\client\clidc.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(DSRC)\client\clidc.asm

$(DBIN)\tail.obj: $(DSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(DSRC)\tail.asm

$(DBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(DBIN)\down.obj: $(KIT)\down.asm
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\down.asm

$(DBIN)\prov16.obj: $(DSRC)\provider\prov16.c $(DHDRS)
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(CC) $(DCFLAGS) -fo=$@ $(DSRC)\provider\prov16.c

$(DBIN)\cli16.obj: $(DSRC)\client\cli16.c $(DHDRS)
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(CC) $(DCFLAGS) -fo=$@ $(DSRC)\client\cli16.c

$(DBIN)\pcore32.obj: $(DSRC)\provider\pcore32.c $(DHDRS)
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(CC32) $(DCFLAGS32) -fo=$@ $(DSRC)\provider\pcore32.c

$(DBIN)\ccore32.obj: $(DSRC)\client\ccore32.c $(DHDRS)
	@if not exist bin mkdir bin
	@if not exist $(DBIN) mkdir $(DBIN)
	$(CC32) $(DCFLAGS32) -fo=$@ $(DSRC)\client\ccore32.c

$(UDRV): $(UOBJS)
	$(LINK) @<<
format os2 lx phys
name $(UDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(UBIN)\ow32usb.map
option description '@#OS2World:0.24#@OW32DK USB client sample with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
file $(UBIN)\hdr.obj
file $(UBIN)\usb16.obj
file $(UBIN)\thunk.obj
file $(UBIN)\core32.obj
file $(UBIN)\tail.obj
<<

$(UBIN)\hdr.obj: $(USRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(UBIN) mkdir $(UBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(USRC)\hdr.asm

$(UBIN)\tail.obj: $(USRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(UBIN) mkdir $(UBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(USRC)\tail.asm

$(UBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(UBIN) mkdir $(UBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(UBIN)\usb16.obj: $(USRC)\usb16.c $(UHDRS)
	@if not exist bin mkdir bin
	@if not exist $(UBIN) mkdir $(UBIN)
	$(CC) $(UCFLAGS) -fo=$@ $(USRC)\usb16.c

$(UBIN)\core32.obj: $(USRC)\core32.c $(UHDRS)
	@if not exist bin mkdir bin
	@if not exist $(UBIN) mkdir $(UBIN)
	$(CC32) $(UCFLAGS32) -fo=$@ $(USRC)\core32.c

$(NDRV): $(NOBJS)
	$(LINK) @<<
format os2 lx phys
name $(NDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(NBIN)\ow32ntf.map
option description '@#OS2World:0.24#@OW32DK waiting and notification sample'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
import DOSWRITE DOSCALLS.138
import DOSREAD DOSCALLS.137
import DOSBEEP DOSCALLS.50
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
import _KernAllocSpinLock KEE.10
import _KernAcquireSpinLock KEE.12
import _KernReleaseSpinLock KEE.13
file $(NBIN)\hdr.obj
file $(NBIN)\ntf16.obj
file $(NBIN)\evt.obj
file $(NBIN)\physvirt.obj
file $(NBIN)\thunk.obj
file $(NBIN)\intr.obj
file $(NBIN)\core32.obj
file $(NBIN)\tail.obj
<<

$(NBIN)\hdr.obj: $(NSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(NSRC)\hdr.asm

$(NBIN)\evt.obj: $(NSRC)\evt.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(NSRC)\evt.asm

$(NBIN)\tail.obj: $(NSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(NSRC)\tail.asm

$(NBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(NBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(NBIN)\physvirt.obj: $(KIT)\physvirt.asm
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\physvirt.asm

$(NBIN)\ntf16.obj: $(NSRC)\ntf16.c $(NHDRS)
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(CC) $(NCFLAGS) -fo=$@ $(NSRC)\ntf16.c

$(NBIN)\core32.obj: $(NSRC)\core32.c $(NHDRS)
	@if not exist bin mkdir bin
	@if not exist $(NBIN) mkdir $(NBIN)
	$(CC32) $(NCFLAGS32) -fo=$@ $(NSRC)\core32.c

$(MDRV): $(MOBJS)
	$(LINK) @<<
format os2 lx phys
name $(MDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(MBIN)\ow32nic.map
option description '@#OS2World:0.24#@OW32DK sample network adapter driver (NDIS 2.0.1 MAC) with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
library $(WATCOM)\lib286\os2\os2.lib
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
file $(MBIN)\hdr.obj
file $(MBIN)\nic16.obj
file $(MBIN)\nictimer.obj
file $(MBIN)\physvirt.obj
file $(MBIN)\thunk.obj
file $(MBIN)\intr.obj
file $(MBIN)\core32.obj
file $(MBIN)\tail.obj
<<

$(MBIN)\hdr.obj: $(MSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(MSRC)\hdr.asm

$(MBIN)\tail.obj: $(MSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(MSRC)\tail.asm

$(MBIN)\nictimer.obj: $(MSRC)\nictimer.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(MSRC)\nictimer.asm

$(MBIN)\physvirt.obj: $(KIT)\physvirt.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\physvirt.asm

$(MBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(MBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(MBIN)\nic16.obj: $(MSRC)\nic16.c $(MHDRS)
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(CC) $(MCFLAGS) -fo=$@ $(MSRC)\nic16.c

$(MBIN)\core32.obj: $(MSRC)\core32.c $(MHDRS)
	@if not exist bin mkdir bin
	@if not exist $(MBIN) mkdir $(MBIN)
	$(CC32) $(MCFLAGS32) -fo=$@ $(MSRC)\core32.c

$(PDRV): $(POBJS)
	$(LINK) @<<
format os2 lx phys
name $(PDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(PBIN)\ow32pcn.map
option description '@#OS2World:0.24#@OW32DK sample PCnet network adapter driver (NDIS 2.0.1 MAC) with DMA and a PCI interrupt'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
library $(WATCOM)\lib286\os2\os2.lib
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyIn KEE.50
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
import _KernVMAlloc KEE.60
import _KernVMFree KEE.61
import _KernAllocSpinLock KEE.10
import _KernAcquireSpinLock KEE.12
import _KernReleaseSpinLock KEE.13
file $(PBIN)\hdr.obj
file $(PBIN)\pcn16.obj
file $(PBIN)\nictimer.obj
file $(PBIN)\irq.obj
file $(PBIN)\physvirt.obj
file $(PBIN)\thunk.obj
file $(PBIN)\intr.obj
file $(PBIN)\core32.obj
file $(PBIN)\tail.obj
<<

$(PBIN)\hdr.obj: $(PSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(PSRC)\hdr.asm

$(PBIN)\tail.obj: $(PSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(PSRC)\tail.asm

$(PBIN)\irq.obj: $(PSRC)\irq.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(PSRC)\irq.asm

$(PBIN)\nictimer.obj: $(PSRC)\nictimer.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(PSRC)\nictimer.asm

$(PBIN)\physvirt.obj: $(KIT)\physvirt.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\physvirt.asm

$(PBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(PBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(PBIN)\pcn16.obj: $(PSRC)\pcn16.c $(PHDRS)
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(CC) $(PCFLAGS) -fo=$@ $(PSRC)\pcn16.c

$(PBIN)\core32.obj: $(PSRC)\core32.c $(PHDRS)
	@if not exist bin mkdir bin
	@if not exist $(PBIN) mkdir $(PBIN)
	$(CC32) $(PCFLAGS32) -fo=$@ $(PSRC)\core32.c

$(GDRV): $(GOBJS)
	$(LINK) @<<
format os2 lx phys
name $(GDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(GBIN)\ow32dma.map
option description '@#OS2World:0.24#@OW32DK sample PCI and DMA device driver with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
library $(WATCOM)\lib286\os2\os2.lib
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyIn KEE.50
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
import _KernVMAlloc KEE.60
import _KernVMFree KEE.61
import _KernAllocSpinLock KEE.10
import _KernAcquireSpinLock KEE.12
import _KernReleaseSpinLock KEE.13
file $(GBIN)\hdr.obj
file $(GBIN)\dma16.obj
file $(GBIN)\irq.obj
file $(GBIN)\intr.obj
file $(GBIN)\thunk.obj
file $(GBIN)\core32.obj
file $(GBIN)\tail.obj
<<

$(GBIN)\hdr.obj: $(GSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(GSRC)\hdr.asm

$(GBIN)\tail.obj: $(GSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(GSRC)\tail.asm

$(GBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(GBIN)\irq.obj: $(GSRC)\irq.asm
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(GSRC)\irq.asm

$(GBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(GBIN)\dma16.obj: $(GSRC)\dma16.c $(GHDRS)
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(CC) $(GCFLAGS) -fo=$@ $(GSRC)\dma16.c

$(GBIN)\core32.obj: $(GSRC)\core32.c $(GHDRS)
	@if not exist bin mkdir bin
	@if not exist $(GBIN) mkdir $(GBIN)
	$(CC32) $(GCFLAGS32) -fo=$@ $(GSRC)\core32.c

$(VDRV): $(VOBJS)
	$(LINK) @<<
format os2 lx phys
name $(VDRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(VBIN)\ow32svc.map
option description '@#OS2World:0.24#@OW32DK kit services sample driver with a 32-bit core'
segment type CODE PRELOAD EXECUTEREAD SHARED
segment type DATA PRELOAD SHARED
library $(WATCOM)\lib286\os2\os2.lib
import Dos32FlatCS DOSCALLS.369
import Dos32FlatDS DOSCALLS.370
import _KernCopyIn KEE.50
import _KernCopyOut KEE.51
import _KernSelToFlat KEE.66
import KernSelToFlat KEE.66
import KernThunkStackTo16 KEE.40
import KernThunkStackTo32 KEE.41
file $(VBIN)\hdr.obj
file $(VBIN)\svc16.obj
file $(VBIN)\timer.obj
file $(VBIN)\intr.obj
file $(VBIN)\thunk.obj
file $(VBIN)\core32.obj
file $(VBIN)\ow32rt.obj
file $(VBIN)\tail.obj
<<

$(VBIN)\hdr.obj: $(VSRC)\hdr.asm
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(VSRC)\hdr.asm

$(VBIN)\tail.obj: $(VSRC)\tail.asm
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(VSRC)\tail.asm

$(VBIN)\thunk.obj: $(KIT)\thunk.asm
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\thunk.asm

$(VBIN)\intr.obj: $(KIT)\intr.asm
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\intr.asm

$(VBIN)\timer.obj: $(KIT)\timer.asm
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(ASM) $(AFLAGS) -fo=$@ $(KIT)\timer.asm

$(VBIN)\svc16.obj: $(VSRC)\svc16.c $(VHDRS)
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(CC) $(VCFLAGS) -fo=$@ $(VSRC)\svc16.c

$(VBIN)\core32.obj: $(VSRC)\core32.c $(VHDRS)
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(CC32) $(VCFLAGS32) -fo=$@ $(VSRC)\core32.c

$(VBIN)\ow32rt.obj: $(KIT)\ow32rt.c $(KIT)\ow32rt.h
	@if not exist bin mkdir bin
	@if not exist $(VBIN) mkdir $(VBIN)
	$(CC32) $(VCFLAGS32) -fo=$@ $(KIT)\ow32rt.c

# ---- samples\gradd rules --------------------------------------------------
$(OGBIN)\d\og_fbconf.obj: $(OGSRC)\og_fbconf.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_fbconf.c

$(OGBIN)\d\og_core.obj: $(OGSRC)\og_core.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_core.c

$(OGBIN)\d\og_proc.obj: $(OGSRC)\og_proc.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_proc.c

$(OGBIN)\d\og_vman.obj: $(OGSRC)\og_vman.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_vman.c

$(OGBIN)\d\og_pci.obj: $(OGSRC)\og_pci.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_pci.c

$(OGBIN)\d\og_names.obj: $(OGSRC)\og_names.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_names.c

$(OGBIN)\d\gradd_example.obj: $(OGSRC)\gradd_example.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\gradd_example.c

$(OGBIN)\d\backend_example.obj: $(OGSRC)\backend_example.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\backend_example.c

$(OGBIN)\d\og_log.obj: $(OGSRC)\og_log.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\og_log.c

$(OGBIN)\d\gradd_filter.obj: $(OGSRC)\gradd_filter.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -fo=$@ $(OGSRC)\gradd_filter.c

$(OGBIN)\d\backend_fail.obj: $(OGSRC)\backend_example.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGDFLAGS) -dOG_EXAMPLE_FAIL -fo=$@ $(OGSRC)\backend_example.c

$(OGBIN)\d\og_r0.obj: $(OGSRC)\og_r0.asm
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(ASM) $(AFLAGS) -fo=$@ $(OGSRC)\og_r0.asm

$(OGBIN)\e\og_vman.obj: $(OGSRC)\og_vman.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGSRC)\og_vman.c

$(OGBIN)\e\og_pci.obj: $(OGSRC)\og_pci.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGSRC)\og_pci.c

$(OGBIN)\e\og_log.obj: $(OGSRC)\og_log.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGSRC)\og_log.c

$(OGBIN)\e\og_fbconf.obj: $(OGSRC)\og_fbconf.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGSRC)\og_fbconf.c

$(OGBIN)\e\ogtest.obj: $(OGTST)\ogtest.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGTST)\ogtest.c

$(OGBIN)\e\fbprobe.obj: $(OGTST)\fbprobe.c $(OGHDRS)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(CC32) $(OGEFLAGS) -fo=$@ $(OGTST)\fbprobe.c

$(OGDLL): $(OGBIN)\d\gradd_example.obj $(OGBIN)\d\backend_example.obj $(OGCORE)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(LINK) system os2v2_dll $(OGEXATTR) name $@ file $(OGBIN)\d\gradd_example.obj,$(OGBIN)\d\backend_example.obj,$(OGCOREL) option quiet,map=$(OGBIN)\ogexampl.map library os2386 export HWEntry.1 resident

$(OGFAIL): $(OGBIN)\d\gradd_example.obj $(OGBIN)\d\backend_fail.obj $(OGCORE)
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(LINK) system os2v2_dll $(OGEXATTR) name $@ file $(OGBIN)\d\gradd_example.obj,$(OGBIN)\d\backend_fail.obj,$(OGCOREL) option quiet,map=$(OGBIN)\ogfail.map library os2386 export HWEntry.1 resident

$(OGFLT): $(OGBIN)\d\og_r0.obj $(OGBIN)\d\gradd_filter.obj $(OGBIN)\d\og_log.obj $(OGBIN)\d\og_names.obj $(OGBIN)\d\og_vman.obj
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(LINK) system os2v2_dll $(OGFLATTR) name $@ file $(OGBIN)\d\og_r0.obj,$(OGBIN)\d\gradd_filter.obj,$(OGBIN)\d\og_log.obj,$(OGBIN)\d\og_names.obj,$(OGBIN)\d\og_vman.obj option quiet,map=$(OGBIN)\ogfilter.map library os2386 export HWEntry.1 resident

$(OGTEST): $(OGBIN)\e\ogtest.obj $(OGBIN)\e\og_vman.obj $(OGBIN)\e\og_pci.obj $(OGBIN)\e\og_log.obj $(OGBIN)\e\og_fbconf.obj
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(LINK) system os2v2 name $@ file $(OGBIN)\e\ogtest.obj,$(OGBIN)\e\og_vman.obj,$(OGBIN)\e\og_pci.obj,$(OGBIN)\e\og_log.obj,$(OGBIN)\e\og_fbconf.obj option quiet

$(OGPROBE): $(OGBIN)\e\fbprobe.obj $(OGBIN)\e\og_vman.obj $(OGBIN)\e\og_pci.obj
	@if not exist bin mkdir bin
	@if not exist $(OGBIN) mkdir $(OGBIN)
	@if not exist $(OGBIN)\d mkdir $(OGBIN)\d
	@if not exist $(OGBIN)\e mkdir $(OGBIN)\e
	$(LINK) system os2v2 name $@ file $(OGBIN)\e\fbprobe.obj,$(OGBIN)\e\og_vman.obj,$(OGBIN)\e\og_pci.obj option quiet


clean: .SYMBOLIC
	@if exist bin\pdd\*.* del /q bin\pdd\*.* > nul
	@if exist bin\pdd rmdir bin\pdd
	@if exist bin\ifs\*.* del /q bin\ifs\*.* > nul
	@if exist bin\ifs rmdir bin\ifs
	@if exist bin\ramdisk\*.* del /q bin\ramdisk\*.* > nul
	@if exist bin\ramdisk rmdir bin\ramdisk
	@if exist bin\serial\*.* del /q bin\serial\*.* > nul
	@if exist bin\serial rmdir bin\serial
	@if exist bin\idc\*.* del /q bin\idc\*.* > nul
	@if exist bin\idc rmdir bin\idc
	@if exist bin\usb\*.* del /q bin\usb\*.* > nul
	@if exist bin\usb rmdir bin\usb
	@if exist bin\notify\*.* del /q bin\notify\*.* > nul
	@if exist bin\notify rmdir bin\notify
	@if exist bin\ndis\*.* del /q bin\ndis\*.* > nul
	@if exist bin\ndis rmdir bin\ndis
	@if exist bin\pcidma\*.* del /q bin\pcidma\*.* > nul
	@if exist bin\pcidma rmdir bin\pcidma
	@if exist bin\kitsvc\*.* del /q bin\kitsvc\*.* > nul
	@if exist bin\kitsvc rmdir bin\kitsvc
	@if exist bin\pcnet\*.* del /q bin\pcnet\*.* > nul
	@if exist bin\pcnet rmdir bin\pcnet
	@if exist bin\gradd\d\*.* del /q bin\gradd\d\*.* > nul
	@if exist bin\gradd\d rmdir bin\gradd\d
	@if exist bin\gradd\e\*.* del /q bin\gradd\e\*.* > nul
	@if exist bin\gradd\e rmdir bin\gradd\e
	@if exist bin\gradd\*.* del /q bin\gradd\*.* > nul
	@if exist bin\gradd rmdir bin\gradd
	@if exist bin rmdir bin
