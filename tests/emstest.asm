; A boot sector (and the sectors behind it) for dos/ems.asm, without DOS: it stands in for it. It has a small INT 21h
; (prints) and an XMS driver of one block at 123400h, loads EMS.SYS at 2000:0 as DOS does, then uses INT 67h.
; It says the driver's line, "bad" and the number of each check that failed, then EMS and how many checks were made.
;   nasm -Ibuild/ -f bin tests/emstest.asm      (needs build/EMS.SYS)
        cpu 286
        org 0x7C3E
DRV     equ 0x2000
start:  xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov ax, 0x0200 + 12         ; the rest of us: sectors 2-13
        mov bx, 0x7E00
        mov cx, 0x0002
        xor dx, dx
        int 0x13
        jnc main
        mov ax, 0x0E00 + 'D'
        int 0x10
.h:     hlt
        jmp .h
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55

%macro CHECK 1                      ; a condition that must hold
        pushf
        inc word [cs:checks]
        popf
        j%1 %%ok
        call wrong
%%ok:
%endmacro
%macro EMM 1-2 0                    ; a call that must answer AH = the second
        mov ah, %1
        int 0x67
        cmp ah, %2
        CHECK e
%endmacro

main:   mov word [4*0x21], int21
        mov [4*0x21+2], ds
        mov word [4*0x2F], int2f
        mov [4*0x2F+2], ds
        mov ax, DRV
        mov es, ax
        xor di, di
        mov si, driver
        mov cx, (driver_end - driver + 1) / 2
        rep movsw
        mov ax, [driver+6]          ; where DOS finds the two entries
        mov [strat], ax
        mov ax, [driver+8]
        mov [intr], ax
        push ds
        pop es
        mov bx, packet
        call far [strat]
        call far [intr]
        cmp word [packet+0x10], DRV ; what stays
        CHECK e
        cmp word [packet+0x0E], 0x400
        CHECK a
        cmp word [locked], 1
        CHECK e
        mov ax, [4*0x67+2]          ; how programs find it
        mov es, ax
        mov si, name
        mov di, 10
        mov cx, 8
        repe cmpsb
        CHECK e
        ; ── the simple ones ──
        EMM 0x40
        EMM 0x41
        cmp bx, 0xD000
        CHECK e
        EMM 0x46
        cmp al, 0x32
        CHECK e
        call free_
        cmp bx, 8                   ; 128 KB were asked for
        CHECK e
        cmp dx, 8
        CHECK e
        xor bx, bx
        EMM 0x43, 0x89
        mov bx, 9
        EMM 0x43, 0x87
        ; ── three handles, a mark in every page ──
        mov bx, 3
        call alloc
        mov [h1], dx
        mov bx, 2
        call alloc
        mov [h2], dx
        mov bx, 2
        call alloc
        mov [h3], dx
        mov bx, 2
        EMM 0x43, 0x88
        EMM 0x4B
        cmp bx, 3
        CHECK e
        mov dx, [h1]
        EMM 0x4C
        cmp bx, 3
        CHECK e
        mov dx, [h1]
        mov cx, 3
        mov si, 0x1100
        call mark
        mov dx, [h2]
        mov cx, 2
        mov si, 0x2200
        call mark
        mov dx, [h3]
        mov cx, 2
        mov si, 0x3300
        call mark
        call see1
        call see3
        mov dx, [h2]
        mov cx, 2
        mov si, 0x2200
        call see
        ; the memory: page 0 of the first handle begins at 124000h, the first 16 KB border in the block
        push ds
        pop es
        mov si, gdt
        mov cx, 1
        mov ah, 0x87
        int 0x15
        cmp word [copied], 0x1100
        CHECK e
        ; ── free the one in the middle, take three: the free one and those two ──
        mov dx, [h2]
        EMM 0x45
        mov dx, [h2]
        EMM 0x4C, 0x83
        call free_
        cmp bx, 3
        CHECK e
        call see1
        call see3
        mov bx, 3
        call alloc
        mov [h2], dx
        mov cx, 3
        mov si, 0x4400
        call mark
        call see1
        call see3
        mov dx, [h2]
        mov cx, 3
        mov si, 0x4400
        call see
        call free_
        or bx, bx
        CHECK z
        push ds
        pop es
        mov di, list
        EMM 0x4D
        cmp bx, 3
        CHECK e
        mov ax, [list+2]
        add ax, [list+6]
        add ax, [list+10]
        cmp ax, 8
        CHECK e
        ; ── the window: saved, changed, back ──
        mov dx, [h1]
        mov cx, 3
        mov si, 0
