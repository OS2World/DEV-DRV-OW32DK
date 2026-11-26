; physvirt.asm - OW32DK: DevHelp PhysToVirt for the 16-bit part of a driver.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; DevHelp PhysToVirt (function 15h), OS/2 Physical Device Driver Reference:
;   AX:BX = 32-bit physical address, CX = length (below 64 KB), DH = 1 (result in ES:DI); carry set on error.
; The address stays valid until the strategy routine returns, the driver blocks or PhysToVirt is called again.
; The 32-bit core turns the 16:16 result into a flat pointer with KernSelToFlat.
;
; unsigned short far pascal PHYSTOVIRT(unsigned long phys, unsigned short cb, void far * far *pvirt);
;   returns 0, or 1 on failure.  The driver must define "Device_Help" (far pointer from the INIT packet).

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
