; A DOS program that times single instructions, memory, the screen in modes 13h and 12h and the disk (it
; only reads it), with timer channel 2 and interrupts off. Not one of the tests of run.py.
;   nasm -f bin tests/mbench.asm -o MBENCH.COM      then at the DOS prompt: mbench > out.txt
; It prints a name and a count of 1.193182 MHz timer ticks (disk: 18.2 Hz ticks for 2 MB).
; Clocks per instruction = (count - empty) * 25.3125 / 1.193182 / 20000.
; The results and what they mean: docs/benchmarks.md
cpu 286
org 0x100
%define LOOPS 200
%define COPIES 100
start:  cld
        mov ax,cs
        add ax,0x1000
        mov [bufseg],ax             ; a 64K segment of its own
        add ax,0x1000
        mov [bufseg2],ax
%macro T 2+                 ; name, instruction(s)
        jmp %%go
%%n:    db %1,0
%%go:   call setup
        call tstart
        mov cx,LOOPS
        align 16
%%l:    times COPIES %2
        dec cx
        jz %%e
        jmp near %%l
%%e:    call tstop
        mov si,%%n
        call report
%endmacro
%macro R 2                  ; name, routine: does its own thing between tstart/tstop
        jmp %%go
%%n:    db %1,0
%%go:   call setup
        call tstart
        call %2
        call tstop
        push cs
        pop ds
        push cs
        pop es
        mov si,%%n
        call report
%endmacro
        R "empty", emptyl
        T "nop", nop
        T "mov_r_r", mov dx,bx
        T "add_r_r", add dx,bx
        T "add_r_i16", add dx,0x1234
        T "mov_r_m", mov dx,[si]
        T "mov_r_mbxsi8", mov dx,[bx+di+2]
        T "mov_m_r", mov [si],dx
        T "add_r_m", add dx,[si]
        T "add_m_r", add [si],dx
        T "mov_r_m_odd", mov dx,[si+1]
        T "shl_8", shl dx,8
        T "mul_r16", mul bx
        T "imul_r16", imul bx
        T "div_r16", div bx
        T "idiv_r16", idiv bx
        T "jmp_short", db 0xEB,0
        T "jz_nottaken", db 0x74,0
        T "lea", lea bp,[bx+di+2]
        ; pairs
        jmp p1
n1:     db "push_pop",0
p1:     call setup
        call tstart
        mov cx,LOOPS
.l:     
%rep COPIES
        push dx
        pop dx
%endrep
        dec cx
        jz .e
        jmp near .l
.e:     call tstop
        mov si,n1
        call report
        T "call_ret", call nearret
        T "les", les bp,[si]
        push cs
        pop es
        R "stosw_ram_64K", stos64
        R "movsw_ram_32K", movs32
        R "movsw_cached_1Kx32", movsc
        R "lodsw_ram_64K", lods64
        R "read_stride16_4096", stride
        mov ax,0x13
        int 0x10
        call vga
        mov ax,0x12
        int 0x10
        call ega
        mov ax,3
        int 0x10
        mov si,vbuf
        call puts
        call disk
        mov si,done
        call puts
        mov ax,0x4C00
        int 0x21
nearret: ret
emptyl: mov cx,LOOPS
.l:     dec cx
        jz .e
        jmp near .l
.e:     ret
stos64: mov es,[bufseg]
        xor di,di
        mov cx,32768
        xor ax,ax
        rep stosw
        ret
movs32: mov es,[bufseg]
        mov ds,[bufseg2]
        xor si,si
        mov di,0
        mov cx,16384
        rep movsw
        ret
movsc:  mov dx,32
.l:     mov si,0x5000
        mov di,0x5800
        mov cx,512
        rep movsw
        dec dx
        jnz .l
        ret
lods64: mov ds,[bufseg]
        xor si,si
        mov cx,32768
        rep lodsw
        ret
stride: mov ds,[bufseg]             ; every read a cache miss: 64K in 16 byte steps
        xor si,si
        mov cx,4096
