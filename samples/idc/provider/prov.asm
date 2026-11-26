; prov.asm - OW32IDCP.SYS: device header with an IDC entry, strategy entry and the IDC entry.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Must be linked FIRST (the device header is at offset 0 of the data group).

        .386p

_DATA   segment word public 'DATA' use16
        dd      -1                      ; link to the next device header
        dw      0C9C0h                  ; character device, IDC (bit 14), open/close, level 3, generic IOCtl
        dw      offset strategy_entry
        dw      offset idc_entry        ; inter-device communication entry
        db      'OW32IDC$'
        db      8 dup (0)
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
        extrn   _idc_dispatch:near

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

; the IDC entry (convention in idc.h): ES:BX = the caller's request; AX = result code, all else preserved
        public  idc_entry
idc_entry proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        push    es
        push    bx
        call    _idc_dispatch           ; 16-bit C, cdecl
        add     sp, 4
        ; put the result into the saved AX, so that POPAD returns it.  The stack from SP: GS, FS, ES, DS (8 bytes),
        ; then the PUSHAD frame, whose EAX is 28 bytes up.
        mov     bp, sp
        mov     word ptr [bp + 36], ax
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        retf
idc_entry endp
_TEXT   ends

        end
