# Makefile.wat - Open Watcom 2.0 build of the OW32DK samples.  Run from the project root (compile_wat.cmd does this).
#
# samples\pdd: OW32PDD.SYS, a character device driver with a 32-bit core.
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
CFLAGS32 = -i=$(SRC) -i=$(KIT) -bt=os2 -3 -mf -ecc -s -zl -zc -zq -nt=_TEXT32 -nc=CODE -wx
AFLAGS = -zq

# hdr.obj must be first (device header at offset 0); tail.obj ends the resident 16-bit part.
OBJS = $(BIN)\hdr.obj $(BIN)\pdd16.obj $(BIN)\devhlp.obj $(BIN)\thunk.obj $(BIN)\core32.obj $(BIN)\tail.obj

HDRS = $(SRC)\pdd.h $(SRC)\version.h $(KIT)\ow32dk.h

all: $(DRV) .SYMBOLIC

$(DRV): $(OBJS)
	$(LINK) @<<
format os2 lx phys
name $(DRV)
option mixed1632
option nodefaultlibs
option stack=0
option quiet
option map=$(BIN)\ow32pdd.map
option description '@#OS2World:0.10#@OW32DK sample device driver with a 32-bit core'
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
file $(BIN)\hdr.obj
file $(BIN)\pdd16.obj
file $(BIN)\devhlp.obj
file $(BIN)\thunk.obj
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

$(BIN)\pdd16.obj: $(SRC)\pdd16.c $(HDRS)
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(CC) $(CFLAGS) -fo=$@ $(SRC)\pdd16.c

$(BIN)\core32.obj: $(SRC)\core32.c $(HDRS)
	@if not exist bin mkdir bin
	@if not exist $(BIN) mkdir $(BIN)
	$(CC32) $(CFLAGS32) -fo=$@ $(SRC)\core32.c

clean: .SYMBOLIC
	@if exist bin\pdd\*.* del /q bin\pdd\*.* > nul
	@if exist bin\pdd rmdir bin\pdd
	@if exist bin rmdir bin
