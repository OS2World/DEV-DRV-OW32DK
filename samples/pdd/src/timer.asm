; timer.asm - the timer handler of the sample and the two DevHelp timer calls.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; DevHelp SetTimer (1Dh) / ResetTimer (1Eh): AX = offset of the handler in the driver's code segment; carry on error.
; The kernel calls the handler at interrupt time on every timer tick, with a far call; it ends with RETF and must
; preserve all registers.  The handler is armed and disarmed only by an IOCtl, never at boot.

        .386p

extrn   _Device_Help : dword
extrn   _tick16 : dword
extrn   _timerMode : word
extrn   CALL32I : far

OP_TICK equ 20                          ; keep equal to pdd.h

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

; the handler: mode 1 counts in 16-bit code only, mode 2 also calls the 32-bit core
timer_handler proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        inc     dword ptr [_tick16]
        cmp     word ptr [_timerMode], 2
        jne     short th_done
        push    OP_TICK
        call    CALL32I
th_done:
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        retf
timer_handler endp

; unsigned short far pascal SETTIMER(void);    0, or 1 on failure
        public  SETTIMER
SETTIMER proc far
        mov     ax, offset timer_handler
        mov     dl, 1dh
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
SETTIMER endp

; unsigned short far pascal RESETTIMER(void);  0, or 1 on failure
        public  RESETTIMER
RESETTIMER proc far
        mov     ax, offset timer_handler
        mov     dl, 1eh
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
RESETTIMER endp
_TEXT   ends

        end
