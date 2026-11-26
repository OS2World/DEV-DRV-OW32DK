# Makefile.wat - Open Watcom 2.0 build of the OW32DK samples.  Run from the project root (compile_wat.cmd does this).
#
# samples\pdd: OW32PDD.SYS, a character device driver with a 32-bit core.
# samples\ifs: SAMPLE32.IFS, a file system with a 32-bit core (files over 4 GB).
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
OBJS = $(BIN)\hdr.obj $(BIN)\pdd16.obj $(BIN)\devhlp.obj $(BIN)\thunk.obj $(BIN)\down.obj $(BIN)\intr.obj $(BIN)\timer.obj $(BIN)\core32.obj $(BIN)\tail.obj

HDRS = $(SRC)\pdd.h $(SRC)\version.h $(KIT)\ow32dk.h $(KIT)\ow32pci.h

# ---- samples\ifs -------------------------------------------------------------
ISRC = samples\ifs\src
IBIN = bin\ifs
IFS = $(IBIN)\sample32.ifs
ICFLAGS = -i=$(WATCOM)\h\os21x -i=$(ISRC) -i=$(KIT) -bt=os2 -ms -s -zdp -zff -zgf -zu -zl -zq -wx
ICFLAGS32 = -i=$(ISRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -nd=C32 -wx
IOBJS = $(IBIN)\sample.obj $(IBIN)\bootmsg.obj $(IBIN)\thunk.obj $(IBIN)\core32.obj
IHDRS = $(ISRC)\ifs32.h $(ISRC)\fsd.h $(ISRC)\version.h $(ISRC)\bootmsg.h $(KIT)\ow32dk.h

all: $(DRV) $(IFS) .SYMBOLIC

$(DRV): $(OBJS)
	$(LINK) @<<
format os2 lx phys
name $(DRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(BIN)\ow32pdd.map
option description '@#OS2World:0.14#@OW32DK sample device driver with a 32-bit core'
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
option description '@#OS2World:0.14#@OW32DK sample file system with a 32-bit core'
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

clean: .SYMBOLIC
	@if exist bin\pdd\*.* del /q bin\pdd\*.* > nul
	@if exist bin\pdd rmdir bin\pdd
	@if exist bin\ifs\*.* del /q bin\ifs\*.* > nul
	@if exist bin\ifs rmdir bin\ifs
	@if exist bin rmdir bin
