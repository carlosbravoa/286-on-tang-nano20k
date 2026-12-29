; A test card for VESA mode 101h (640x480 in 256 colours), for a person to judge. What must be there:
;   a white frame one dot wide, all four sides; a grey grid of 40x40 squares; a round white circle in the middle;
;   "640x480 256 colours" in it; below, 16 bars in the 16 text colours (black to white) and 16 greys, dark to light.
; nasm -DCOM -f bin tests/svgacard.asm -o SVGACARD.COM: a DOS program, a key ends it. Without COM: a boot sector.
        cpu 286
%ifdef COM
        org 0x100
%else
        org 0x7C3E
%endif
start:  push cs
        pop ds
%ifndef COM
        push cs
        pop ss
        mov sp, 0x7C00
%endif
        cld
        mov ax, 0x4F02
        mov bx, 0x101
        int 0x10
        cmp ax, 0x004F
        jne done
        mov ax, 0xA000
        mov es, ax
        xor di, di
        xor dx, dx                  ; the bank
        call bank
        xor bp, bp                  ; the line
.line:  xor si, si                  ; the column
.dot:   call colour
        stosb
        or di, di
        jnz .n
        inc dx
        call bank
.n:     inc si
        cmp si, 640
        jb .dot
        inc bp
        cmp bp, 480
        jb .line

        mov dx, 1                   ; the text, each dot of the font 2x2, from (168, 180): in bank 1
        call bank
        push es
        mov ax, 0x1130              ; the 8x8 font: ES:BP
        mov bh, 3
        int 0x10
        push es
        pop ds                      ; DS:BP = the font, ES the screen, CS our own data
        pop es
        mov si, text
        mov di, 180*640 - 65536 + 168
.char:  xor ax, ax
        cs lodsb
        or al, al
        jz done
        push si
        push di
        shl ax, 3
        mov si, ax
        mov cx, 8
.row:   mov ah, [ds:bp+si]
        inc si
        mov bl, 8
.bit:   xor al, al
        shl ah, 1
        jnc .b
        mov al, 14
.b:     mov [es:di], al
        mov [es:di+1], al
        mov [es:di+640], al
        mov [es:di+641], al
        inc di
        inc di
        dec bl
        jnz .bit
        add di, 2*640 - 16
        loop .row
        pop di
        add di, 16
        pop si
        jmp .char

done:
%ifdef COM
        xor ah, ah
        int 0x16
        mov ax, 3
        int 0x10
        mov ax, 0x4C00
        int 0x21
%else
.halt:  hlt
        jmp .halt
%endif

; AL = the colour of the dot in column SI, line BP
colour: push dx
        mov al, 15
        or si, si                   ; the frame
        jz .x
        cmp si, 639
        je .x
        or bp, bp
        jz .x
        cmp bp, 479
        je .x
        mov ax, si                  ; column 0-15, and is it a line of the grid?
        mov bl, 40
        div bl
        mov cx, ax
        cmp bp, 360
        jb .pic
        cmp bp, 440
        jae .grid
        cmp bp, 400                 ; the bars: colours 0-15, then 16-31, the greys
        jb .x
        add al, 16
        jmp .x
.pic:   mov ax, si                  ; the circle: centre (320, 200), radius 160; sums in units of 2 dots
        sub ax, 320
        sar ax, 1
        imul ax
        mov bx, ax
        mov ax, bp
        sub ax, 200
        sar ax, 1
        imul ax
        add bx, ax
        sub bx, 6320
        mov al, 15
        cmp bx, 160
        jbe .x
.grid:  mov al, 8
        or ch, ch
        jz .x
        mov ax, bp
        mov bl, 40
        div bl
        mov al, 8
        or ah, ah
        jz .x
        xor al, al
.x:     pop dx
        ret

bank:   push bx
        mov ax, 0x4F05
        xor bx, bx
        int 0x10
        pop bx
        ret
text:   db '640x480 256 colours', 0
%ifndef COM
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
%endif
