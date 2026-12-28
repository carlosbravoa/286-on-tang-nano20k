; A DOS program that checks the CPU: random multiplies and divides, repeated strings, and
; arithmetic, stack and memory instructions, with faults among them; then the same again with
; the timer interrupting some 5,000 times a second. Not one of the tests of run.py.
;   nasm -f bin tests/cputest.asm -o CPUTEST.COM      then at the DOS prompt: cputest
; Each group ends in two sums of all its results. The right ones, below, came from SPK286 as it is
; (without the patches of rtl/cpu_fast). Multiply and divide are also checked with shifts and adds
; ("wrong" counts those). Only flags that the 80286 manual defines are looked at.
; It needs a 286 in real mode (no EMM386), 192 KB free and nothing else running.
; -DBARE: without DOS or a BIOS, for a simulator of the CPU alone (text goes to port E9).
cpu 286
%ifdef BARE
org 0
%else
org 0x100
%endif
start:  cli
        cld
        mov ax,cs
        mov ds,ax
        mov es,ax
        mov ss,ax
        mov sp,stacktop
        xor ax,ax
        mov [ticks],ax
        mov [bad],ax
%ifdef BARE
        mov word [bufseg],0x2000
%else
        mov ax,cs
        add ax,0x1000
        mov [bufseg],ax
%endif
        push 0
        pop es
%macro HOOK 2
        mov ax,[es:%1*4]
        mov [old%1],ax
        mov ax,[es:%1*4+2]
        mov [old%1+2],ax
        mov word [es:%1*4],%2
        mov [es:%1*4+2],cs
%endmacro
%macro UNHOOK 1
        mov ax,[old%1]
        mov [es:%1*4],ax
        mov ax,[old%1+2]
        mov [es:%1*4+2],ax
%endmacro
        HOOK 0, fault
        HOOK 13, fault
        push cs
        pop es
        sti
        mov si,t_plain
        call puts
        call groups
        ; again, with a fast timer
        cli
        push 0
        pop es
        HOOK 8, tick
        push cs
        pop es
        mov ax,211
        call pit
        sti
        mov si,t_irq
        call puts
        call groups
        cli
        xor ax,ax
        call pit
        push 0
        pop es
        UNHOOK 8
        UNHOOK 0
        UNHOOK 13
        push cs
        pop es
        sti
        mov si,t_ticks
        call puts
        mov ax,[ticks]
        call hex
        mov si,t_ok
        cmp word [bad],0
        je .e
        mov si,t_bad
.e:     call puts
%ifdef BARE
        out 0xE4,al
        hlt
%else
        mov ax,[bad]
        mov ah,0x4C
        int 0x21
%endif

groups: mov si,t_md
        mov di,muldiv
        mov bx,want+0
        call group
        mov si,t_st
        mov di,strings
        mov bx,want+4
        call group
        mov si,t_op
        mov di,ops
        mov bx,want+8
group:  push bx                         ; si = name, di = routine, bx = the right sums
        call puts
        mov word [seed],0xACE1
        xor ax,ax
        mov [crc],ax
        mov [crc2],ax
        mov [wrong],ax
        mov [r_ax],ax
        mov [r_cx],ax
        mov [r_dx],ax
        mov [r_bp],ax
        mov es,[bufseg]                 ; the same 64 KB each time
        xor bx,bx
.f:     call rnd
        mov [es:bx],ax
        add bx,2
        jnz .f
        push cs
        pop es
        call di
        cld
        push cs
        pop ds
        mov es,[bufseg]
        xor bx,bx
.s:     mov ax,[es:bx]
        call sum
        add bx,2
        jnz .s
        push cs
        pop es
        mov ax,[crc]
        call hex
        mov ax,[crc2]
        call hex
        pop bx
        mov ax,[crc]
        cmp ax,[bx]
        jne .no
        mov ax,[crc2]
        cmp ax,[bx+2]
        jne .no
        mov ax,[wrong]
        or ax,ax
        jz .yes
        call hex
        mov si,t_wrong
        call puts
.no:    inc word [bad]
        mov si,t_no
        jmp puts
.yes:   mov si,t_yes
        jmp puts

; --- multiply and divide ---
%macro MD 2+                    ; flags to look at, instruction
        mov ax,[a]
        mov dx,[d]
        mov bx,[s]
        mov byte [cs:hit],0
        mov word [cs:len],%%e-%%b
%%b:    %2
%%e:    pushf
        pop cx
        cmp byte [cs:hit],0
        jne %%f
        call sum
        mov ax,dx
        call sum
        mov ax,cx
        and ax,%1
        call sum
        jmp short %%d
%%f:    mov ax,0xDEDE
        call sum
%%d:
%endmacro
muldiv: mov word [count],1000
.n:     call edge
        mov [a],ax
        call edge
        mov [d],ax
        call edge
        mov [s],ax
        call rnd
        test al,3
        jz .go
        mov ax,[s]                      ; mostly quotients that fit
        shr ax,1
        and [d],ax
        test byte [seed+1],1
        jz .go
        mov al,[s]
        shr al,1
        and [a+1],al