.w:     mov ax, si                  ; pages 0-2 of the first in quarters 0-2, page 0 of the third in 3
        mov bx, si
        EMM 0x44
        inc si
        loop .w
        mov dx, [h3]
        mov al, 3
        xor bx, bx
        EMM 0x44
        cmp al, 3                   ; AL stays
        CHECK e
        call window
        mov dx, [h1]
        EMM 0x47
        EMM 0x47, 0x8D
        EMM 0x45, 0x86
        mov ax, 0x4E03
        int 0x67
        cmp ax, 8
        CHECK e
        push ds
        pop es
        mov di, map
        mov al, 0
        EMM 0x4E
        call other
        mov dx, [h1]
        EMM 0x48
        EMM 0x48, 0x8E
        call window
        call other
        mov si, map
        mov al, 1
        EMM 0x4E
        call window
        mov al, 4
        EMM 0x4E, 0x8F
        ; ── the BIOS moves memory through the same window and leaves it ──
        push ds
        pop es
        mov si, gdt
        mov cx, 0x100
        mov ah, 0x87
        int 0x15
        call window
        ; ── what must be refused ──
        mov dx, [h1]
        xor bx, bx
        mov al, 4
        EMM 0x44, 0x8B
        mov bx, 3
        mov al, 0
        EMM 0x44, 0x8A
        mov dx, 0
        xor bx, bx
        EMM 0x44, 0x83
        mov dx, 65
        EMM 0x44, 0x83
        EMM 0x49, 0x84
        EMM 0x60, 0x84
        call window
        mov dx, [h1]                ; FFFFh: the quarter shows its own memory again
        mov bx, -1
        mov al, 0
        EMM 0x44
        mov ax, 0xD000
        mov es, ax
        mov word [es:0], 0x5A5A
        cmp word [es:0], 0x5A5A
        CHECK e
        call see1
        call see3
        ; ── all given back ──
        mov dx, [h3]
        EMM 0x45
        mov dx, [h1]
        EMM 0x45
        mov dx, [h2]
        mov cx, 3
        mov si, 0x4400
        call see
        mov dx, [h2]
        EMM 0x45
        call free_
        cmp bx, 8
        CHECK e
        EMM 0x4B
        or bx, bx
        CHECK z
        mov bx, 8                   ; and all of it in one piece, every page its own
        call alloc
        mov [h1], dx
        mov cx, 8
        mov si, 0x5500
        call mark
        mov dx, [h1]
        mov cx, 8
        mov si, 0x5500
        call see

        mov dx, m_ems
        mov ah, 9
        int 0x21
        mov ax, [checks]
        call num
        mov dx, m_bad
        mov ah, 9
        int 0x21
        mov ax, [bad]
        call num
        mov al, '.'
        call putc
.halt:  hlt
        jmp .halt

see1:   mov dx, [h1]
        mov cx, 3
        mov si, 0x1100
        jmp see
see3:   mov dx, [h3]
        mov cx, 2
        mov si, 0x3300
        jmp see
free_:  EMM 0x42
        ret
alloc:  EMM 0x43
        ret
