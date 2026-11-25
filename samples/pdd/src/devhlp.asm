; devhlp.asm - the DevHlp call of the sample that C cannot express: PhysToVirt.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; DevHlp PhysToVirt (function 15h), as described in the OS/2 Physical Device Driver Reference:
;   AX:BX = 32-bit physical address, CX = length, DH = 1 (result in ES:DI); carry set on error.
; The address stays valid until the strategy routine returns or the driver blocks.
;
; unsigned short far pascal PHYSTOVIRT(unsigned long phys, unsigned short cb, void far * far *pvirt);
;   returns 0, or 1 on failure.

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

        public  PHYSTOVIRT
PHYSTOVIRT proc far
        push    bp
        mov     bp, sp                  ; bp+2 far return, bp+6 pvirt (4), bp+10 cb (2), bp+12 phys (4)
        push    si
        push    di
        push    es
        mov     bx, word ptr [bp + 12]  ; physical address, low word
        mov     ax, word ptr [bp + 14]  ; high word
        mov     cx, word ptr [bp + 10]
        mov     dx, 0115h               ; DH = 1: return in ES:DI; DL = 15h: PhysToVirt
        call    dword ptr [_Device_Help]
        jc      short p2v_fail
        push    es
        push    di
        les     bx, dword ptr [bp + 6]  ; where to store the 16:16 address
        pop     word ptr es:[bx]
        pop     word ptr es:[bx + 2]
        xor     ax, ax
        jmp     short p2v_done
p2v_fail:
        mov     ax, 1
p2v_done:
        pop     es
        pop     di
        pop     si
        pop     bp
        retf    10
PHYSTOVIRT endp
_TEXT   ends

        end
