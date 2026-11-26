; hdr.asm - OW32USB.SYS: device header with the IDC entry, strategy entry, the IDC entry the USB system calls,
; and the DevHelp / IDC calls of the sample.
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Must be linked FIRST (the device header is at offset 0 of the data group).

        .386p

        extrn   _Device_Help : dword
        extrn   _usbdTable : word

T_OFF   equ 6                           ; AttachDD table: IDC offset, then (offset 8) its code selector
T_DS    equ 10                          ; and its data selector

_DATA   segment word public 'DATA' use16
        dd      -1
        dw      0C9C0h                  ; character device, IDC (bit 14), open/close, level 3, generic IOCtl
        dw      offset strategy_entry
        dw      offset _usb_idc_entry    ; inter-device communication entry
        db      'OW32USB$'
        db      8 dup (0)
        dd      10h                     ; capability bits strip: send INIT COMPLETE (bit 4)
        public  _usbd_name
_usbd_name db   'USBD$   ', 0           ; the USB system driver (programmer's reference, 5.2.1)
_DATA   ends
CONST   segment word public 'DATA' use16
CONST   ends
CONST2  segment word public 'DATA' use16
CONST2  ends
_BSS    segment word public 'BSS' use16
_BSS    ends
DGROUP  group   _DATA, CONST, CONST2, _BSS

_TEXT   segment word public 'CODE' use16
        assume  cs:_TEXT, ds:DGROUP
        extrn   _strategy:near
        extrn   _usb_idc:near

        public  strategy_entry
strategy_entry proc far
        push    ds
        push    es
        push    bx
        mov     ax, DGROUP
        mov     ds, ax
        call    _strategy
        add     sp, 4
        pop     ds
        ret
strategy_entry endp

; The USB system calls a class driver as a C far function:  void idc(RP_GENIOCTL far *request);  (the caller removes
; the argument).  All registers are preserved; DS is set to the driver's data segment here.
        public  _usb_idc_entry
_usb_idc_entry proc far
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     bp, sp                  ; GS FS ES DS (8), PUSHAD (32), far return (4), then the argument
        mov     ax, DGROUP
        mov     ds, ax
        push    dword ptr [bp + 44]     ; the request packet pointer (BP uses SS)
        call    _usb_idc
        add     sp, 4
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        retf
_usb_idc_entry endp

; unsigned short far pascal ATTACHUSBD(void);   DevHelp AttachDD (2Ah) of USBD$; 0, or 1 if not found
        public  ATTACHUSBD
ATTACHUSBD proc far
        push    di
        push    bx
        mov     bx, offset DGROUP:_usbd_name
        mov     di, offset DGROUP:_usbdTable
        mov     dl, 2ah
        call    dword ptr [_Device_Help]
        mov     ax, 0
        adc     ax, 0
        pop     bx
        pop     di
        retf
ATTACHUSBD endp

; void far pascal CALLUSBD(void far *request);  an IDC call into USBD (the same C convention, with USBD's DS)
        public  CALLUSBD
CALLUSBD proc far
        push    bp
        mov     bp, sp                  ; bp+6 request (offset, segment)
        pushad
        push    ds
        push    es
        push    fs
        push    gs
        mov     ax, ds
        mov     es, ax                  ; ES keeps our data segment: the entry address is read through it
        push    dword ptr [bp + 6]      ; the argument: it must be right above the return address
        mov     ax, word ptr [_usbdTable + T_DS]
        mov     ds, ax
        call    dword ptr es:[_usbdTable + T_OFF]       ; offset and code selector
        add     sp, 4
        pop     gs
        pop     fs
        pop     es
        pop     ds
        popad
        pop     bp
        retf    4
CALLUSBD endp
_TEXT   ends

        end
