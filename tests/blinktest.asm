; A boot sector: text in all 256 attributes. With OFF, bit 7 is made a bright background through
; register 10h of the attribute controller (read, changed, written, as programs do); with BACK a
; mode set follows, which makes it blink again.
        cpu 286
        org 0x7C3E
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov ax, 3
        int 0x10
%ifdef OFF
        mov dx, 0x3DA
        in al, dx
        mov dx, 0x3C0
        mov al, 0x30
        out dx, al
        inc dx
        in al, dx
        dec dx
        and al, 0xF7
        out dx, al
%endif
%ifdef BACK
        mov ax, 3
        int 0x10
%endif
        mov ah, 1                   ; no cursor
        mov cx, 0x2000
        int 0x10
        mov ax, 0xB800
        mov es, ax
        xor di, di
        mov ax, 0x0041
        mov dx, 16
.row:   mov cx, 16
.col:   stosw
        stosw
        add ah, 1
        loop .col
        add di, 96
        dec dx
        jnz .row
.end:   hlt
        jmp .end
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
