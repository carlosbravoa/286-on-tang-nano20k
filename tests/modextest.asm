; A boot sector that shows a test picture in mode X: mode 13h with chain 4 off, 256 colours in the four
; planes. LINES = 200, 240, 400 or 480:
;   nasm -DLINES=240 -f bin tests/modextest.asm -o build/modex.bin
; The picture is drawn plane by plane in the second page (the page after the visible one, or 4000h) and
; that page is then shown: pixel (x, y) has the colour x + y in its upper left 256 x 128, and a frame of
; colour 15 is around the whole picture. A block of 64 x 32 of it is copied through the latches (write
; mode 1). The box right below is green if a pixel reads back right from each plane, red if not.
; With -DCOM it is a DOS program (-o MODEX240.COM) that ends with a key.
; With -DSPLIT=n the part below raster line n shows page 0: horizontal bars.
        cpu 286
%ifdef COM
        org 0x100
%else
        org 0x7C3E
%endif
%ifndef LINES
%define LINES 240
%endif
%if LINES > 240
%define PAGE 0
%else
%define PAGE 0x4B00
%endif
start:
%ifndef COM
        xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
%endif
        mov ax, 0x0013
        int 0x10
        cld
        mov dx, 0x3C4
        mov ax, 0x0604              ; chain 4 off
        out dx, ax
        mov ax, 0x0F02
        out dx, ax
        mov ax, 0xA000
        mov es, ax
        xor di, di
        xor ax, ax
        mov cx, 0x8000
        rep stosw                   ; all four planes black
        mov dx, 0x3D4
        mov si, crtc
.c:     lodsw
        or ax, ax
        jz .d
        out dx, ax
        jmp .c
.d:
%ifdef SPLIT
        mov ax, 0x0101              ; page 0: bars, 4 lines of each colour
        xor di, di
.b:     mov cx, 160
        rep stosw
        add ax, 0x0101
        cmp di, 80*100
        jb .b
%endif
        mov bl, 1                   ; BL = the plane's bit, BH = its number
        xor bh, bh
.p:     mov dx, 0x3C4
        mov al, 2
        mov ah, bl
        out dx, ax
        mov di, PAGE + 80*8 + 4     ; the square: from (16, 8)
        xor dl, dl                  ; line
.y:     mov al, bh
        add al, dl
        mov cx, 64
.x:     stosb
        add al, 4
        loop .x
        add di, 80 - 64
        inc dl
        cmp dl, 128
        jb .y
        inc bh
        shl bl, 1
        cmp bl, 16
        jb .p
        mov ax, 0x0F02
        mov dx, 0x3C4
        out dx, ax
        mov di, PAGE                ; the frame
        mov ax, 0x0F0F
        mov cx, 40
        rep stosw
        mov di, PAGE + 80*(LINES-1)
        mov cx, 40
        rep stosw
        mov di, PAGE
        mov cx, LINES
.f:     mov byte [es:di], 0x0F
        mov byte [es:di+79], 0x0F
        add di, 80
        loop .f
        mov dx, 0x3CE               ; the copy: 16 addresses x 32 lines
        mov ax, 0x4105
        out dx, ax
        push es
        pop ds
        mov si, PAGE + 80*8 + 4
        mov di, PAGE + 80*145 + 4
        mov bl, 32
.l:     mov cx, 16
        rep movsb
        add si, 80 - 16
        add di, 80 - 16
        dec bl
        jnz .l
        mov ax, 0x4005
        out dx, ax
        xor bx, bx                  ; pixel (16 + n, 8) has the colour n
.r:     mov ah, bl
        mov al, 4
        out dx, ax
        cmp [PAGE + 80*8 + 4], bl
        jne .bad
        inc bx
        cmp bl, 4
        jb .r
        mov al, 2
        jmp .box
.bad:   mov al, 4
.box:   mov di, PAGE + 80*145 + 40
        mov bl, 32
.g:     mov cx, 16
        rep stosb
        add di, 80 - 16
        dec bl
        jnz .g
        xor ax, ax
        mov ds, ax
        mov dx, 0x3D4               ; show the page
        mov ax, 0x000C | (PAGE & 0xFF00)
        out dx, ax
        mov ax, 0x000D
        out dx, ax
.end:
%ifdef COM
        xor ah, ah
        int 0x16
        mov ax, 3
        int 0x10
        mov ax, 0x4C00
        int 0x21
%endif
        hlt
        jmp .end
crtc:
%if LINES == 240 || LINES == 480
        dw 0x0D06, 0x3E07, 0xEA10, 0xAC11, 0xDF12, 0xE715, 0x0616       ; 480 raster lines, as everybody does it
%endif
        dw 0x0014, 0xE317
%ifdef SPLIT
        dw 0x0018 | (SPLIT & 0xFF) << 8, 0x0007 | (0x2E | (SPLIT >> 8 & 1) << 4) << 8, 0x0109
%elif LINES > 240
        dw 0x4009
%else
        dw 0x4109
%endif
        dw 0
%ifndef COM
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
%endif
