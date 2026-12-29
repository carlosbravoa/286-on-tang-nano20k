; EMS.SYS: expanded memory (LIM EMS 3.2) for this machine. CONFIG.SYS, after the XMS driver:
;     DEVICE=C:\FREEDOS\BIN\EMS.SYS 1024          (KB, a multiple of 16; 1024 if not given, at most 4080)
; The memory is one locked block of extended memory. The hardware shows any 16 KB of it in each quarter of
; D0000-DFFFF (ports ECh quarter, EDh page low, EEh bit 0 page bit 8, bit 7 on): nothing is copied.
; Only the CPU sees the window: the Sound Blaster's DMA reads what is really at D0000.
;   nasm -f bin dos/ems.asm -o EMS.SYS
        cpu 286
        org 0
HANDLES equ 64
header: dd -1
        dw 0xC000                   ; a character device, IOCTL
        dw strategy, interrupt
        db 'EMMXXXX0'               ; programs look for this at 000Ah of the segment of INT 67h

req:    dd 0
strategy:
        mov [cs:req], bx
        mov [cs:req+2], es
        retf
interrupt:
        pusha
        push ds
        push es
        push cs
        pop ds
        les bx, [req]
        mov word [es:bx+3], 0x0100  ; done; also "ready" for the question 4407h
        cmp byte [es:bx+2], 0
        jne .x
        call init
.x:     pop es
        pop ds
        popa
        retf

base:   dw 0                        ; the first 16 KB page of our memory, counted from address 0
total:  dw 0
used:   dw 0
start:  times HANDLES+1 dw 0        ; per handle: its first entry in pages, and how many (0: a free handle)
count:  times HANDLES+1 dw 0
saved:  times HANDLES+1 db 0        ; the window is saved under this handle
ctx:    times (HANDLES+1)*8 db 0
pages:  times 256 db 0              ; the page numbers: first those of the handles, in one piece each, then the free ones

; AX = what the window wants (AH port EEh, AL port EDh) for page BX of handle DX. Carry: AH = the error. BX changes.
entry:  or dx, dx
        jz .h
        cmp dx, HANDLES
        ja .h
        xchg bx, dx
        shl bx, 1
        mov ax, [count+bx]
        or ax, ax
        jz .hx
        cmp dx, -1
        je .off
        cmp dx, ax
        jae .p
        add dx, [start+bx]
        shr bx, 1
        xchg bx, dx
        mov al, [pages+bx]
        xor ah, ah
        add ax, [base]
        or ah, 0x80
        ret                         ; (OR cleared the carry)
.off:   shr bx, 1
        mov dx, bx
        xor ax, ax
        ret
.p:     shr bx, 1
        mov dx, bx
        mov ah, 0x8A
        stc
        ret
.hx:    shr bx, 1
        mov dx, bx
.h:     mov ah, 0x83
        stc
        ret

; quarter DL shows what AX says
put:    push dx
        mov dh, al
        pushf
        cli                         ; the quarter is chosen for all: no interrupt may choose another now
        mov al, dl
        out 0xEC, al
        mov al, dh
        out 0xED, al
        mov al, ah
        out 0xEE, al
        popf
        pop dx
        ret
; AX = what quarter DL shows
get:    pushf
        cli
        mov al, dl
        out 0xEC, al
        in al, 0xEE
        mov ah, al
        in al, 0xED
        popf
        ret

int67:  cld
        cmp ah, 0x44
        jne general
        push ds                     ; 44h: page BX of handle DX into quarter AL. The one that has to be quick
        push bx
        push dx
        push ax
        push cs
        pop ds
        cmp al, 3
        ja .q
        call entry
        jc .e
        pop dx
        push dx
        xor dh, dh
        call put
        xor ah, ah
.e:     pop bx
        mov al, bl
        pop dx
        pop bx
        pop ds
        iret
.q:     mov ah, 0x8B
        jmp .e

%define F_ES [bp+0]
%define F_DS [bp+2]
%define F_BX [bp+12]
%define F_DX [bp+14]
%define F_AX [bp+18]
general:
        pusha
        push ds
        push es
        mov bp, sp
        push cs
        pop ds
        mov cl, ah
        sub cl, 0x40
        cmp cl, 14
        ja bad
        xor ch, ch
        mov si, cx
        shl si, 1
        xor ah, ah
        call [table+si]             ; gives AH; AL stays unless it is changed in the frame
