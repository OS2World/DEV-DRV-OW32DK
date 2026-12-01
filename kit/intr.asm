; intr.asm - OW32DK: entry into the 32-bit core at INTERRUPT time (a timer handler, an interrupt handler).
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
;       unsigned long far pascal CALL32I(unsigned short op);            (called from 16-bit code, ring 0)
;
; calls the core function (32 bit, cdecl)   unsigned long core_interrupt(unsigned long op);
;
; It does not use KernThunkStackTo32: at interrupt time the processor is not on a program's kernel stack.  Instead it
; switches to a private flat stack that the core provides (OW32_INTERRUPT_STACK in ow32dk.h) and switches back to
; exactly the same SS:ESP.  Interrupts are disabled for the whole call, which keeps other calls on the SAME processor
; away.  Another processor can still arrive, so a lock guards the stack: it is taken before the switch to the stack
; and released after the switch back; a processor that finds it taken spins until it is free.  So core_interrupt runs
; on one processor at a time.  ow32_istack_waits counts the calls that had to wait.
;
; All registers except EAX, ECX, EDX and the flags are preserved (the caller's handler saves the rest itself).
; Link this file only into drivers that provide core_interrupt and the stack.

.386p

extrn Dos32FlatCS : abs
extrn Dos32FlatDS : abs
extrn _core_interrupt : near
extrn _ow32_istack : byte
extrn _ow32_istack_lock : dword
extrn _ow32_istack_waits : dword
extrn _ow32_istack_ss : dword

OW32_ISTACK_BYTES equ 4096              ; keep equal to ow32dk.h

_TEXT segment word public 'CODE' use16
        assume  cs:_TEXT

public CALL32I
CALL32I proc far
        pushfd
        cli
        push    ebp
        mov     ebp, esp                ; bp+0 saved EBP, bp+4 saved EFLAGS, bp+8 far return, bp+12 op
        push    ds                      ; bp - 2
        push    es                      ; bp - 4
        push    ebx                     ; bp - 8
        push    esi                     ; bp - 12
        push    edi                     ; bp - 16
        movzx   esi, word ptr [bp + 12] ; op

        db      66h, 0eah               ; jmp far 16:32 into the flat code segment
        dd      offset istub
        dw      Dos32FlatCS

iret16:
        mov     edx, eax                ; result in DX:AX
        shr     edx, 16
        lea     sp, [bp - 16]
        pop     edi
        pop     esi
        pop     ebx
        pop     es
        pop     ds
        pop     ebp
        popfd
        retf    2
CALL32I endp
_TEXT ends

_TEXT32 segment word public 'CODE' use32
        assume  cs:_TEXT32

istub:
        mov     ax, Dos32FlatDS
        mov     ds, ax
        mov     es, ax

        ; The stack selector is the one a CALL32 call ran on, saved by OW32_INTERRUPT_SETUP.  Dos32FlatDS cannot be
        ; used for SS: while the system starts it has privilege level 3.  Nothing saved yet: do nothing, return 0.
        mov     ebx, dword ptr [_ow32_istack_ss]        ; (the caller's EBX is saved)
        xor     eax, eax
        test    ebx, ebx
        jz      go_back

        lock bts dword ptr [_ow32_istack_lock], 0       ; take the stack (interrupts are off here)
        jnc     short stack_taken
        lock inc dword ptr [_ow32_istack_waits]
stack_busy:
        db      0f3h, 90h               ; pause
        test    dword ptr [_ow32_istack_lock], 1
        jnz     short stack_busy
        lock bts dword ptr [_ow32_istack_lock], 0
        jc      short stack_busy
stack_taken:
        mov     edx, ss                 ; the interrupted stack ...
        mov     ecx, esp
        mov     ss, bx                  ; (the processor holds off interrupts for the next instruction)
        mov     esp, offset _ow32_istack + OW32_ISTACK_BYTES
        push    edx                     ; ... saved on the private stack
        push    ecx
        cld
        push    esi
        call    _core_interrupt         ; cdecl: preserves EBX ESI EDI EBP
        add     esp, 4
        pop     ecx
        pop     edx
        mov     ss, dx                  ; back to exactly the interrupted SS:ESP
        mov     esp, ecx
        mov     dword ptr [_ow32_istack_lock], 0        ; off the private stack: release it (EAX = result)

go_back:
        db      66h, 0eah               ; jmp far 16:16 back
        dw      offset iret16
        dw      seg iret16
_TEXT32 ends

        end
