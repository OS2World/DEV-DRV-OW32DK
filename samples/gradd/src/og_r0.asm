; SPDX-License-Identifier: BSD-3-Clause
; Copyright (c) 2026, OpenGRADD contributors
;
; Entry trampoline of the logging filter. VMAN calls the chain from ring 0 (interrupt-time
; pointer work) on a small non-flat stack, in the context of any process.
;
; At CPL 0, for a gid that is not our own class, we
;   1. write a breadcrumb to the serial port COM2 (0x2F8):  R<gid:2><cmd:2>  before the call,
;   2. call the next GRADD with the same four arguments,
;   3. write  r<rc:2> LF  after it returned, and return to VMAN.
; The serial port is the only output that survives a crash and needs no Dos calls (VirtualBox
; sends COM2 to a raw file). Ring 3 cannot use I/O ports, so ring-3 calls go to the C code.

COMPORT  equ 2F8h
COMLSR   equ 2FDh

        .386

_TEXT   segment word public 'CODE' use32
        assume  cs:_TEXT
        extrn   HWEntry3 : near

; al = character. Clobbers edx. Bounded wait for "transmitter empty".
ser_putc proc near
        push    eax
        push    ecx
        mov     ecx,2000
w1:     mov     dx,COMLSR
        in      al,dx
        test    al,20h
        jnz     w2
        dec     ecx
        jnz     w1
w2:     pop     ecx
        pop     eax
        mov     dx,COMPORT
        out     dx,al
        ret
ser_putc endp

; al = byte -> two hex digits. Preserves eax, ecx; clobbers edx.
ser_hex proc near
        push    eax
        shr     al,4
        call    nib
        pop     eax
        push    eax
        and     al,0Fh
        call    nib
        pop     eax
        ret
nib:    cmp     al,10
        jb      d09
        add     al,'A'-10
        jmp     ser_putc
d09:    add     al,'0'
        jmp     ser_putc
ser_hex endp

        public  HWEntry
HWEntry proc near
        mov     eax,dword ptr og_r0_next
        test    eax,eax
        jz      r3                      ; next entry not known yet
        mov     ecx,dword ptr [esp+4]   ; gid (first stack argument)
        sub     ecx,dword ptr og_r0_base
        cmp     ecx,dword ptr og_r0_count
        jb      r3                      ; our own class: answered by C code
        mov     edx,cs
        test    dl,3
        jnz     ring3call
        ; --- ring-0 pass-through with serial breadcrumbs ---
        mov     al,'R'
        call    ser_putc
        mov     al,byte ptr [esp+4]     ; gid (low byte)
        call    ser_hex
        mov     al,byte ptr [esp+8]     ; command (low byte)
        call    ser_hex
        push    dword ptr [esp+16]      ; pout
        push    dword ptr [esp+16]      ; pin  (esp moved by 4: same offset)
        push    dword ptr [esp+16]      ; command
        push    dword ptr [esp+16]      ; gid
        call    dword ptr og_r0_next
        add     esp,16
        push    eax                     ; keep rc
        mov     al,'r'
        call    ser_putc
        mov     eax,dword ptr [esp]
        call    ser_hex
        mov     al,0Ah
        call    ser_putc
        pop     eax
        ret
ring3call:
        cmp     dword ptr og_r3_pass,0
        je      r3
        mov     eax,dword ptr og_r0_next
        jmp     eax                     ; ring 3: pure tail jump, no frame, no work at all
r3:     jmp     HWEntry3
HWEntry endp
_TEXT   ends

_DATA   segment word public 'DATA' use32
        public  og_r0_next
        public  og_r0_base
        public  og_r0_count
        public  og_r3_pass
og_r0_next  dd 0
og_r0_base  dd 0
og_r0_count dd 0
og_r3_pass  dd 1            ; 1 = ring-3 calls are passed through untouched (run 16)
_DATA   ends
        end
