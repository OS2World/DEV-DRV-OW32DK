; clidc.asm - the IDC client's DevHelp AttachDD and the call into the provider's IDC entry.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; DevHelp AttachDD (2Ah), OS/2 Physical Device Driver Reference: BX = offset of the other driver's device name,
; DI = offset of a 12-byte table (both in DS); carry set if there is no such driver or it has no IDC entry.  The
; table: three reserved words, then the protected-mode offset and code selector of the IDC entry and the data
; selector of that driver.

        .386p

extrn   _Device_Help : dword
extrn   _idcTable : word

T_OFF   equ 6
T_CS    equ 8
T_DS    equ 10

CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_DATA   segment word public 'DATA' use16
_DATA   ends
_BSS    segment word public 'BSS' use16
_BSS    ends
DGROUP  group   _DATA, CONST, CONST2, _BSS

_TEXT   segment word public 'CODE' use16
        assume  cs:_TEXT, ds:DGROUP

; unsigned short far pascal ATTACHDD(unsigned short nameOffset);   0, or 1 if not found; fills _idcTable
        public  ATTACHDD
ATTACHDD proc far
        push    bp
        mov     bp, sp                  ; bp+2 far return, bp+6 nameOffset
        push    di
        push    bx
        mov     bx, word ptr [bp + 6]
        mov     di, offset DGROUP:_idcTable
        mov     dl, 2ah
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        pop     bx
        pop     di
        pop     bp
        retf    2
ATTACHDD endp

; unsigned short far pascal CALLIDC(void far *request);   the provider's result (0 or 1)
        public  CALLIDC
CALLIDC proc far
        push    bp
        mov     bp, sp                  ; bp+6 request (offset, segment)
        pushad
        push    ds
        push    es
        les     bx, dword ptr [bp + 6]          ; ES:BX = request
        push    word ptr [_idcTable + T_CS]     ; the far address of the entry, on the stack ...
        push    word ptr [_idcTable + T_OFF]
        mov     ax, word ptr [_idcTable + T_DS] ; ... because DS now becomes the provider's
        mov     ds, ax
        mov     bp, sp
        call    dword ptr [bp]                  ; BP uses SS
        add     sp, 4
        pop     es
        pop     ds
        mov     bp, sp                  ; put AX into the saved EAX of the PUSHAD frame (28 bytes above SP)
        mov     word ptr [bp + 28], ax
        popad
        pop     bp
        retf    4
CALLIDC endp
_TEXT   ends

        end
