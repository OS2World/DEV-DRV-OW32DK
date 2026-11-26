; evt.asm - the DevHlp calls of the waiting and notification sample, the timer handler and the context hook handler.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; Numbers and registers: OS/2 Physical Device Driver Reference.  Which calls are allowed at interrupt time (its table
; of DevHlp service modes): ProcRun and ArmCtxHook yes; ProcBlock, OpenEventSem, PostEventSem, CloseEventSem no.
; All functions are far, Pascal; they keep BP, BX, SI, DI, DS and ES.

        .386p

extrn   _Device_Help : dword
extrn   _hookHandle : dword
extrn   _timer_tick : near
extrn   _hook_run : near

CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_DATA   segment word public 'DATA' use16
_DATA   ends
_BSS    segment word public 'BSS' use16
_BSS    ends
DGROUP  group   _DATA, CONST, CONST2, _BSS

DEVHLP_ENTER macro
        push    bp
        mov     bp, sp                  ; bp+2 far return, bp+6 first (rightmost) argument
        push    ds
        push    es
        push    bx
        push    si
        push    di
        endm

DEVHLP_LEAVE macro bytes
        pop     di
        pop     si
        pop     bx
        pop     es
        pop     ds
        pop     bp
        retf    bytes
        endm

_TEXT   segment word public 'CODE' use16
        assume  cs:_TEXT, ds:DGROUP

; unsigned short PROCBLOCK(unsigned long event, unsigned long ms);   0 woken, 1 time-out, 2 interrupted
; ProcBlock (4): AX:BX event, DI:CX milliseconds, DH 0 = interruptible.  Call with interrupts disabled after checking
; the condition; ProcBlock enables them.
        public  PROCBLOCK
PROCBLOCK proc far
        DEVHLP_ENTER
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
        DEVHLP_LEAVE 8
PROCBLOCK endp

; unsigned short PROCRUN(unsigned long event);   ProcRun (5): returns the number of threads woken
        public  PROCRUN
PROCRUN proc far
        DEVHLP_ENTER
        mov     bx, word ptr [bp + 6]
        mov     ax, word ptr [bp + 8]
        mov     dl, 5
        call    dword ptr [_Device_Help]
        DEVHLP_LEAVE 4
PROCRUN endp

; The semaphore calls take the handle in EAX; carry set: EAX = error code.  They return 0 or that code.
SEMCALL macro name, number
        public  name
name    proc far
        local   sem_failed
        DEVHLP_ENTER
        mov     eax, dword ptr [bp + 6]
        mov     dl, number
        call    dword ptr [_Device_Help]
        jc      short sem_failed
        xor     ax, ax
sem_failed:
        DEVHLP_LEAVE 4
name    endp
        endm

        SEMCALL OPENSEM, 67h            ; OpenEventSem
        SEMCALL CLOSESEM, 68h           ; CloseEventSem
        SEMCALL POSTSEM, 69h            ; PostEventSem

; unsigned short ALLOCHOOK(void);   AllocateCtxHook (63h): EAX = offset of the handler (zero-extended), EBX = -1;
; returns the handle in EAX.  0, or the error code.
        public  ALLOCHOOK
ALLOCHOOK proc far
        DEVHLP_ENTER
        xor     eax, eax
        mov     ax, offset ctx_hook
        mov     ebx, 0ffffffffh
        mov     dl, 63h
        call    dword ptr [_Device_Help]
        jc      short ah_done
        mov     dword ptr [_hookHandle], eax
        xor     ax, ax
ah_done:
        DEVHLP_LEAVE 0
ALLOCHOOK endp

; unsigned short ARMHOOK(void);   ArmCtxHook (65h): EAX = value for the handler, EBX = handle, ECX = -1.  0 or 1.
        public  ARMHOOK
ARMHOOK proc far
        DEVHLP_ENTER
        xor     eax, eax
        mov     ebx, dword ptr [_hookHandle]
        mov     ecx, 0ffffffffh
        mov     dl, 65h
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        DEVHLP_LEAVE 0
ARMHOOK endp

; Handlers the kernel calls: save everything, load our data segment, call the C part, return far.
HANDLER macro name, cfunction
name    proc far
        pushfd
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, DGROUP
        mov     ds, ax
        cld
        call    cfunction
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        popfd
        retf
name    endp
        endm

        HANDLER timer_handler, _timer_tick      ; every timer tick, at interrupt time
        HANDLER ctx_hook, _hook_run             ; after ArmCtxHook, at task time

; SetTimer (1Dh) and ResetTimer (1Eh): AX = offset of the handler.  0, or 1 on failure.
        public  SETTIMER
SETTIMER proc far
        mov     ax, offset timer_handler
        mov     dl, 1dh
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        retf
SETTIMER endp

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
