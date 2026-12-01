; irq.asm - the card's hardware interrupt handler of the PCnet network sample, and the DevHelp calls for it.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Based on irq.asm of the PCI and DMA sample and of the serial sample (same license).
;
; OS/2 Physical Device Driver Reference:
;   SetIRQ (1Bh):   AX = handler offset in the code segment, BX = IRQ, DH = shared (1 = shared); carry set on error
;   UnSetIRQ (1Ch): BX = IRQ; carry set if not the owner
;   EOI (31h):      AL = IRQ
;   The handler is a 16-bit far routine; it returns with carry clear if the interrupt was its device's, set if not.
; A PCI interrupt line is level triggered and may be shared, so the handler must say "not mine" when the card has
; nothing pending (the core returns 0 then).  When the card did cause it, the core has acknowledged the card; the
; handler then does the end-of-interrupt for the controller and lets nic16.c indicate the received frames.

        .386p

extrn   _Device_Help : dword
extrn   _pcnIrq : word                  ; the line, set by pcn16.c before SETIRQ
extrn   _nicIrq : near                  ; pcn16.c: indicate the frames the card has stored
extrn   CALL32I : far

OP_IRQ  equ 23                          ; keep equal to pcn.h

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

pcn_irq proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        cli
        cld
        push    OP_IRQ
        call    CALL32I                 ; core_interrupt: DX:AX = 1 if the card caused it
        or      ax, dx
        jz      short irq_not_ours
        mov     al, byte ptr [_pcnIrq]  ; acknowledge at the interrupt controller
        mov     dl, 31h
        call    dword ptr [_Device_Help]
        call    _nicIrq                 ; indicate what the card has stored (returns with interrupts off)
        cli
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
pcn_irq endp

; unsigned short far pascal SETIRQ(void);     0, or the error code
        public  SETIRQ
SETIRQ proc far
        mov     ax, offset pcn_irq
        mov     bx, word ptr [_pcnIrq]
        mov     dh, 1                   ; shared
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
        mov     bx, word ptr [_pcnIrq]
        mov     dl, 1ch
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
UNSETIRQ endp
_TEXT   ends

        end