.go:    MD 0x801, mul bx
        MD 0x801, imul bx
        MD 0, div bx
        MD 0, idiv bx
        MD 0x801, mul bl
        MD 0x801, imul bh
        MD 0, div bl
        MD 0, idiv bl
        MD 0, idiv bh
        MD 0x801, imul dx,ax,0x1234
        MD 0x801, imul ax,bx,-3
        MD 0x801, mul word [s]
        MD 0, div word [s]
        MD 0, idiv byte [s+1]
        ; with shifts and adds: a * s, and the quotient back into the dividend
        mov ax,[a]
        mov bx,[s]
        call soft
        mov si,ax
        mov di,dx
        mov ax,[a]
        mul bx
        cmp ax,si
        jne .w1
        cmp dx,di
        je .r1
.w1:    inc word [wrong]
.r1:    mov ax,[d]
        cmp ax,bx
        jae .big
        mov dx,ax
        mov ax,[a]
        div bx
        cmp dx,bx
        jae .w2
        mov cx,dx
        call soft
        add ax,cx
        adc dx,0
        cmp ax,[a]
        jne .w2
        cmp dx,[d]
        je .r2
.w2:    inc word [wrong]
        jmp short .r2
.big:   mov byte [hit],0                ; it must fault
        mov word [len],2
        mov dx,ax
        mov ax,[a]
        div bx
        cmp byte [hit],1
        jne .w2
.r2:    dec word [count]
        jz .x
        jmp .n
.x:     ret
soft:   push bx                         ; dx:ax = ax * bx without mul
        push cx
        push si
        push di
        mov si,ax
        xor di,di
        xor ax,ax
        xor dx,dx
        mov cx,16
.l:     shr bx,1
        jnc .z
        add ax,si
        adc dx,di
.z:     shl si,1
        rcl di,1
        loop .l
        pop di
        pop si
        pop cx
        pop bx
        ret

; --- strings ---
place:  call rnd                        ; an address, one in four close to the ends of the segment
        test al,3
        jnz .r
        mov al,ah
        cbw
        sar ax,4
.r:     ret
strings: mov word [count],3000
.n:     call place
        mov si,ax
        call place
        mov di,ax
        call rnd
        mov cx,ax
        and cx,15
        test ah,0x3F
        jnz .sh
        mov cl,al
.sh:    call rnd
        mov bx,ax
        and bx,31
        shl bx,1
        mov bx,[strtab+bx]
        mov bp,ax
        call rnd
        mov ds,[bufseg]
        mov es,[cs:bufseg]
        mov byte [cs:hit],0
        mov word [cs:len],2             ; all are two bytes long: rep or a DS prefix, and the string
        test bp,0x4000
        jz .up
        cmp ax,ax
        std
        jmp short .do
.up:    cmp ax,ax
        cld
.do:    call bx
        pushf
        cld
        push cs
        pop ds
        push cs
        pop es
        call sum
        pop ax
        and ax,0x4C5
        call sum
        mov ax,cx
        call sum
        mov ax,si
        call sum
        mov ax,di
        call sum
        mov al,[hit]
        cbw
        call sum
        dec word [count]
        jnz .n
        ret
%macro S 2
%%r:    %1
        %2
        ret
[section .data]
        dw %%r
__?SECT?__
%endmacro
[section .data align=2]
strtab:
__?SECT?__
%macro SS 1
        S rep, movs%1
        S rep, stos%1
        S rep, movs%1
        S rep, lods%1
        S repe, cmps%1
        S repne, cmps%1
        S repe, scas%1
        S repne, scas%1
        S {db 0x3E}, movs%1
        S {db 0x3E}, stos%1
        S {db 0x3E}, lods%1
        S {db 0x3E}, cmps%1
        S {db 0x3E}, scas%1
        S rep, stos%1
        S rep, movs%1
        S rep, movs%1
%endmacro
        SS w
        SS b

; --- arithmetic, stack, memory ---
ops:    mov word [count],6000
.n:     call rnd
        mov si,ax
        cmp si,0xFFF0
        jae .n
        call rnd
        mov bx,ax
        and bx,31
        shl bx,1
        mov di,[optab+bx]
        call rnd
        mov bx,ax
        and bx,7
        and ax,0x8D5
        or ax,0x202
        push ax
        mov ax,[r_ax]
        mov cx,[r_cx]
        mov dx,[r_dx]
        mov bp,[r_bp]
        mov ds,[bufseg]
        popf
        call di
        pushf
        push cs
        pop ds
        mov [r_ax],ax
        mov [r_cx],cx
        mov [r_dx],dx
        mov [r_bp],bp
        call sum
        mov ax,cx
        call sum
        mov ax,dx
        call sum
        mov ax,bp
        call sum
        pop ax
        and ax,0xC5
        call sum
        call rnd                        ; keep the numbers from dying out
        add [r_ax],ax
        call rnd
        xor [r_cx],ax
        dec word [count]
        jnz .n
        ret
