; A boot sector that draws in a 16-colour mode (0Dh), then says DONE on the debug port; the
; simulator's cycle count at DONE is the result. PART: 0 nothing, 1 fills with words, 2 vertical lines,
; each point with its bit mask, 3 copies of the screen through the latches, 4 sprites, plane by plane,
; 5 masked bytes in order (read, write), 6 reads bytes in order, 7 words.
        cpu 286
        org 0x7C3E
%ifndef PART
%define PART 1
%endif
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        mov ax, 0x000D
        int 0x10
        mov ax, 0xA000
        mov es, ax
        cld
        mov bp, 20
frame:
%if PART == 1
        xor di, di
        mov ax, bp
        mov cx, 4000
        rep stosw
%elif PART == 2
        mov dx, 0x3CE
        mov si, 20                  ; 20 lines, 200 points each
.line:  mov di, si
        mov ax, 0x8008
        mov cx, si
        and cl, 7
        shr ah, cl                  ; the bit mask
        out dx, ax
        mov cx, 200
.pt:    mov al, [es:di]             ; the latches
        mov [es:di], cl
        add di, 40
        loop .pt
        dec si
        jnz .line
        mov ax, 0xFF08
        out dx, ax
%elif PART == 3
        mov dx, 0x3CE
        mov ax, 0x0105              ; write mode 1
        out dx, ax
        push ds
        push es
        pop ds
        xor si, si
        mov di, 0x2000
        mov cx, 8000
        rep movsb
        pop ds
        mov ax, 0x0005
        out dx, ax
%elif PART == 4
        mov dx, 0x3C4
        mov bx, 40                  ; 40 sprites of 4 bytes by 16 lines
.spr:   mov ax, 0x0102
.plane: out dx, ax
        push ax
        mov di, bx
        shl di, 5
        mov si, 0x7C00
        mov cx, 16
.row:   movsw
        movsw
        add di, 36
        loop .row
        pop ax
        shl ah, 1
        cmp ah, 0x10
        jb .plane
        dec bx
        jnz .spr
        mov ax, 0x0F02
        out dx, ax
%elif PART == 5
        mov dx, 0x3CE
        mov ax, 0x5508
        out dx, ax
        xor di, di
        mov cx, 8000
.m:     mov ah, [es:di]
        stosb
        loop .m
        mov ax, 0xFF08
        out dx, ax
%elif PART >= 6
        push ds
        push es
        pop ds
        xor si, si
%if PART == 6
        mov cx, 8000
        rep lodsb
%else
        mov cx, 4000
        rep lodsw
%endif
        pop ds
%endif
        dec bp
        jnz frame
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
