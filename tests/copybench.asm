; A boot sector that moves 64 KB, more than the cache holds, ten times, then says DONE on the debug
; port; the simulator's cycle count at DONE is the result. PART: 0 nothing, 1 from RAM to the screen
; (mode 13h), 2 from RAM to RAM, 3 only reads it, 4 reads it backwards, 5 one word of every 64 bytes.
        cpu 286
        org 0x7C3E
%ifndef PART
%define PART 1
%endif
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov ax, 0x0013
        int 0x10
        mov ax, 0x3000
        mov ds, ax
%if PART == 1
        mov ax, 0xA000
%else
        mov ax, 0x5000
%endif
        mov es, ax
        cld
        mov bp, 10
again:  xor si, si
        xor di, di
%if PART == 1 || PART == 2
        mov cx, 0x7FFF
        rep movsw
%elif PART == 3
        mov cx, 0x7FFF
        rep lodsw
%elif PART == 4
        std
        mov si, 0xFFFC
        mov cx, 0x7FFE
        rep lodsw
        cld
%elif PART == 5
        mov cx, 1023
.l:     add ax, [si]
        add si, 64
        loop .l
%endif
        dec bp
        jnz again
        push cs
        pop ds
        mov si, msg
.o:     lodsb
        or al, al
        jz .end
        out 0xE9, al
        jmp .o
.end:   hlt
        jmp .end
msg:    db "DONE", 0
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
