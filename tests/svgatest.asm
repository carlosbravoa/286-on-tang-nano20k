; A boot sector for VESA mode 101h (640x480 in 256 colours). It asks for the mode's data, sets it, and draws
; each dot as (x + y) xor (y / 2), low 8 bits, changing the bank with the function at the address that 4F01h gives.
; Then a frame in colour 15, a dot read back from the last bank, and with START=n the picture from line n on.
; With BUSY the CPU goes on copying memory while the picture is shown.
; tests/svgacheck.py works out the same picture. With an error it stops with the first letter of what failed.
; With COM it is a DOS program (nasm -DCOM -f bin tests/svgatest.asm -o SVGA.COM); a key ends it.
        cpu 286
%ifdef COM
        org 0x100
buf     equ end_
start:  push cs
        pop es
%else
        org 0x7C3E
buf     equ 0x9000
start:  xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
%endif
        cld
        mov ax, 0x4F01
        mov cx, 0x101
        mov di, buf
        int 0x10
        cmp ax, 0x004F
        mov bl, 'I'
        jne fail
        cmp word [buf+0x12], 640
        jne fail
        mov ax, 0x4F02
        mov bx, 0x101
        int 0x10
        cmp ax, 0x004F
        mov bl, 'S'
        jne fail
        mov ax, 0xA000
        mov es, ax
        xor di, di
        xor dx, dx                  ; the bank
        call bank
        xor bp, bp                  ; the line
.line:  mov si, bp
        shr si, 1                   ; what is mixed in
        mov bx, bp                  ; x + y
        mov cx, 640
        or bp, bp
        je .full
        cmp bp, 479
        je .full
.dot:   mov ax, bx
        xor ax, si
        cmp cx, 640
        je .edge
        cmp cx, 1
        jne .put
.edge:  mov al, 15
.put:   stosb
        or di, di
        jnz .n
        inc dx
        call bank
.n:     inc bx
        loop .dot
        jmp .next
.full:  mov al, 15
        push cx
.f:     stosb
        or di, di
        jnz .g
        inc dx
        call bank
.g:     loop .f
        pop cx
.next:  inc bp
        cmp bp, 480
        jb .line
        dec di                      ; the last dot: bank 4, 0AFFFh
        cmp di, 0xAFFF
        mov bl, 'P'
        jne fail
        cmp byte [es:di], 15
        jne fail
        mov ax, 0x4F05
        mov bx, 0x0100
        int 0x10
        cmp dx, 4
        mov bl, 'B'
        jne fail
%ifdef START
        mov ax, 0x4F07
        xor bx, bx
        xor cx, cx
        mov dx, START
        int 0x10
%endif
        mov bl, '!'
%ifdef COM
fail:   push cs
        pop ds
        push bx
        xor ah, ah                  ; a key ends it
        int 0x16
        mov ax, 3
        int 0x10
        pop ax                      ; ! or the letter of what failed
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        mov ax, 0x4C00
        int 0x21
%else
fail:   mov al, bl
        out 0xE9, al
%endif
%ifdef BUSY
        push es                     ; the CPU does not leave the memory alone: copies behind the picture, for ever
        pop ds
.busy:  mov si, 0xB000
        mov di, 0xD800
        mov cx, 0x1400
        rep movsw
        jmp .busy
%endif
.halt:  hlt
        jmp .halt
bank:   push bx
        push ax
        xor bx, bx
        call far [buf+0x0C]
        pop ax
        pop bx
        ret
%ifdef COM
end_:
%else
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
%endif
