; tiles.asm - the background tiles of Tyrian 2000, by runs of points.  For tyrian286.py, which puts it at the end of two segments.
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
; A tile has 24 by 28 points; 0 is a hole. The game copies a tile without holes at once, and looks at each point of any other.
; Here each tile with holes of the layers 2 and 3 gets a second form when a level is loaded, in a segment of its own for each layer:
;     word: how far the next run is from the end of the last one, on the screen; byte: its length; its points.  Length 0: the end.
; A tile is 4 bytes and its points. Of the 4 the game uses only the last (1: no holes). The first two now say where the second form is,
; 0 if there is none (no memory, or the segment is full): the game's own code draws it then. The points stay: other routines use them.
;
; SEG: 1 layer 3, 2 layer 2 and what both need.  VAR: two words in the data, the selectors for layers 2 and 3.
        cpu 286
%if SEG == 2
        org BASE - 16                   ; the table before the code is not put in the game
%define SELECTOR VAR
        db 7, 0
        dw full, top, bottom, init, level, init.alloc + 1, init.lock + 1
%else
        org BASE - 8
%define SELECTOR VAR + 2
        db 3, 0
        dw full, top, bottom
%endif

; ---- a whole tile: ds:si its points, es:di the screen.  bx, dl, bp stay; ch = 0 at the end.  The data's ds is on top of the stack
full:   cmp byte [si-1], 0
        jne .solid
        mov cx, [si-4]
        jcxz .raw
        mov si, cx
        pop ax
        push ax
        push ds
        push di
        mov ds, ax
        mov ds, [SELECTOR]
        xor cx, cx
        call runs
        pop di
        pop ds
        jmp DONE
.solid: jmp SOLID
.raw:   jmp RAW

run:    rep movsw
        jnc runs
one:    movsb
runs:   lodsw
        add di, ax
        lodsb
        mov cl, al
drawn:  shr cl, 1
        jcxz .last
        rep movsw
        jnc runs
        movsb
        jmp runs
.last:  jc one
        ret

; ---- the tile at the top: only its last cl lines, the first of them at di.  ax, dx, bp stay.  On the stack: cx, the data's ds
top:    jz .zero
        cmp word [si-4], 0
        je .raw
        push bp
        mov bp, sp
        push ax
        push dx
        push ds
        push di
        mov al, 28
        sub al, cl
        mov ah, 0
        imul dx, ax, 320                ; how far its first line to draw is from the top of the tile
        sub di, dx
        mov si, [si-4]
        mov ds, [bp+4]
        mov ds, [SELECTOR]
        xor cx, cx
.skip:  lodsw
        add di, ax
        sub dx, ax
        lodsb
        mov cl, al
        jbe .draw                       ; (lodsb and mov leave the flags of sub)
        jcxz .end
        add si, cx
        add di, cx
        sub dx, cx
        jmp .skip
.draw:  call drawn
.end:   pop di
        pop ds
        pop dx
        pop ax
        pop bp
.zero:  jmp TOPZERO
.raw:   jmp TOPRAW

; ---- the tile at the bottom: only its first bl lines.  bx, dx, bp stay; ch = 0 at the end.  The data's ds is on top of the stack
bottom: jz .zero
        cmp word [si-4], 0
        je .raw
        push bp
        mov bp, sp
        push bx
        push dx
        push ds
        push di
        mov bh, 0
        imul dx, bx, 320                ; what is left until the first line not to draw
        mov si, [si-4]
        mov ds, [bp+2]
        mov ds, [SELECTOR]
        xor cx, cx
.next:  lodsw
        cmp ax, dx
        jae .end
        add di, ax
        sub dx, ax
        lodsb
        mov cl, al
        jcxz .end
        sub dx, cx
        shr cl, 1
        rep movsw
        jnc .next
        movsb
        jmp .next
.end:   xor cx, cx
        pop di
        pop ds
        pop dx
        pop bx
        pop bp
.zero:  jmp BOTZERO
.raw:   jmp BOTRAW

%if SEG == 2
; ---- the start of the game: memory.  In the place of two instructions that do nothing
init:   push es
        push di
        push si
        mov si, VAR
.one:   mov word [si], 0
        push word 0                     ; GlobalAlloc(0, 65520)
        push word 0
        push word -16
.alloc: db 0x9A, 0xFF, 0xFF, 0, 0
        or ax, ax
        jz .none
        push ax
.lock:  db 0x9A, 0xFF, 0xFF, 0, 0
        mov [si], dx
.none:  inc si
        inc si
        cmp si, VAR + 4
        jb .one
        pop si
        pop di
        pop es
        retf

; ---- a level has its tiles: make their second forms
level:  mov word [bp + COUNTER], 1      ; the instruction that was here
        pusha
        push ds
        push es
        mov ax, [VAR]
        les di, [PTR2]
        add di, 0x41A4
        mov cx, 71
        call layer
        mov ax, [VAR+2]
        les di, [PTR3]
        add di, 0x4654
        mov cx, 70
        call layer
        pop es
        pop ds
        popa
        cld
        retf

; ax the segment for the second forms or 0, es:di the points of the first tile, cx tiles
layer:  push ds
        push es
        pop ds
        mov si, di
        mov es, ax
        mov di, 2                       ; not 0: that says there is none
        cld
.tile:  mov word [si-4], 0
        or ax, ax
        jz .next
        cmp byte [si-1], 0
        jne .next
        cmp di, 65520 - 1350            ; the longest a tile can be: 336 runs of 1 point and the end, 1347 bytes
        ja .next
        mov [si-4], di
        push ax
        push cx
        push si
        call coded
        pop si
        pop cx
        pop ax
.next:  add si, 676
        loop .tile
        pop ds
        ret

; ds:si the points, es:di where to write
coded:  xor dx, dx                      ; the place on the screen
        xor bx, bx                      ; the end of the last run there
        mov ch, 28
.line:  mov cl, 24
.point: lodsb
        or al, al
        jz .hole
        push ax
        mov ax, dx
        sub ax, bx
        stosw
        pop ax
        mov bp, di                      ; its length goes here
        inc di
.more:  stosb
        inc dx
        dec cl
        jz .edge
        lodsb
        or al, al
        jnz .more
        call .length
.hole:  inc dx
        dec cl
        jnz .point
        jmp .down
.edge:  call .length
.down:  add dx, 320 - 24
        dec ch
        jnz .line
        xor ax, ax
        stosw
        stosb
        ret
.length:
        mov ax, di
        sub ax, bp
        dec ax
        mov [es:bp], al
        mov bx, dx
        ret
%endif
