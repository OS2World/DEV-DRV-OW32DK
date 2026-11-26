; hdr.asm - device header, strategy entry and segment layout of OW32RAM.SYS (OW32DK RAM disk sample)
;
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Based on hdr.asm of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
;
; This object must be linked FIRST: the device header has to sit at offset 0 of the data group, and the data group
; has to be the first object of the module.

        .386p

_DATA   segment word public 'DATA' use16
; ---- device header (block device) ---------------------------------------------
        dd      -1                      ; link to the next device header
        dw      2180h                   ; block device (bit 15 clear), BPB decides the media (bit 13),
                                        ; level 3 (bits 7-9: capability strip)
        dw      offset strategy_entry   ; strategy entry point
        dw      0                       ; no inter-device communication entry
        db      1                       ; block device: number of units
        db      7 dup (0)
        db      8 dup (0)               ; reserved
        dd      0                       ; capability bits strip (none)
_DATA   ends

CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_BSS    segment word public 'BSS' use16
_BSS    ends

DGROUP  group   _DATA, CONST, CONST2, _BSS

_TEXT   segment word public 'CODE' use16
        assume  cs:_TEXT, ds:DGROUP
        extrn   _strategy:near

; Strategy entry: ES:BX points at the request packet.  The C routine takes the far pointer on the stack (cdecl).
        public  strategy_entry
strategy_entry proc far
        push    ds
        push    es
        push    bx
        mov     ax, DGROUP
        mov     ds, ax
        call    _strategy
        add     sp, 4
        pop     ds
        ret
strategy_entry endp
_TEXT   ends

        end
