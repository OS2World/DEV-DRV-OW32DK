; devhlp.asm - the DevHlp call of the sample that C cannot express: PhysToVirt.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; (PhysToVirt is in kit\physvirt.asm.)

        .386p

extrn   _Device_Help : dword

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

; DevHlp VirtToLin (function 5Bh): AX = selector, ESI = offset; returns EAX = linear address, carry set on error.
;
; unsigned long far pascal VIRTTOLIN(unsigned short sel, unsigned long off);   returns 0 on failure
        public  VIRTTOLIN
VIRTTOLIN proc far
        push    bp
        mov     bp, sp                  ; bp+2 far return, bp+6 off (4), bp+10 sel (2)
        push    esi
        push    es
        mov     ax, word ptr [bp + 10]
        mov     esi, dword ptr [bp + 6]
        mov     dl, 5bh
        call    dword ptr [_Device_Help]
        jnc     short v2l_ok
        xor     eax, eax
v2l_ok:
        mov     edx, eax                ; result in DX:AX
        shr     edx, 16
        pop     es
        pop     esi
        pop     bp
        retf    6
VIRTTOLIN endp

_TEXT   ends

        end
