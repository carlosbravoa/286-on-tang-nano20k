; The picture of VESA mode 101h at its own address, 7B0000h, from protected mode: a boot sector.
; It writes 320 KB through five segments of 64 KB, each word its own number, and reads them back through the window at
; A0000h (port EFh); then a byte in each bank the other way round, at an odd address. A dot for each bank that is right
; both ways, X if not. WRONG=1: the third segment is 16 bytes off, which must be seen.
        cpu 286
        org 0x7C3E
%ifndef WRONG
WRONG   equ 0
%endif
start:  xor ax, ax
        mov ds, ax
        mov ss, ax
        mov sp, 0x7C00
        cld
        mov ax, 0x4F02
        mov bx, 0x101
        int 0x10
        mov si, 'S'
        cmp ax, 0x004F
        jne fail
        cli
        in al, 0x92
        or al, 2
        out 0x92, al
        lgdt [gdtr]
        smsw ax
        or al, 1
        lmsw ax
        jmp 0x08:pm
fail:   mov ax, si
        out 0xE9, al
        hlt
pm:     mov ax, 0x10
        mov ds, ax
        mov ss, ax
        mov dx, 0x20                ; the five segments: selectors 20h to 40h
.w:     mov es, dx
        xor di, di
.w1:    mov ax, di
        xor ah, dl
        stosw
        or di, di
        jnz .w1
        add dx, 8
        cmp dx, 0x40
        jbe .w
        mov ax, 0x18                ; the window
        mov ds, ax
        mov dx, 0x20
        mov cl, 3                   ; the bank
.r:     mov al, cl
        out 0xEF, al
        xor si, si
        mov bl, 'X'
.r1:    mov di, si
        lodsw
        xor ah, dl
        cmp ax, di
        jne .no
        or si, si
        jnz .r1
        mov byte [0x1235], 0xA5     ; and from the window to the segment
        mov es, dx
        cmp byte [es:0x1235], 0xA5
        jne .no
        mov bl, '.'
.no:    mov al, bl
        out 0xE9, al
        inc cx
        add dx, 8
        cmp dx, 0x40
        jbe .r
        mov al, 'E'
        out 0xE9, al
.h:     hlt
        jmp .h
%macro SEG 2                        ; base, access
        dw 0xFFFF, (%1) & 0xFFFF
        db (%1) >> 16, %2
        dw 0
%endmacro
gdt:    dw 0, 0, 0, 0
        SEG 0, 0x9A
        SEG 0, 0x92
        SEG 0x0A0000, 0x92
        SEG 0x7B0000, 0x92
        SEG 0x7C0000, 0x92
        SEG 0x7D0000 + 16 * WRONG, 0x92
        SEG 0x7E0000, 0x92
        SEG 0x7F0000, 0x92
gdtr:   dw gdtr - gdt - 1, gdt, 0
        times 510 - 62 - ($ - $$) db 0
        dw 0xAA55
