; down.asm - OW32DK: from the 32-bit core back down into 16-bit code (for kernel services that only have a 16-bit
; interface, such as the DevHelp calls).
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
;
; 32-bit side (cdecl):    unsigned long ow32_call16(unsigned long op, unsigned long arg);
; 16-bit side (provided by the driver):
;                          unsigned long __cdecl ow32_down(unsigned short op, unsigned long arg);
;
; ow32_call16 must be called only from the core while it runs inside CALL32 (ring 0, flat stack).  It moves to the
; 16-bit alias of the same stack with KernThunkStackTo16, far-jumps into the 16-bit code, loads the driver's data
; segment, calls ow32_down, far-jumps back through Dos32FlatCS, loads the flat data selector and only then calls
; KernThunkStackTo32.  The result travels in ESI, which the kernel's thunk routines do not change.
;
; Link this file only into drivers that provide ow32_down.  ow32_down runs with SS != DS (build it with -zu).

.386p

extrn KernThunkStackTo16 : near
extrn KernThunkStackTo32 : near
extrn Dos32FlatCS : abs
extrn Dos32FlatDS : abs
extrn _ow32_down : near

CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_DATA   segment word public 'DATA' use16
_DATA   ends
_BSS    segment word public 'BSS' use16
_BSS    ends
DGROUP  group   _DATA, CONST, CONST2, _BSS

_TEXT segment word public 'CODE' use16
        assume  cs:_TEXT

down16:
        mov     ax, DGROUP
        mov     ds, ax
        mov     es, ax
        push    edi                     ; arg (32 bit)
        push    si                      ; op
        call    _ow32_down              ; 16-bit C, cdecl: result in DX:AX
        add     sp, 6
        push    dx
        push    ax
        pop     esi                     ; result in ESI

        db      66h, 0eah               ; jmp far 16:32 back into the flat code segment
        dd      offset down32_back
        dw      Dos32FlatCS
_TEXT ends

_TEXT32 segment word public 'CODE' use32
        assume  cs:_TEXT32

public _ow32_call16
_ow32_call16:
        push    ebp
        mov     ebp, esp
        push    ebx
        push    esi
        push    edi
        push    ds
        push    es
        mov     esi, dword ptr [ebp + 8]        ; op
        mov     edi, dword ptr [ebp + 12]       ; arg
        call    KernThunkStackTo16

        db      66h, 0eah               ; jmp far 16:16 down
        dw      offset down16
        dw      seg down16

down32_back:
        mov     ax, Dos32FlatDS         ; flat data selector first (the kernel's thunk code uses DS)
        mov     ds, ax
        mov     es, ax
        call    KernThunkStackTo32
        cld
        mov     eax, esi                ; the result
        pop     es
        pop     ds
        pop     edi
        pop     esi
        pop     ebx
        pop     ebp
        ret
_TEXT32 ends

        end
