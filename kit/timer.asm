; timer.asm - OW32DK: a periodic timer that calls the 32-bit core.
;
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; Every n timer ticks the kernel calls a handler at interrupt time; the handler runs core_interrupt(op) on the kit's
; interrupt stack (CALL32I).  One timer per driver.  DevHelp TickCount (33h) registers the handler or changes its
; period; ResetTimer (1Eh) removes it.
;
; A driver that links this object must also link kit\intr.asm, keep its DevHlp entry point in Device_Help (as the
; samples do), define OW32_INTERRUPT_STACK and core_interrupt in the core, and run OW32_INTERRUPT_SETUP() in a CALL32
; request BEFORE it starts the timer.  Start and stop it from a running request, not at INIT.
;
; C declarations (ow32timer.h):
;   unsigned short far pascal OW32TIMERSTART(unsigned short op, unsigned short ticks);   0, or 1 on failure
;   unsigned short far pascal OW32TIMERSTOP(void);                                       0, or 1 on failure

        .386p

extrn   _Device_Help : dword
extrn   CALL32I : far

CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_DATA   segment word public 'DATA' use16
ow32_timer_op   dw 0
ow32_timer_on   dw 0
_DATA   ends
_BSS    segment word public 'BSS' use16
_BSS    ends
DGROUP  group   _DATA, CONST, CONST2, _BSS

_TEXT   segment word public 'CODE' use16
        assume  cs:_TEXT, ds:DGROUP

; The handler: far call from the kernel at interrupt time, must keep every register.
ow32_timer_handler proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        push    word ptr [ow32_timer_op]
        call    CALL32I
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        retf
ow32_timer_handler endp

        public  OW32TIMERSTART
OW32TIMERSTART proc far
        push    bp
        mov     bp, sp                  ; bp+2 far return (4), bp+6 ticks, bp+8 op
        push    bx
        mov     ax, word ptr [bp + 8]
        mov     word ptr [ow32_timer_op], ax
        mov     ax, offset ow32_timer_handler
        mov     bx, word ptr [bp + 6]
        mov     dl, 33h
        call    dword ptr [_Device_Help]
        jc      short start_failed
        mov     word ptr [ow32_timer_on], 1
        xor     ax, ax
        jmp     short start_done
start_failed:
        mov     ax, 1
start_done:
        pop     bx
        pop     bp
        retf    4
OW32TIMERSTART endp

        public  OW32TIMERSTOP
OW32TIMERSTOP proc far
        xor     ax, ax
        cmp     word ptr [ow32_timer_on], 0
        je      short stop_done
        mov     ax, offset ow32_timer_handler
        mov     dl, 1eh
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        jnz     short stop_done
        mov     word ptr [ow32_timer_on], 0
stop_done:
        retf
OW32TIMERSTOP endp
_TEXT   ends

        end