.l:     mov ax,[si]
        add si,16
        loop .l
        ret
vga:    push cs
        pop ds
        call setup
        call tstart                 ; clear the mode 13h screen
        mov ax,0xA000
        mov es,ax
        xor di,di
        mov ax,0x0101
        mov cx,32000
        rep stosw
        call tstop
        mov [v1],ax
        call setup                  ; copy a buffer to it, as games do
        call tstart
        mov ax,0xA000
        mov es,ax
        mov ds,[bufseg]
        xor si,si
        xor di,di
        mov cx,32000
        rep movsw
        call tstop
        push cs
        pop ds
        mov [v2],ax
        call setup                  ; byte writes
        call tstart
        mov ax,0xA000
        mov es,ax
        xor di,di
        mov cx,32000
        mov al,3
        rep stosb
        call tstop
        mov [v3],ax
        call setup                  ; reads
        call tstart
        mov ax,0xA000
        mov ds,ax
        xor si,si
        mov cx,32000
        rep lodsw
        call tstop
        push cs
        pop ds
        mov [v4],ax
        push cs
        pop es
        mov di,vbuf
        mov si,vn1
        mov ax,[v1]
        call fmt
        mov si,vn2
        mov ax,[v2]
        call fmt
        mov si,vn3
        mov ax,[v3]
        call fmt
        mov si,vn4
        mov ax,[v4]
        call fmt
        xor al,al
        stosb
        ret
; Mode 12h, 640x480 in 16 colours, as Windows' VGA driver uses it: 8000 bytes (100 lines)
; each, with the graphics controller set as a driver sets it. The text goes on in vbuf.
%macro GC 2                 ; graphics controller register, value
        mov dx,0x3CE
        mov ax,(%2 << 8) | %1
        out dx,ax
%endmacro
ega:    push cs
        pop ds
        mov ax,0xA000
        mov es,ax
        GC 0,0x05                   ; a fill: set/reset on all planes, every bit
        GC 1,0x0F
        GC 8,0xFF
        call setup
        call tstart
        mov ax,0xA000
        mov es,ax
        xor di,di
        mov cx,8000
        rep stosb
        call tstop
        mov [e1],ax
        GC 8,0x55                   ; masked: read the byte for the latches, then write
        call setup
        call tstart
        mov ax,0xA000
        mov es,ax
        xor di,di
        mov cx,8000
.m0:    mov ah,[es:di]
        stosb
        loop .m0
        call tstop
        mov [e2],ax
        GC 1,0x00                   ; write mode 2: the colour is the byte written
        GC 5,0x02
        GC 8,0x0F
        call setup
        call tstart
        mov ax,0xA000
        mov es,ax
        xor di,di
        mov cx,8000
.m2:    mov ah,[es:di]
        mov al,0x0A
        stosb
        loop .m2
        call tstop
        mov [e3],ax
        GC 5,0x01                   ; write mode 1: a copy inside the screen through the latches
        GC 8,0xFF
        call setup
        call tstart
        mov ax,0xA000
        mov es,ax
        mov ds,ax
        xor si,si
        mov di,16000
        mov cx,8000
        rep movsb
        call tstop
        push cs
        pop ds
        mov [e4],ax
        GC 5,0x00                   ; reads of one plane
        GC 4,0x00
        call setup
        call tstart
        mov ax,0xA000
        mov ds,ax
        xor si,si
        mov cx,8000
        rep lodsb
        call tstop
        push cs
        pop ds
        mov [e5],ax
        call setup                  ; the driver's own work between runs: writes to 3CEh
        call tstart
        mov dx,0x3CE
        mov ax,0xFF08
        mov cx,8000
.io:    out dx,ax
        loop .io
        call tstop
        mov [e6],ax
        push cs
        pop es
        mov di,vbuf                 ; after what vga left there
.end:   cmp byte [di],0
        je .put
        inc di
        jmp .end
.put:   mov bx,enames
        mov bp,e1
        mov cx,6