%macro O 1+
%%r:    %1
        ret
[section .data]
        dw %%r
__?SECT?__
%endmacro
%macro P 2-*
%%r:
%rep %0
        %1
%rotate 1
%endrep
        ret
[section .data]
        dw %%r
__?SECT?__
%endmacro
[section .data]
optab:
__?SECT?__
        O add [si],ax
        O adc ax,[si+1]
        O sub [si+3],dx
        O sbb byte [si],cl
        O xor ax,[bx+si]
        O cmp [si],cx
        O inc word [si]
        O dec byte [si+5]
        O neg word [si+1]
        O not ax
        O shl ax,cl
        O rcr word [si],3
        O rol dx,1
        O sar word [si+2],cl
        O and [si],dx
        O or cx,[si+7]
        O xchg [si],ax
        P lock, {xchg [si+1],dx}
        P push ax, pop word [si]
        P push word [si+1], pop cx
        P pusha, inc word [si], popa
        P push ax, push cx, push dx, pop ax, pop cx, pop dx
        P {enter 8,0}, {mov [bp-2],ax}, {mov dx,[bp-2]}, leave
        P {mov [si],ax}, {mov cx,[si]}
        P {mov [si],cl}, {add [si],ax}, {mov dx,[si]}
        P {mov [si],dx}, {mov [si+2],ax}, {mov ax,[si+1]}
        P call near2, call near2
        P {mov byte [si+1],0x5A}, {sub ax,[si]}
        P {lea bp,[bx+si+7]}, cbw, cwd
        P {test [si],ax}, jz short $+3, inc dx
        P {push word 0x1234}, {add ax,0x4321}, pop bp
        P pushf, pop dx, push dx, popf, {mov dx,[si]}
near2:  add ax,cx
        push ax
        pop bp
        ret

; --- interrupts ---
fault:  mov byte [cs:hit],1             ; divide error or segment overrun: go on after the instruction
        push bp
        mov bp,sp
        push ax
        mov ax,[cs:len]
        add [bp+2],ax
        pop ax
        pop bp
        iret
tick:   push ax
        inc word [cs:ticks]
        mov al,0x20
        out 0x20,al
        pop ax
        iret
pit:    push ax                         ; timer 0: ax = divisor
        mov al,0x36
        out 0x43,al
        pop ax
        out 0x40,al
        mov al,ah
        out 0x40,al
        ret

; --- small things ---
rnd:    push bx                         ; ax = the next number (xorshift)
        mov ax,[cs:seed]
        mov bx,ax
        shl bx,7
        xor ax,bx
        mov bx,ax
        shr bx,9
        xor ax,bx
        mov bx,ax
        shl bx,8
        xor ax,bx
        mov [cs:seed],ax
        pop bx
        ret
edge:   call rnd
        test al,7
        jnz .r
        mov bl,ah
        and bx,14
        mov ax,[edges+bx]
.r:     ret
sum:    push bx                         ; ax into the two sums
        mov bx,[cs:crc]
        rol bx,3
        xor bx,ax
        add bx,0x9E37
        mov [cs:crc],bx
        mov bx,[cs:crc2]
        add bx,ax
        rol bx,5
        mov [cs:crc2],bx
        pop bx
        ret
hex:    mov cx,4
.l:     rol ax,4
        push ax
        and al,15
        cmp al,10
        sbb al,0x69
        das
        call putc
        pop ax
        loop .l
        mov al,' '
putc:
%ifdef BARE
        out 0xE9,al
%else
        push dx
        mov dl,al
        mov ah,2
        int 0x21
        pop dx
%endif
        ret
puts:   lodsb
        or al,al
        jz .r
        call putc
        jmp puts
.r:     ret
[section .data]
edges:  dw 0,1,0x7F,0x80,0xFF,0x7FFF,0x8000,0xFFFF
want:   dw 0xBCD8,0x9804, 0x2EF1,0x4761, 0xD8B3,0xEDF2
t_plain db "CPUTEST",13,10,0
t_irq   db "with timer interrupts",13,10,0
t_md    db " muldiv  ",0
t_st    db " strings ",0
t_op    db " ops     ",0
t_yes   db "ok",13,10,0
t_no    db "WRONG",13,10,0
t_wrong db "wrong ",0
t_ticks db "ticks ",0
t_ok    db 13,10,"CPUTEST PASS",13,10,0
t_bad   db 13,10,"CPUTEST FAIL",13,10,0
[section .bss]
old0:   resw 2
old13:  resw 2
old8:   resw 2
seed:   resw 1
crc:    resw 1
crc2:   resw 1
wrong:  resw 1
count:  resw 1
a:      resw 1
d:      resw 1
s:      resw 1
len:    resw 1
hit:    resw 1
r_ax:   resw 1
r_cx:   resw 1
r_dx:   resw 1
r_bp:   resw 1
bufseg: resw 1
ticks:  resw 1
bad:    resw 1
        resb 512
stacktop:
