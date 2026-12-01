; hdr.asm - device header, strategy entry, the NDIS entry point table and the segment layout of OW32NIC.SYS
;
; Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
; Based on hdr.asm of NDISWDG (Copyright (c) 2026, Martin Iturbide, BSD 3-clause).
;
; This object must be linked FIRST: the device header has to sit at offset 0 of the data group, and the data group
; has to be the first object of the module.

        .386p

; the entry points of nic16.c (Pascal names are upper case)
        extrn   SYSREQ:far, NICREQUEST:far, NICTRANSMITCHAIN:far, NICTRANSFERDATA:far
        extrn   NICRECEIVERELEASE:far, NICINDICATIONON:far, NICINDICATIONOFF:far

        public  _dgroup_sel
        public  _fptab

_DATA   segment word public 'DATA' use16
; ---- device header ------------------------------------------------------------
        dd      -1                      ; link to the next device header
        dw      89C0h                   ; character device, open/close, level 1, generic IOCTL
        dw      offset strategy_entry   ; strategy entry point
        dw      0                       ; no inter-device communication entry
        db      'OW32NIC$'              ; device name (= DRIVERNAME in PROTOCOL.INI)
        db      8 dup (0)               ; reserved
        dd      0                       ; capabilities bit strip (none)

_dgroup_sel dw  DGROUP                  ; selector of the data group (loader fixup)

; Far pointers to the entry points, written as assembler references so that the loader fills in the code selector.
; A far pointer built by C code during INIT would hold the ring 3 selector of the code running at that moment.
_fptab  dd      SYSREQ
        dd      NICREQUEST
        dd      NICTRANSMITCHAIN
        dd      NICTRANSFERDATA
        dd      NICRECEIVERELEASE
        dd      NICINDICATIONON
        dd      NICINDICATIONOFF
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

; Strategy entry: ES:BX points at the request packet.  The C routine takes the far pointer on the stack (cdecl).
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
_TEXT   ends

        end
