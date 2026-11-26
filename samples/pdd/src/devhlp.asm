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

; DevHlp ProcBlock (function 4): wait for an event with a time limit.  AX:BX = event id, DI:CX = milliseconds,
; DH = 0 (interruptible).  Nothing ever wakes these event ids, so a wait ends by time-out.
; Carry clear: woken; carry set and zero set: time-out; carry set, zero clear: interrupted.
;
; unsigned short far pascal PROCBLOCK(unsigned long event, unsigned long ms);   0 woken, 1 time-out, 2 interrupted
        public  PROCBLOCK
PROCBLOCK proc far
        push    bp
        mov     bp, sp                  ; bp+2 far return, bp+6 ms (4), bp+10 event (4)
        push    ds
        push    es
        push    bx
        push    si
        push    di
        mov     cx, word ptr [bp + 6]
        mov     di, word ptr [bp + 8]
        mov     bx, word ptr [bp + 10]
        mov     ax, word ptr [bp + 12]
        xor     dh, dh
        mov     dl, 4
        call    dword ptr [_Device_Help]
        mov     ax, 0
        jnc     short pb_done
        mov     ax, 1
        jz      short pb_done
        mov     ax, 2
pb_done:
        pop     di
        pop     si
        pop     bx
        pop     es
        pop     ds
        pop     bp
        retf    8
PROCBLOCK endp

_TEXT   ends

        end