.fmt:   mov si,[bx]
        mov ax,[bp]
        push bx
        push cx
        call fmt
        pop cx
        pop bx
        add bx,2
        add bp,2
        loop .fmt
        xor al,al
        stosb
        ret
; 2 MB from the hard disk with INT 13h, read only; BIOS ticks (18.2 Hz)
disk:   mov ax,0x40
        mov es,ax
        mov bx,[es:0x6C]
.w:     cmp bx,[es:0x6C]
        je .w
        mov bx,[es:0x6C]
        mov [v1],bx
        mov word [cyl],10
        mov byte [cnt],0
.r:     mov es,[bufseg]
        xor bx,bx
        mov ax,0x0220               ; 32 sectors = 16 KB
        mov cx,[cyl]
        xchg ch,cl
        shl cl,6
        or cl,1
        mov dx,0x0080
        int 0x13
        jc .bad
        inc word [cyl]
        inc byte [cnt]
        cmp byte [cnt],128          ; 2 MB
        jb .r
        mov ax,0x40
        mov es,ax
        mov ax,[es:0x6C]
        sub ax,[v1]
        push cs
        pop es
        mov si,dn
        jmp report
.bad:   mov al,ah
        xor ah,ah
        push cs
        pop es
        mov si,db_
        jmp report
setup:  push cs
        pop ds
        push cs
        pop es
        mov si,0x5000
        mov di,0x5000
        mov bx,1
        mov ax,100
        xor dx,dx
        ret
tstart: cli
        push ax
        in al,0x61
        and al,0xFC
        out 0x61,al                 ; gate off, speaker off
        mov al,0xB0                 ; channel 2, lo/hi, mode 0
        out 0x43,al
        mov al,0xFF
        out 0x42,al
        out 0x42,al
        in al,0x61
        or al,1
        out 0x61,al                 ; go
        pop ax
        ret
tstop:  in al,0x61
        and al,0xFC
        out 0x61,al
        mov al,0x80
        out 0x43,al
        in al,0x42
        mov ah,al
        in al,0x42
        xchg al,ah
        not ax
        sti
        ret
report: push cs
        pop es
        mov di,line
        call fmt
        xor al,al
        stosb
        mov si,line
puts:   lodsb
        or al,al
        jz .e
        mov dl,al
        mov ah,2
        int 0x21
        jmp puts
.e:     ret
fmt:    push ax                     ; name at si, number ax -> di
.c:     lodsb
        or al,al
        jz .n
        stosb
        jmp .c
.n:     mov al,' '
        stosb
        pop ax
        mov bx,10
        xor cx,cx
.d:     xor dx,dx
        div bx
        push dx
        inc cx
        or ax,ax
        jnz .d
.o:     pop ax
        add al,'0'
        stosb
        loop .o
        mov ax,0x0A0D
        stosw
        ret
vn1:    db "vga_stosw_64000",0
vn2:    db "vga_movsw_64000",0
vn3:    db "vga_stosb_32000",0
vn4:    db "vga_lodsw_64000",0
en1:    db "ega_fill_8000",0
en2:    db "ega_masked_wm0_8000",0
en3:    db "ega_masked_wm2_8000",0
en4:    db "ega_latchcopy_8000",0
en5:    db "ega_read_8000",0
en6:    db "ega_out_3ce_8000",0
enames: dw en1,en2,en3,en4,en5,en6
e1: dw 0
e2: dw 0
e3: dw 0
e4: dw 0
e5: dw 0
e6: dw 0
dn:     db "disk_2MB_18.2Hz",0
db_:    db "disk_error",0
done:   db "ALLDONE",13,10,0
v1: dw 0
v2: dw 0
v3: dw 0
v4: dw 0
cyl: dw 0
cnt: db 0
bufseg: dw 0
bufseg2: dw 0
line: times 60 db 0
vbuf: times 400 db 0
%if ($-$$) > 0x4E00
%error too big
%endif
