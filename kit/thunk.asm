; thunk.asm - OW32DK: 16-bit to 32-bit transition for OS/2 drivers.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; CALL32 is called from the 16-bit part of a driver, in ring 0 (far, Pascal calling convention):
;
;       unsigned long far pascal CALL32(unsigned short op, void far *pcall);
;
; It enters the kernel's flat 32-bit code segment (Dos32FlatCS, a DOSCALLS import), loads the flat data selector
; (Dos32FlatDS) and moves to the flat stack with KernThunkStackTo32 (KEE).  The 16:16 pointer pcall is converted
; to a flat pointer with KernSelToFlat and core_dispatch(op, pcall) (C, compiled with the 32-bit compiler) is
; called.  The way back is KernThunkStackTo16 and a far jump to the 16-bit code; the result comes back in DX:AX.
;
; It must NOT be used at initialization time (the INIT command of a device driver, FS_INIT of a file system):
; that runs in ring 3, where the flat code segment cannot be entered.

.386p

extrn KernThunkStackTo16 : near
extrn KernThunkStackTo32 : near
extrn KernSelToFlat : near
extrn Dos32FlatCS : abs
extrn Dos32FlatDS : abs
extrn _core_dispatch : near

_TEXT segment word public 'CODE' use16
        assume cs:_TEXT

public CALL32
CALL32 proc far
        push    ebp                     ; 4 bytes: bp+0 saved EBP, bp+4 far return, bp+8 pcall, bp+12 op
        mov     ebp, esp
        push    ds                      ; bp - 2
        push    es                      ; bp - 4
        push    esi                     ; bp - 8
        push    edi                     ; bp - 12
        mov     edi, dword ptr [bp + 8] ; pcall (16:16)
        movzx   esi, word ptr [bp + 12] ; op
        sub     sp, 20h
        and     sp, 0fff0h

        db      66h, 0eah               ; jmp far 16:32 into the flat code segment
        dd      offset core_stub
        dw      Dos32FlatCS

core_ret16:
        mov     edx, eax                ; result in DX:AX
        shr     edx, 16
        lea     sp, [bp - 12]
        pop     edi
        pop     esi
        pop     es
        pop     ds
        mov     esp, ebp
        pop     ebp
        retf    6
CALL32 endp
_TEXT ends

CALL_BYTES equ 32                       ; sizeof (struct ow32_call), ow32dk.h

_TEXT32 segment word public 'CODE' use32
        assume cs:_TEXT32

core_stub:
        mov     ax, Dos32FlatDS         ; flat data selector first: the kernel's thunk code addresses memory through DS
        mov     ds, ax
        mov     es, ax
        call    KernThunkStackTo32      ; now on the flat stack
        cld

        push    edi
        call    KernSelToFlat           ; flat pointer to the call record
        add     esp, 4

        ; Give this call its OWN copy of the record, on its stack, before anything can wait.  While a request waits
        ; inside a driver another one can enter, and it fills the same record in the 16-bit data segment.
        push    esi                     ; op
        sub     esp, CALL_BYTES
        mov     esi, eax
        mov     edi, esp
        mov     ecx, CALL_BYTES / 4
        rep     movsd                   ; DS and ES are flat, direction flag cleared above
        mov     eax, esp                ; the copy
        mov     ecx, [esp + CALL_BYTES] ; op
        push    eax
        push    ecx
        call    _core_dispatch          ; cdecl: core_dispatch(op, copy of the record)
        add     esp, 8 + CALL_BYTES + 4

        push    eax
        call    KernThunkStackTo16
        pop     eax

        db      66h, 0eah               ; jmp far 16:16 back
        dw      offset core_ret16
        dw      seg core_ret16
_TEXT32 ends

end
