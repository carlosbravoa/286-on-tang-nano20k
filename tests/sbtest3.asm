; Is there a Sound Blaster, the way Tyrian's sound driver asks: DSP reset, pause, rate 60 us, then command 80h, silence for
; 17 samples, whose end must give the interrupt; no DMA is set up. Prints AA, I (X: no interrupt came), then how many
; times 15 us it took (17 * 60 / 15 = 68 = 44h, and a little for the commands), and FFFF: the DMA count was not touched.
        cpu 286
        org 0x7C3E
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov dx, 0x226               ; reset
        mov al, 1
        out dx, al
        mov cx, 100
.d:     loop .d
        xor al, al
        out dx, al
        call rd
        call hex
        cli
        mov word [0x0F*4], isr      ; IRQ 7
        mov [0x0F*4+2], cs
        in al, 0x21
        and al, 0x7F
        out 0x21, al
        sti
        out 0x0C, al                ; the DMA count: FFFF
        mov al, 0xFF
        out 0x03, al
        out 0x03, al
        mov si, cmds
        mov cx, 6
.c:     lodsb
        call wr
        loop .c
        xor bx, bx                  ; count the changes of port 61h bit 4, one each 15 us
.w:     in al, 0x61
        and al, 0x10
        cmp al, ah
        je .same
        mov ah, al
        inc bx
.same:  cmp byte [got], 0
        jne .yes
        cmp bx, 2000
        jb .w
        mov al, 'X'
        jmp .no
.yes:   mov al, 'I'
.no:    push bx
        call putc
        mov al, ' '
        call putc
        pop ax
        call hex
        out 0x0C, al
        in al, 0x03
        call hex
        in al, 0x03
        call hex
        mov al, 'E'
        call putc
.halt:  hlt
        jmp .halt
cmds:   db 0xD0, 0x40, 0xC4, 0x80, 16, 0
isr:    push ax
        push dx
        mov dx, 0x22E
        in al, dx
        mov byte [cs:got], 1
        mov al, 0x20
        out 0x20, al
        pop dx
        pop ax
        iret
wr:     push ax                     ; a byte to the DSP
        mov dx, 0x22C
.w:     in al, dx
        test al, 0x80
        jnz .w
        pop ax
        out dx, al
        ret
rd:     mov dx, 0x22E               ; a byte from the DSP
.w:     in al, dx
        test al, 0x80
        jz .w
        mov dx, 0x22A
        in al, dx
        ret
hex:    push ax
        shr al, 4
        call .n
        pop ax
        call .n
        mov al, ' '
        jmp putc
.n:     and al, 0x0F
        add al, '0'
        cmp al, '9'
        jbe putc
        add al, 7
putc:   mov ah, 0x0E
        mov bx, 7
        int 0x10
        ret
got:    db 0
