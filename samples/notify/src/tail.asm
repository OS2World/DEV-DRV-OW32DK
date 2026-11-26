; tail.asm - end-of-resident markers of the waiting and notification sample
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Based on tail.asm of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
;
; This object must be linked LAST of the 16-bit objects.  The INIT command reports these offsets to the kernel as
; the end of the code and data that stay resident.

        .386p

_DATA   segment word public 'DATA' use16
_DATA   ends
CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends

_BSS    segment word public 'BSS' use16
_BSS    ends

; The marker has a segment of its own so that it is the last thing in the data group.  Note that data segments of
; the 32-bit compiler are NOT in that group: the linker places them after it, so they would not stay resident.
; The core is therefore built with wcc386 -zc (constants in the code segment) and has no writable globals.
Z_ENDDATA segment word public 'BSS' use16
        public  _end_of_data
_end_of_data label byte
Z_ENDDATA ends

DGROUP  group   _DATA, CONST, CONST2, _BSS, Z_ENDDATA

_TEXT   segment word public 'CODE' use16
        public  _end_of_code
_end_of_code label byte
_TEXT   ends

        end