; the word SI + page at the start and the end of each of the CX pages of handle DX, through quarter page mod 4
mark:   xor bx, bx
.l:     call show
        mov [es:0], si
        mov [es:0x3FFE], si
        inc si
        inc bx
        loop .l
        ret
; are they there? Through another quarter
see:    xor bx, bx
.l:     xor bx, 1
        call show_q
        xor bx, 1
        call page
        cmp [es:0], si
        CHECK e
        cmp [es:0x3FFE], si
        CHECK e
        inc si
        inc bx
        loop .l
        ret
show:   call show_q
page:   push bx
        mov al, [quarter]
        EMM 0x44
        pop bx
        ret
show_q: mov al, bl                  ; ES = quarter BX mod 4, and its number
        and al, 3
        mov [quarter], al
        xor ah, ah
        shl ax, 10
        add ax, 0xD000
        mov es, ax
        ret
; quarters 0-3 show pages 0-2 of the first handle and page 0 of the third
window: push es
        mov ax, 0xD000
        mov es, ax
        cmp word [es:0], 0x1100
        CHECK e
        cmp word [es:0x4000], 0x1101
        CHECK e
        cmp word [es:0x8000], 0x1102
        CHECK e
        cmp word [es:0xC000], 0x3300
        CHECK e
        pop es
        ret
other:  mov dx, [h2]                ; all four show page 0 of the second
        mov cx, 4
.l:     mov ax, cx
        dec ax
        xor bx, bx
        EMM 0x44
        loop .l
        push es
        mov ax, 0xD000
        mov es, ax
        cmp word [es:0xC000], 0x4400
        CHECK e
        pop es
        ret

wrong:  pushf
        pusha
        push ds
        push es
        push cs
        pop ds
        inc word [bad]
        mov dx, m_bad
        mov ah, 9
        int 0x21
        mov ax, [checks]
        call num
        pop es
        pop ds
        popa
        popf
        ret
num:    mov bx, 10
        xor cx, cx
.d:     xor dx, dx
        div bx
        push dx
        inc cx
        or ax, ax
        jnz .d
.p:     pop ax
        add al, '0'
        call putc
        loop .p
        ret
putc:   mov ah, 0x0E
        mov bx, 7
        int 0x10
        ret

int21:  pusha                       ; AH = 09h only
        mov si, dx
.l:     lodsb
        cmp al, '$'
        je .x
        call putc
        jmp .l
.x:     popa
        iret
int2f:  cmp ax, 0x4300
        jne .a
        mov al, 0x80
        iret
.a:     push cs
        pop es
        mov bx, xms
        iret
xms:    cmp ah, 8
        jne .9
        mov ax, 2048
        mov dx, ax
        retf
.9:     cmp ah, 9
        jne .c
        mov dx, 0x77
        mov ax, 1
        retf
.c:     xor ax, ax
        cmp dx, 0x77
        jne .x
        inc ax
        mov word [cs:locked], ax
        mov dx, 0x12
        mov bx, 0x3400
.x:     retf

strat:  dw 0, DRV
intr:   dw 0, DRV
packet: db 26, 0, 0
        dw 0
        times 8 db 0
        db 0
        dd 0
        dw line, 0
        times 8 db 0
line:   db 'C:\EMS.SYS 128', 13, 10
name:   db 'EMMXXXX0'
gdt:    times 16 db 0
        dw 0xFFFF
        db 0x00, 0x40, 0x12, 0x93   ; from 124000h
        dw 0
        dw 0xFFFF
        dw copied
        db 0, 0x93
        dw 0
        times 16 db 0
m_ems:  db 'EMS $'
m_bad:  db ' bad $'
locked: dw 0
checks: dw 0
bad:    dw 0
h1:     dw 0
h2:     dw 0
h3:     dw 0
quarter: db 0
map:    times 8 db 0
list:   times 16 dw 0
        align 2
driver: incbin "EMS.SYS"
driver_end:
        times 512*13 - 62 - ($ - $$) db 0
copied  equ 0xA000
