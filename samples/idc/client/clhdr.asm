; clhdr.asm - OW32IDCC.SYS: device header and strategy entry of the IDC client.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Must be linked FIRST (the device header is at offset 0 of the data group).

        .386p

_DATA   segment word public 'DATA' use16
        dd      -1
        dw      89C0h                   ; character device, open/close, level 3, generic IOCtl
        dw      offset strategy_entry
        dw      0
        db      'OW32CLI$'
        db      8 dup (0)
        dd      0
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
