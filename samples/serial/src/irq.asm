; irq.asm - the hardware interrupt handler of the serial sample and the DevHelp calls for it.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; OS/2 Physical Device Driver Reference:
;   SetIRQ (1Bh):   AX = handler offset in the code segment, BX = IRQ, DH = shared (0 = not); carry set on error
;   UnSetIRQ (1Ch): BX = IRQ; carry set if not the owner
;   EOI (31h):      AL = IRQ
;   The handler is a 16-bit far routine; it returns with carry clear if the interrupt was its device's, set if not.
; The handler is registered only when the port is opened, never at boot.

        .386p

extrn   _Device_Help : dword
extrn   _ser16 : byte
extrn   CALL32I : far

UART_IRQ    equ 4                       ; keep equal to serial.h
OP_UART_IRQ equ 20
S16_CALLS   equ 8                       ; offsets in struct ow32_ser16
S16_CLAIMED equ 12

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

serial_irq proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        cli
        inc     dword ptr [_ser16 + S16_CALLS]
        push    OP_UART_IRQ
        call    CALL32I                 ; core_interrupt: DX:AX = 1 if the UART caused it
        or      ax, dx
        jz      short irq_not_ours
        inc     dword ptr [_ser16 + S16_CLAIMED]
        mov     al, UART_IRQ            ; acknowledge at the interrupt controller
        mov     dl, 31h
        call    dword ptr [_Device_Help]
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        clc
        retf
irq_not_ours:
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        stc
        retf
serial_irq endp

; unsigned short far pascal SETIRQ(void);     0, or the error code (not shared)
        public  SETIRQ
SETIRQ proc far
        mov     ax, offset serial_irq
        mov     bx, UART_IRQ
        mov     dh, 0
        mov     dl, 1bh
        call    dword ptr [_Device_Help]
        jc      short si_done
        xor     ax, ax
si_done:
        retf
SETIRQ endp

; unsigned short far pascal UNSETIRQ(void);   0, or 1
        public  UNSETIRQ
UNSETIRQ proc far
        mov     bx, UART_IRQ
        mov     dl, 1ch
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
UNSETIRQ endp
_TEXT   ends

        end