ret_:   mov [bp+19], ah
        pop es
        pop ds
        popa
        iret
bad:    mov ah, 0x84
        jmp ret_
table:  dw f_ok, f_frame, f_pages, f_alloc, f_none, f_free, f_version, f_save, f_restore
        dw f_none, f_none, f_handles, f_owned, f_all, f_map
f_none: mov ah, 0x84
f_ok:   ret
f_frame:
        mov word F_BX, 0xD000
        ret
f_pages:
        mov ax, [total]
        mov F_DX, ax
        sub ax, [used]
        mov F_BX, ax
        xor ah, ah
        ret
f_version:
        mov byte F_AX, 0x32
        ret

f_alloc:
        mov ah, 0x89
        or bx, bx
        jz .x
        mov ah, 0x87
        cmp bx, [total]
        ja .x
        mov dx, [total]
        sub dx, [used]
        inc ah
        cmp bx, dx
        ja .x
        mov si, 2
        mov cx, HANDLES
.f:     cmp word [count+si], 0
        je .got
        inc si
        inc si
        loop .f
        mov ah, 0x85
        ret
.got:   mov [count+si], bx
        mov ax, [used]
        mov [start+si], ax
        add [used], bx
        shr si, 1
        mov F_DX, si
        xor ah, ah
.x:     ret

; SI = 2 * handle DX, CX = its pages; carry: there is none (AH = 83h)
handle: or dx, dx
        jz .no
        cmp dx, HANDLES
        ja .no
        mov si, dx
        shl si, 1
        mov cx, [count+si]
        or cx, cx
        jz .no
        ret
.no:    mov ah, 0x83
        stc
        ret

f_free: call handle
        jc .x
        mov bx, dx
        mov ah, 0x86
        cmp byte [saved+bx], 0
        jne .x
        ; its pages go behind all the others: turn round its piece, the rest, and both together
        mov ax, [start+si]
        push si
        mov si, ax
        mov di, ax
        add di, cx
        push di
        call turn
        pop si
        mov di, [used]
        call turn
        mov si, ax
        mov di, [used]
        call turn
        pop si
        sub [used], cx
        mov word [count+si], 0
        mov si, 2
        mov dx, HANDLES
.m:     cmp [start+si], ax
        jbe .n
        sub [start+si], cx
.n:     inc si
        inc si
        dec dx
        jnz .m
        xor ah, ah
.x:     ret
; the entries SI to DI-1 in the other order
turn:   push ax
.l:     dec di
        cmp si, di
        jge .x
        mov al, [pages+si]
        xchg al, [pages+di]
        mov [pages+si], al
        inc si
        jmp .l
.x:     pop ax
        ret

f_save: call handle
        jc .x
        mov bx, dx
        mov ah, 0x8D
        cmp byte [saved+bx], 0
        jne .x
        mov byte [saved+bx], 1
        shl bx, 3
        lea di, [ctx+bx]
        push ds
        pop es
        call getall
        xor ah, ah
.x:     ret
f_restore:
        call handle
        jc .x
        mov bx, dx
        mov ah, 0x8E
        cmp byte [saved+bx], 0
        je .x
        mov byte [saved+bx], 0
        shl bx, 3
        lea si, [ctx+bx]
        call putall
        xor ah, ah
.x:     ret
getall: xor dl, dl                  ; the four quarters to ES:DI
.l:     call get
        stosw
        inc dl
        cmp dl, 4
        jb .l
        ret
putall: xor dl, dl                  ; and back from DS:SI
.l:     lodsw
        call put
        inc dl
        cmp dl, 4
        jb .l
        ret

f_handles:
        xor bx, bx
        mov si, 2
        mov cx, HANDLES
.l:     cmp word [count+si], 1
        cmc
        adc bx, 0
        inc si
        inc si
        loop .l
        mov F_BX, bx
        ret
f_owned:
        call handle
        jc .x
        mov F_BX, cx
        xor ah, ah
.x:     ret
f_all:  mov es, F_ES                ; every handle and its pages to ES:DI
        xor bx, bx
        mov dx, 1
        mov si, 2
