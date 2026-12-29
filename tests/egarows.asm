; A boot sector for text in the tall 16-colour modes: nasm -DMODE=0x12. It writes the lines A, BB, CCC ... through
; the BIOS (AH = 0Eh), 36 of them, so the screen scrolls; then it scrolls a window of 10 columns down by 2 rows.
; Mode 12h shows 30 rows of 16 dots, mode 10h 25 rows of 14; the last line is the lowest row.
        cpu 286
        org 0x7C3E
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov ax, MODE
        int 0x10
        mov si, 1                   ; the number of the line
.line:  mov cx, si
        mov bx, si
        and bl, 15
        jnz .c
        mov bl, 7
.c:     mov ax, si
        add al, 'A' - 1
        mov ah, 0x0E
.ch:    int 0x10
        loop .ch
        cmp si, 36
        je .end
        mov ax, 0x0E0D
        int 0x10
        mov al, 0x0A
        int 0x10
        inc si
        jmp .line
.end:   mov ax, 0x0702
        mov bh, 1                   ; blue
        mov cx, 0x0302              ; from row 3, column 2 to the last row, column 11
        mov dl, 11
        mov dh, [0x484]
        int 0x10
.halt:  hlt
        jmp .halt
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
