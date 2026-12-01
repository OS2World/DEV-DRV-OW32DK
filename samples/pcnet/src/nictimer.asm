; nictimer.asm - the slow timer of the PCnet network sample: it only picks up frames the interrupt handler could not indicate.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Based on timer.asm of the OW32DK character device sample.
;
; DevHelp SetTimer (1Dh): AX = offset of the handler in the driver's code segment; carry set on error.  The kernel
; calls the handler at interrupt time on every timer tick with a far call; it ends with RETF and must preserve all
; registers.  This driver arms the timer when a protocol binds and never removes it.

        .386p

extrn   _Device_Help : dword
extrn   _nicTick : near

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

nic_timer proc far
        pushfd
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        cld
        call    _nicTick
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        popfd
        retf
nic_timer endp

; unsigned short far pascal SETTIMER(void);    0, or 1 on failure
        public  SETTIMER
SETTIMER proc far
        mov     ax, offset nic_timer
        mov     dl, 1dh
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
SETTIMER endp
_TEXT   ends

        end
