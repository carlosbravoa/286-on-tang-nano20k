; A boot sector for two things of the VGA. It says, in text mode:
;   R nnnn   the 16-colour planes with data rotate (graphics register 3, bits 2-0), write modes 0 and 3, all 8 turns,
;            each function: how many bytes were not as worked out here (0000)
;   F nnnn   the 8x16 and 8x14 fonts that INT 10h AX=1130h gives: how many lines of the 256 characters are not the
;            same in both (0000)
;   T hhrrcc in mode 10h: height of a character, last row; then the height in mode 12h (0E 1D 10: rows from mode 12h)
        cpu 286
        org 0x7C3E
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov ax, 0x0010
        int 0x10
        mov ah, [0x485]
        push ax
        mov ax, 0x0012
        int 0x10
        mov ax, 0xA000
        mov es, ax
        xor bp, bp                  ; what is wrong
        xor cx, cx                  ; CL = register 3: function and turn
.next:  mov bx, 0x9635              ; BH = the byte in the plane, BL = the CPU's
        mov dx, 0x3CE
        mov ax, 0x0003              ; the plane's byte, plain
        out dx, ax
        mov [es:0], bh
        mov al, 3                   ; write mode 0
        mov ah, cl
        out dx, ax
        mov al, [es:0]
        mov [es:0], bl
        mov al, bl                  ; worked out: AL = the CPU's byte turned
        ror al, cl                  ; (the 286 takes CL mod 8 here: bits 4-3 turn it whole times)
        mov ah, cl
        shr ah, 3
        jz .f
        dec ah
        jz .and
        dec ah
        jz .or
        xor al, bh
        jmp .f
.and:   and al, bh
        jmp .f
.or:    or al, bh
.f:     cmp al, [es:0]
        je .m3
        inc bp
.m3:    mov ax, 0x0003              ; write mode 3: set/reset (0) where the turned byte has ones
        out dx, ax
        mov [es:0], bh
        mov al, 3
        mov ah, cl
        and ah, 7
        out dx, ax
        mov ax, 0x0305
        out dx, ax
        mov al, [es:0]
        mov [es:0], bl
        mov ax, 0x0005
        out dx, ax
        mov al, bl
        ror al, cl
        not al
        and al, bh
        cmp al, [es:0]
        je .ok
        inc bp
.ok:    inc cl
        cmp cl, 32
        jb .next
        mov ax, 0x0003
        out dx, ax
        push bp
        mov bl, [0x484]
        mov bh, [0x485]
        push bx
        mov ax, 3
        int 0x10
        mov al, 'R'
        call putc
        pop di                      ; mode 12h: rows, height
        pop ax
        call word_
        push di
        mov ax, 0x1130              ; the fonts
        mov bh, 2
        int 0x10
        mov si, bp
        push es
        mov ax, 0x1130
        mov bh, 6
        int 0x10
        mov di, bp                  ; ES:DI 8x16
        pop ds                      ; DS:SI 8x14
        xor bx, bx
        mov dx, 256
.ch:    inc di
        mov cx, 14
.ln:    cmpsb
        je .s
        inc bx
.s:     loop .ln
        inc di
        dec dx
        jnz .ch
        cmp byte [es:'A'*16+7], 0   ; and there is something in it
        jne .there
        inc bh
.there: push cs
        pop ds
        mov al, 'F'
        call putc
        mov ax, bx
        call word_
        mov al, 'T'
        call putc
        mov al, ' '
        call putc
        pop di
        pop ax
        mov al, ah
        call byte_
        mov ax, di
        call byte_
        mov ax, di
        mov al, ah
        call byte_
        mov al, '.'
        call putc
.halt:  hlt
        jmp .halt
word_:  push ax
        mov al, ' '
        call putc
        pop ax
        push ax
        mov al, ah
        call byte_
        pop ax
        call byte_
        mov al, ' '
        jmp putc
byte_:  push ax
        shr al, 4
        call dig
        pop ax
        and al, 15
dig:    cmp al, 10
        jb .d
        add al, 7
.d:     add al, '0'
putc:   push bx
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        pop bx
        ret
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