.l:     mov cx, [count+si]
        jcxz .n
        inc bx
        mov ax, dx
        stosw
        mov ax, cx
        stosw
.n:     inc si
        inc si
        inc dx
        cmp dx, HANDLES
        jbe .l
        mov F_BX, bx
        xor ah, ah
        ret
f_map:  cmp al, 3                   ; the window as 8 bytes: 0 to ES:DI, 1 from DS:SI, 2 both, 3 how many bytes
        ja .bad
        je .size
        mov si, [bp+6]
        mov es, F_ES
        mov cl, al
        test cl, 1
        jnz .set
        call getall
        or cl, cl
        jz .ok
.set:   mov ds, F_DS
        call putall
.ok:    xor ah, ah
        ret
.size:  mov byte F_AX, 8
        ret
.bad:   mov ah, 0x8F
        ret

; ── only until DOS has loaded us ──
resident_end:
init:   mov [cs:bxreq], bx
        mov [cs:bxreq+2], es
        mov dx, m_name
        call say
        lds si, [es:bx+0x12]        ; the line of CONFIG.SYS: the name, then the number
.name:  lodsb
        cmp al, ' '
        ja .name
        jb .noarg_tab
.sp:    lodsb
        cmp al, ' '
        je .sp
.sp1:   xor cx, cx
        cmp al, 9
        je .sp
        jmp .dig
.noarg_tab:
        cmp al, 9
        je .sp
        xor cx, cx
        jmp .numd
.dig:   sub al, '0'
        cmp al, 9
        ja .numd
        xor ah, ah
        cmp cx, 6000
        ja .next                    ; (more than there can be)
        imul cx, cx, 10
        add cx, ax
.next:  lodsb
        jmp .dig
.numd:  push cs
        pop ds
        shr cx, 4
        jnz .n1
        mov cx, 64
.n1:    cmp cx, 255
        jbe .n2
        mov cx, 255
.n2:    mov [total], cx
        mov ax, 0x4300
        int 0x2F
        mov dx, m_noxms
        cmp al, 0x80
        jne .fail
        mov ax, 0x4310
        int 0x2F
        mov [xms], bx
        mov [xms+2], es
        mov ah, 8
        call far [xms]              ; AX = the largest free block, KB
        shr ax, 4
        mov dx, m_nomem
        cmp ax, 2
        jb .fail
        dec ax                      ; 16 KB are lost to begin at a page
        cmp ax, [total]
        jae .n3
        mov [total], ax
.n3:    mov dx, [total]
        inc dx
        shl dx, 4
        mov ah, 9
        call far [xms]              ; DX = its handle
        or ax, ax
        jz .nomem
        mov ah, 0x0C
        call far [xms]              ; it stays where it is: DX:BX
        or ax, ax
        jz .nomem
        add bx, 0x3FFF
        adc dx, 0
        shl bx, 1
        rcl dx, 1
        shl bx, 1
        rcl dx, 1
        mov [base], dx
        xor bx, bx
.pg:    mov [pages+bx], bl
        inc bl
        jnz .pg
        xor ax, ax
        mov es, ax
        cli
        mov word [es:4*0x67], int67
        mov [es:4*0x67+2], cs
        sti
        mov ax, [total]
        shl ax, 4
        mov di, m_kb + 4
        mov bx, 10
.d:     xor dx, dx
        div bx
        add dl, '0'
        dec di
        mov [di], dl
        or ax, ax
        jnz .d
        mov dx, di
        call say
        mov ax, resident_end
        jmp .end
.nomem: mov dx, m_nomem
.fail:  call say
        xor ax, ax                  ; nothing stays
.end:   les bx, [bxreq]
        mov [es:bx+0x0E], ax
        mov [es:bx+0x10], cs
        ret
say:    push ax
        mov ah, 9
        int 0x21
        pop ax
        ret
bxreq:  dd 0
xms:    dd 0
m_name: db 'EMS.SYS: expanded memory, LIM 3.2: $'
m_noxms: db 'no XMS driver before it', 13, 10, '$'
m_nomem: db 'no extended memory free', 13, 10, '$'
m_kb:   db '     KB, window at D000', 13, 10, '$'
