; A boot sector for the byte 0040:0040, which the timer interrupt counts down (on a PC: the time until the floppy
; drive's motor stops). Programs write 1 there and wait until it changes, as Civilization does after its intro.
; Says M, the value after 1, then the value after 0: 00 FF, as on an AT. It hangs if nothing counts.
        cpu 286
        org 0x7C3E
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov es, ax
        mov al, 'M'
        call putc
        mov al, 1
        call wait_
        mov al, 0
        call wait_
        mov al, '.'
        call putc
.stop:  jmp .stop
wait_:  mov [es:0x440], al
.w:     cmp [es:0x440], al
        jz .w
        mov al, ' '
        call putc
        mov al, [es:0x440]
        push ax
        shr al, 4
        call digit
        pop ax
        and al, 15
digit:  cmp al, 10
        jb .d
        add al, 7
.d:     add al, '0'
putc:   mov ah, 0x0E
        mov bx, 7
        int 0x10
        ret
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
