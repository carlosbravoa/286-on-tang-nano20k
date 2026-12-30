; BIOS of the 286 machine on the Tang Nano 20K. 16 KB ROM at F000:C000.
; Written for this machine: the disk is an SD card on an SPI port, the keyboard controller
; delivers set 1 scancodes, video is CGA-style text at B800.
;
; SD card layout:  sector 0        partition table of the hard disk (drive 80h is the whole card)
;                  sector 64...    one floppy image (drive 00h), if a boot sector is there
bits 16
cpu 286
org 0xC000

SPI_DATA        equ 0xE0
SPI_CTRL        equ 0xE1
SPI_CS          equ 1
SPI_SLOW        equ 2
SPI_AUTO        equ 4
FLOPPY_LBA      equ 64
EBDA_SEG        equ 0x9FC0          ; the last kilobyte of the 640 KB

; BIOS data area (segment 40h)
BD_EBDA         equ 0x0E
BD_EQUIP        equ 0x10
BD_MEMSIZE      equ 0x13
BD_KFLAGS       equ 0x17            ; 0 RShift 1 LShift 2 Ctrl 3 Alt 4 Scroll 5 Num 6 Caps 7 Ins
BD_KFLAGS2      equ 0x18            ; 0 LCtrl 1 LAlt 4 Scroll held 5 Num held 6 Caps held 7 Ins held
BD_KHEAD        equ 0x1A
BD_KTAIL        equ 0x1C
BD_KBUF         equ 0x1E
BD_MOTOR        equ 0x40            ; ticks until the floppy motor stops: only counted
BD_FDSTATUS     equ 0x41
BD_VMODE        equ 0x49
BD_VCOLS        equ 0x4A
BD_VPAGESIZE    equ 0x4C
BD_VPAGESTART   equ 0x4E
BD_VCURSOR      equ 0x50            ; 8 words: column, row of each page
BD_VCURTYPE     equ 0x60
BD_VPAGE        equ 0x62
BD_VCRTC        equ 0x63
BD_VMODEREG     equ 0x65
BD_VPALETTE     equ 0x66
BD_TICKS        equ 0x6C
BD_MIDNIGHT     equ 0x70
BD_BREAK        equ 0x71
BD_RESETFLAG    equ 0x72
BD_HDSTATUS     equ 0x74
BD_HDCOUNT      equ 0x75
BD_KBUFSTART    equ 0x80
BD_KBUFEND      equ 0x82
BD_VROWS        equ 0x84
BD_VCHARH       equ 0x85
BD_KFLAGS3      equ 0x96            ; 0 E1 seen 1 E0 seen 2 RCtrl 3 RAlt 4 101-key keyboard

MEM_KB          equ 1024 + 6848     ; all the memory, as the count at power on shows it

; our own data, in the EBDA
struc DRV
    .present    resb 1
    .spt        resb 1
    .heads      resb 1
    .type       resb 1              ; floppy type for INT 13h AH=08h
    .cyls       resw 1
    .base       resd 1              ; first sector on the card
    .total      resd 1              ; sectors
endstruc
E_SDHC          equ 0x10            ; 1 = the card is addressed in sectors
E_SDOK          equ 0x11
E_FLOPPY        equ 0x20
E_HD            equ 0x30
E_HDPARM        equ 0x40            ; the table INT 41h points to
E_REMOTE        equ 0xC0            ; drive B:, on another computer (pc286ctl.py knows these places)
E_RSERVE        equ 0xCE            ; 1 = it is being served
E_RSTATE        equ 0xD0            ; 1 = a request waits; the other side: 80h = done, 80h + an error
E_ROP           equ 0xD1            ; 2 read, 3 write
E_RCOUNT        equ 0xD2            ; sectors
E_RLBA          equ 0xD4            ; the first one
E_RBUF          equ 0xD8            ; where in memory
E_CLOCK         equ 0xE0            ; CLOCK_SIG if the date below is known; a reset keeps E0-EF
E_YEAR          equ 0xE2            ; a word
E_MONTH         equ 0xE4
E_DAY           equ 0xE5
E_TICKS         equ 0xE6            ; the tick count, kept over a reset
CLOCK_SIG       equ 0xC10C

; ───────────────────────────── reset ─────────────────────────────
cmos_table:                         ; register, value; ends with FFh
        db 0x0A, 0x26, 0x0B, 0x02, 0x0C, 0x00, 0x0D, 0x80, 0x0E, 0x00
        db 0x10, 0x44               ; drives A: and B: 1.44 MB
        db 0x12, 0xF0, 0x14, 0x21, 0x19, 0x2F
        db 0x15, 0x80, 0x16, 0x02   ; 640 KB
        db 0x17, 0xC0, 0x18, 0x1A   ; 6848 KB above 1 MB
        db 0x30, 0x00, 0x31, 0x1B
        db 0x32, 0x19               ; century
        db 0xFF
post:   cli
        cld
        mov ax, 0x0030
        mov ss, ax
        mov sp, 0x0100
        ; Was the CPU reset by a program to come back from protected mode? Then CMOS byte 0Fh
        ; says so: 05h or 0Ah = go on at the address in 0040:0067 (05h: after an end-of-interrupt),
        ; 09h = return through the stack saved there.
        mov al, 0x0F
        out 0x70, al
        in al, 0x71
        or al, al
        jz .cold
        mov ah, al
        mov al, 0x0F
        out 0x70, al
        xor al, al
        out 0x71, al
        cmp ah, 0x09
        je .back9
        cmp ah, 0x0A
        je .back
        cmp ah, 0x05
        jne .cold
        mov al, 0x20
        out 0x20, al
.back:  mov ax, 0x0040
        mov ds, ax
        jmp far [0x0067]
; 09h: the way the AT BIOS came back from its own block move, which programs use as well:
; the stack is the one saved in 0040:0067, with DS, ES, the registers of PUSHA and a far
; return address on it. A20 is turned off, AH = 0.
.back9: mov ax, 0x0040
        mov ds, ax
        mov ss, [0x0069]
        mov sp, [0x0067]
        xor al, al
        out 0x92, al
        pop ds
        pop es
        mov bp, sp
        mov byte [bp+15], 0
        popa
        sti
        retf 2
.cold:  mov si, cmos_table           ; what programs look up in the CMOS memory
.cm:    mov al, [cs:si]
        cmp al, 0xFF
        je .cmd
        out 0x70, al
        mov al, [cs:si+1]
        out 0x71, al
        add si, 2
        jmp .cm
.cmd:
        mov cx, 4                   ; the memory window: off
.win:   mov al, cl
        dec al
        out 0xEC, al
        xor al, al
        out 0xEE, al
        loop .win
        mov al, 2                   ; The SDRAM keeps what it had through a reset. A DOS that was
        out 0x92, al                ; loaded high leaves the mark "VDISK" at the start of the
        mov ax, 0xFFFF              ; memory above 1 MB, and the XMS driver of the next boot
        mov es, ax                  ; refuses to start when it finds it: wipe it.
        mov di, 0x0010
        xor ax, ax
        mov cx, 16
        cld
        rep stosw
        out 0x92, al
        ; interrupt controllers: IRQ0-7 at 08h, IRQ8-15 at 70h
        mov al, 0x11
        out 0x20, al
        out 0xA0, al
        mov al, 0x08
        out 0x21, al
        mov al, 0x70
        out 0xA1, al
        mov al, 0x04
        out 0x21, al
        mov al, 0x02
        out 0xA1, al
        mov al, 0x01
        out 0x21, al
        out 0xA1, al
        mov al, 0xF8                ; timer, keyboard, cascade
        out 0x21, al
        mov al, 0xEF                ; mouse
        out 0xA1, al
        ; timer 0: 18.2 Hz
        mov al, 0x36
        out 0x43, al
        xor al, al
        out 0x40, al
        out 0x40, al
        out 0x61, al                ; speaker off
        ; vectors and the BIOS data area
        xor ax, ax
        mov es, ax
        mov ds, ax
        mov bx, [0x46C]             ; the time of day, if this is a reset and not power on
        mov bp, [0x46E]
        xor di, di
        mov cx, 256
.vec:   mov ax, int_dummy
        stosw
        mov ax, cs
        stosw
        loop .vec
        xor ax, ax
        mov cx, 0x80                ; 0400-04FF
        rep stosw
        mov si, vector_table
.set:   cs lodsb
        or al, al
        jz .setdone
        xor ah, ah
        shl ax, 2
        mov di, ax
        cs lodsw
        stosw
        jmp .set
.setdone:
        mov ax, EBDA_SEG
        mov es, ax
        xor di, di
        xor ax, ax
        mov cx, E_CLOCK / 2
        rep stosw                   ; clear the EBDA, but for the clock
        add di, 16
        mov cx, 0x200 - E_CLOCK / 2 - 8
        rep stosw
        mov word [es:0], 1          ; its size in KB
        mov [es:E_TICKS], bx
        mov [es:E_TICKS+2], bp
        push es
        pop ds
        call mouse_reset
        mov ax, 0x40
        mov ds, ax
        mov word [BD_EBDA], EBDA_SEG
        mov word [BD_MEMSIZE], 639
        mov word [BD_EQUIP], 0x0024 ; 80x25 colour, a mouse
        mov word [BD_KHEAD], BD_KBUF
        mov word [BD_KTAIL], BD_KBUF
        mov word [BD_KBUFSTART], BD_KBUF
        mov word [BD_KBUFEND], BD_KBUF + 32
        mov byte [BD_KFLAGS3], 0x10
        call clock_init
        call fonts_init
        mov ax, 0x0003
        int 0x10
        sti
        mov si, msg_logo            ; "286" in blocks, the name beside it
        mov bl, 0x0B
        call puta
        mov si, msg_banner
        mov bl, 0x0F
        call puta
        mov si, msg_logo3
        mov bl, 0x0B
        call puta
        mov si, msg_banner2
        call puts
        call frame
        call speed
        call memcount
        mov si, msg_devices
        call puts
        call sd_init
        call drives_init
        call bootwait
        int 0x19

; Say how fast the machine is: turns of a small loop (its code, a memory read, a memory
; write) in two ticks of the timer (110 ms), divided by 8. To compare one build with another.
speed:  push ds
        mov ax, 0x40
        mov ds, ax
        xor cx, cx
        mov ax, [BD_TICKS]
.w:     cmp ax, [BD_TICKS]
        je .w
        mov ax, [BD_TICKS]
        add ax, 2
        xor dx, dx
.l:     add cx, 1
        adc dx, 0
        mov [0xF0], cx
        cmp ax, [BD_TICKS]
        jne .l
        pop ds
        mov si, msg_speed
        call puts
        mov ax, cx                  ; shown: turns / 8
        mov cx, 3
.s:     shr dx, 1
        rcr ax, 1
        loop .s
        call putdec
        mov si, msg_crlf
        jmp puts

; AX in decimal, at the cursor
putdec: xor cx, cx
        mov bx, 10
.d:     xor dx, dx
        div bx
        push dx
        inc cx
        or ax, ax
        jnz .d
.p:     pop ax
        add al, '0'
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        loop .p
        ret

; Before the boot: the date and time in the last row of the frame, and three seconds in which
; the screen can be read. A key ends the wait; T sets the clock first. A floppy image boots
; at once.
bootwait:
        push ds
        mov ah, 0x03
        xor bh, bh
        int 0x10
        mov bp, dx                  ; the row of the clock
        mov si, msg_clock
        call puts
        call putclock
        jnc .known
        mov si, msg_clock_no
        call puts
.known: mov si, msg_crlf            ; out of the frame
        call puts
        mov si, msg_crlf
        call puts
        mov ax, EBDA_SEG
        mov ds, ax
        cmp byte [E_FLOPPY+DRV.present], 0
        jne .out
        mov ax, 0x40
        mov ds, ax
        mov si, msg_bootin
        call puts
        mov cl, '3'
.count: mov al, cl
        call putch
        mov al, ' '
        call putch
        mov ch, 18                  ; a second, in ticks; the count itself starts again at midnight
        mov di, [BD_TICKS]
.wait:  mov ah, 0x01
        int 0x16
        jnz .key
        cmp di, [BD_TICKS]
        je .wait
        mov di, [BD_TICKS]
        dec ch
        jnz .wait
        dec cl
        cmp cl, '0'
        jne .count
        jmp .nl
.key:   xor ah, ah
        int 0x16
        or al, 0x20
        cmp al, 't'
        jne .nl
        call setclock
        mov ah, 0x03                ; and the row in the frame says the new one
        xor bh, bh
        int 0x10
        push dx
        mov dx, bp
        mov dl, 14
        mov ah, 0x02
        int 0x10
        call putclock
        pop dx
        mov ah, 0x02
        xor bh, bh
        int 0x10
.nl:    mov si, msg_crlf
        call puts
.out:   mov si, msg_crlf
        call puts
        pop ds
        ret

; The frame around what the machine has: BOX_ROWS empty rows between two lines, in cyan; then
; the cursor goes back to the first of them. Each row's text starts with the frame's own bar.
BOX_W           equ 72
BOX_ROWS        equ 6
frame:  mov bl, 0x03
        mov ax, 0xBBC9
        call .line
        mov cx, BOX_ROWS
.rows:  push cx
        mov al, 0xBA
        call putca
        mov ah, 0x03
        xor bh, bh
        int 0x10
        mov dl, BOX_W - 1
        mov ah, 0x02
        int 0x10
        mov bl, 0x03
        mov al, 0xBA
        call putca
        mov al, 13
        call putch
        mov al, 10
        call putch
        pop cx
        loop .rows
        mov ax, 0xBCC8
        call .line
        mov ah, 0x03
        xor bh, bh
        int 0x10
        sub dh, BOX_ROWS + 1
        xor dl, dl
        mov ah, 0x02
        int 0x10
        ret
.line:  push ax                     ; AL the left corner, AH the right one
        call putca
        mov cx, BOX_W - 2
.h:     mov al, 0xCD
        call putca
        loop .h
        pop ax
        mov al, ah
        call putca
        mov al, 13
        call putch
        mov al, 10
        jmp putch

putca:  push bx                     ; AL at the cursor, in the colours of BL
        push cx
        xor bh, bh
        mov cx, 1
        mov ah, 0x09
        int 0x10
        mov ah, 0x0E
        int 0x10
        pop cx
        pop bx
        ret

putch:  push bx                     ; AL at the cursor
        mov ah, 0x0E
        mov bx, 7
        int 0x10
        pop bx
        ret
putbcd: push ax                     ; AL, two digits
        shr al, 4
        add al, '0'
        call putch
        pop ax
        and al, 0x0F
        add al, '0'
        jmp putch

; the date and the time as the BIOS has them; carry if nobody has set them, or to before 2000
putclock:
        mov ah, 0x04
        int 0x1A
        jc .no
        cmp ch, 0x20                ; 1980 is the date DOS makes up when it finds none
        jb .no
        mov al, ch
        call putbcd
        mov al, cl
        call putbcd
        mov al, '-'
        call putch
        mov al, dh
        call putbcd
        mov al, '-'
        call putch
        mov al, dl
        call putbcd
        mov al, ' '
        call putch
        mov ah, 0x02
        int 0x1A
        jc .no
        mov al, ch
        call putbcd
        mov al, ':'
        call putch
        mov al, cl
        call putbcd
        clc
        ret
.no:    stc
        ret

; ask for the date and the time; Enter or Esc leaves one as it is
setclock:
        mov si, msg_crlf
        call puts
.date:  mov si, msg_date
        mov bx, 0x0850              ; 8 digits, a dash after the 4th and the 6th
        mov di, '-'
        call getfield
        jc .time
        cmp ah, 0x01
        jb .bad
        cmp ah, 0x12
        ja .bad
        cmp al, 0x01
        jb .bad
        push ax                     ; no more days than the month has (29 in any February)
        mov al, ah
        call bcd2bin
        mov bl, al
        xor bh, bh
        pop ax
        cmp al, [cs:month_days+bx-1]
        ja .bad
        mov cx, dx
        mov dx, ax
        mov ah, 0x05
        int 0x1A
.time:  mov si, msg_crlf
        call puts
.hour:  mov si, msg_time
        mov bx, 0x0404              ; 4 digits, a colon after the 2nd
        mov di, ':'
        call getfield
        jc .done
        cmp ah, 0x23
        ja .bad2
        cmp al, 0x59
        ja .bad2
        mov cx, ax
        xor dx, dx
        mov ah, 0x03
        int 0x1A
.done:  ret
.bad:   mov si, msg_clear
        call puts
        jmp .date
.bad2:  mov si, msg_clear
        call puts
        jmp .hour

; Digits from the keyboard, in BCD in DX:AX. CS:SI what to ask, BH how many digits, BL bit n:
; after n digits comes the character in DI. Backspace starts again; carry: Enter or Esc.
getfield:
.again: push si
        push bx
        call puts
        pop bx
        pop si
        xor ax, ax
        xor dx, dx
        xor cl, cl
.key:   push ax
        xor ah, ah
        int 0x16
        mov ch, al
        pop ax
        cmp ch, 27
        je .cancel
        cmp ch, 13
        je .cancel
        cmp ch, 8
        je .redo
        cmp ch, '0'
        jb .key
        cmp ch, '9'
        ja .key
        push ax
        mov al, ch
        call putch
        pop ax
        push cx
        mov cx, 4
.sh:    shl ax, 1
        rcl dx, 1
        loop .sh
        pop cx
        and ch, 0x0F
        or al, ch
        inc cl
        cmp cl, bh
        je .ok
        mov ch, 1
        shl ch, cl
        test ch, bl
        jz .key
        push ax
        mov ax, di
        call putch
        pop ax
        jmp .key
.redo:  push si
        push bx
        mov si, msg_clear
        call puts
        pop bx
        pop si
        jmp .again
.ok:    clc
        ret
.cancel:
        stc
        ret

; The memory, counted up on the screen as a PC does: the 640 KB, then each 256 KB up to the
; top, a megabyte for each tick of the timer (0.4 s in all). Nothing is tested, so no "OK".
memcount:
        push ds
        mov ax, 0x40
        mov ds, ax
        mov si, msg_mem
        call puts
        mov ah, 0x03
        xor bh, bh
        int 0x10
        mov di, dx                  ; where the number goes
        mov ax, 640
.step:  push ax
        mov ah, 0x02
        xor bh, bh
        mov dx, di
        int 0x10
        pop ax
        push ax
        call putdec
        mov ax, 0x0E00 + 'K'
        mov bx, 7
        int 0x10
        pop ax
        cmp ax, MEM_KB
        jae .done
        cmp ax, 640
        jne .next
        mov ax, 1024 - 256
.next:  add ax, 256
        test ax, 0x03FF
        jnz .step
        mov bx, [BD_TICKS]
.wait:  cmp bx, [BD_TICKS]
        je .wait
        jmp .step
.done:  pop ds
        mov si, msg_crlf
        jmp puts

; ───────────────────────────── boot ─────────────────────────────
int19:  sti
        xor ax, ax
        mov ds, ax
        mov es, ax
        xor dx, dx                  ; the floppy first
        call .try
        mov dl, 0x80
        call .try
        int 0x18
.try:   mov ax, 0x0201
        mov bx, 0x7C00
        mov cx, 0x0001
        mov dh, 0
        push dx
        int 0x13
        pop dx
        jc .no
        cmp word [0x7DFE], 0xAA55
        jne .no
        mov si, msg_boot_a
        or dl, dl
        jz .go
        mov si, msg_boot_c
.go:    call puts
        jmp 0x0000:0x7C00
.no:    ret

int18:  mov si, msg_noboot
        call puts
        xor ax, ax
        int 0x16
        int 0x19

; ───────────────────────────── small things ─────────────────────────────
puta:   cs lodsb                    ; CS:SI, zero terminated, in the colours of BL
        or al, al
        jz .done
        cmp al, 0x20
        jb .tty
        mov ah, 0x09
        xor bh, bh
        mov cx, 1
        int 0x10
.tty:   mov ah, 0x0E
        int 0x10
        jmp puta
.done:  ret

puts:   cs lodsb                    ; CS:SI, zero terminated
        or al, al
        jz .done
        mov ah, 0x0E
        mov bx, 0x0007
        int 0x10
        jmp puts
.done:  ret

int_hw_dummy:                       ; an interrupt nobody handles: acknowledge it
        push ax
        mov al, 0x20
        out 0x20, al
        pop ax
int_dummy:
        iret

int06:  push bp                     ; invalid opcode: say where and stop
        mov bp, sp
        mov al, '#'
        out 0xE9, al
        mov al, 'U'
        out 0xE9, al
        mov ax, [bp+4]
        call dbg_hex
        mov ax, [bp+2]
        call dbg_hex
.stop:  hlt
        jmp .stop
dbg_hex:
        mov cx, 4
.d:     rol ax, 4
        push ax
        and al, 0x0F
        add al, '0'
        cmp al, '9'
        jbe .p
        add al, 7
.p:     out 0xE9, al
        pop ax
        loop .d
        mov al, ' '
        out 0xE9, al
        ret

int11:  push ds
        mov ax, 0x40
        mov ds, ax
        mov ax, [BD_EQUIP]
        pop ds
        iret
int12:  push ds
        mov ax, 0x40
        mov ds, ax
        mov ax, [BD_MEMSIZE]
        pop ds
        iret
int14:  mov ah, 0x80                ; no serial ports
        iret
int17:  mov ah, 0x01                ; no printer
        iret

; ───────────────────────────── INT 08h: timer tick ─────────────────────────────
int08:  push ax
        push ds
        mov ax, 0x40
        mov ds, ax
        add word [BD_TICKS], 1
        adc word [BD_TICKS+2], 0
        cmp word [BD_TICKS+2], 0x18
        jne .n
        cmp word [BD_TICKS], 0xB0
        jne .n
        mov word [BD_TICKS], 0
        mov word [BD_TICKS+2], 0
        mov byte [BD_MIDNIGHT], 1
        call clock_nextday
.n:     dec byte [BD_MOTOR]         ; as on an AT, also from 0: programs wait for it to change
        int 0x1C
        mov al, 0x20
        out 0x20, al
        pop ds
        pop ax
        iret

; ───────────────────────────── INT 1Ah: time ─────────────────────────────
int1a:  sti
        push ds
        push ax
        mov ax, 0x40
        mov ds, ax
        pop ax
        or ah, ah
        jz .get
        cmp ah, 1
        je .set
        cmp ah, 2
        je clock_rtime
        cmp ah, 3
        je clock_stime
        cmp ah, 4
        je clock_rdate
        cmp ah, 5
        je clock_sdate
.none:
        pop ds
        stc                         ; no real-time clock, or nobody has set it
        retf 2
.get:   cli
        mov cx, [BD_TICKS+2]
        mov dx, [BD_TICKS]
        mov al, [BD_MIDNIGHT]
        mov byte [BD_MIDNIGHT], 0
        sti
        pop ds
        iret
.set:   cli
        mov [BD_TICKS+2], cx
        mov [BD_TICKS], dx
        mov byte [BD_MIDNIGHT], 0
        sti
        pop ds
        iret

; The clock. There is no clock chip: the time of day is the tick count, the date is kept in
; the EBDA and moved on at midnight. Both live through a reset, not through power off; the
; other computer sets them (pc286ctl.py clock), or DOS' DATE and TIME do.
; All four are entered with DS = 40h and the caller's DS on the stack.
clock_valid:                        ; DS = EBDA; zero flag set if the date is known
        push ax
        mov ax, EBDA_SEG
        mov ds, ax
        pop ax
        cmp word [E_CLOCK], CLOCK_SIG
        ret
bin2bcd:                            ; AL < 100
        aam
        shl ah, 4
        or al, ah
        ret
bcd2bin:
        mov ah, al
        shr ah, 4
        and al, 0x0F
        aad
        ret

clock_rtime:                        ; CH hours, CL minutes, DH seconds, in BCD
        push bx
        cli
        mov ax, [BD_TICKS]
        mov dx, [BD_TICKS+2]
        sti
        call clock_valid
        pop bx
        jne int1a.none
        push bx
        xor ch, ch                  ; an hour is 65543 ticks
.h:     sub ax, 7
        sbb dx, 1
        jc .hd
        inc ch
        jmp .h
.hd:    add ax, 7
        adc dx, 1
        mov bx, 1092                ; a minute
        div bx
        mov cl, al
        mov ax, dx                  ; 18.2 a second
        mov bx, 10
        mul bx
        mov bx, 182
        div bx
        cmp al, 59
        jbe .s
        mov al, 59
.s:     mov dh, al
        cmp cl, 59
        jbe .m
        mov cl, 59
        mov dh, 59
.m:     cmp ch, 23
        jbe .ok
        mov cx, 23 * 256 + 59
        mov dh, 59
.ok:    mov al, dh
        call bin2bcd
        mov dh, al
        mov al, cl
        call bin2bcd
        mov cl, al
        mov al, ch
        call bin2bcd
        mov ch, al
        xor dl, dl
        pop bx
clock_ok:
        pop ds
        xor ah, ah
        clc
        retf 2

clock_stime:
        push bx
        push si
        push di
        push dx
        mov al, ch
        call bcd2bin
        xor ah, ah
        mov si, ax                  ; hours * 65536
        mov bl, 7
        mul bl
        mov di, ax                  ; + hours * 7
        mov al, cl
        call bcd2bin
        xor ah, ah
        mov bx, 1092
        mul bx
        add di, ax
        adc si, 0
        pop dx
        push dx
        mov al, dh
        call bcd2bin
        mov bl, al
        mov ah, 18
        mul ah
        add di, ax
        adc si, 0
        mov al, bl
        xor ah, ah
        mov bl, 5
        div bl
        xor ah, ah
        add di, ax
        adc si, 0
        cli
        mov [BD_TICKS], di
        mov [BD_TICKS+2], si
        mov byte [BD_MIDNIGHT], 0
        sti
        pop dx
        pop di
        pop si
        pop bx
        jmp clock_ok

clock_rdate:                        ; CH century, CL year, DH month, DL day, in BCD
        call clock_valid
        jne int1a.none
        push bx
        mov ax, [E_YEAR]
        mov bl, 100
        div bl
        mov bl, ah
        call bin2bcd
        mov ch, al
        mov al, bl
        call bin2bcd
        mov cl, al
        mov al, [E_MONTH]
        call bin2bcd
        mov dh, al
        mov al, [E_DAY]
        call bin2bcd
        mov dl, al
        pop bx
        jmp clock_ok

clock_sdate:
        call clock_valid
        push bx
        mov al, ch
        call bcd2bin
        mov bl, 100
        mul bl
        mov bx, ax
        mov al, cl
        call bcd2bin
        xor ah, ah
        add ax, bx
        mov [E_YEAR], ax
        mov al, dh
        call bcd2bin
        mov [E_MONTH], al
        mov al, dl
        call bcd2bin
        mov [E_DAY], al
        mov word [E_CLOCK], CLOCK_SIG
        pop bx
        jmp clock_ok

clock_nextday:                      ; midnight
        push ds
        push ax
        push bx
        call clock_valid
        jne .x
        inc byte [E_DAY]
        mov bl, [E_MONTH]
        xor bh, bh
        mov al, [cs:clock_days+bx-1]
        cmp bl, 2
        jne .c
        test byte [E_YEAR], 3
        jnz .c
        inc al                      ; a leap year (right until 2100)
.c:     cmp [E_DAY], al
        jbe .x
        mov byte [E_DAY], 1
        inc byte [E_MONTH]
        cmp byte [E_MONTH], 12
        jbe .x
        mov byte [E_MONTH], 1
        inc word [E_YEAR]
.x:     pop bx
        pop ax
        pop ds
        ret
clock_days:     db 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31

clock_init:                         ; after a reset: the time of day goes on from where it was
        push ds
        call clock_valid
        jne .no
        mov al, [E_MONTH]           ; and memory that is not ours does not pass for a date
        dec al
        cmp al, 12
        jae .bad
        mov cx, [E_TICKS+2]
        mov dx, [E_TICKS]
        cmp cx, 0x18
        jae .no
        mov ax, 0x40
        mov ds, ax
        mov [BD_TICKS], dx
        mov [BD_TICKS+2], cx
        jmp .no
.bad:   mov word [E_CLOCK], 0
.no:    pop ds
        ret

; ───────────────────────────── INT 15h: system ─────────────────────────────
int15:  sti
        cmp ah, 0x4F                ; keyboard intercept: carry on with the key
        je .cy
        cmp ax, 0xC2FF              ; ours: put the mouse driver's vectors back (DOS takes them)
        je .mouse
        cmp ah, 0xC2
        jne .nps
        jmp int15_ps2
.nps:
        cmp ah, 0x88
        je .ext
        cmp ah, 0x87
        je int15_move
        cmp ah, 0x90
        je .ok
        cmp ah, 0x91
        je .ok
        cmp ah, 0x86
        je .wait
        cmp ah, 0x24
        je .a20
        cmp ah, 0xC1
        je .ebda
        cmp ah, 0xC0
        je .conf
        mov ah, 0x86                ; not supported
.cy:    stc
        retf 2
.ext:   mov ax, 6848                ; extended memory: 8 MB less the first, less the card's (top 320 KB)
.okax:  clc
        retf 2
.ok:    xor ah, ah
        clc
        retf 2
.mouse: push ds
        push ax
        xor ax, ax
        mov ds, ax
        cli
        mov word [0x33*4], int33
        mov [0x33*4+2], cs
        mov word [0x74*4], int74
        mov [0x74*4+2], cs
        in al, 0xA1                 ; IRQ 12 open
        and al, 0xEF
        out 0xA1, al
        in al, 0x21                 ; and the second interrupt controller's line
        and al, 0xFB
        out 0x21, al
        sti
        pop ax
        pop ds
        jmp .ok
.ebda:  mov ax, EBDA_SEG
        mov es, ax
        jmp .ok
.conf:  push cs                     ; what machine this is: ES:BX = the table below
        pop es
        mov bx, .ctab
        jmp .ok
.ctab:  dw 8                        ; an AT (model FC, submodel 1) with a second interrupt controller,
        db 0xFC, 0x01, 0x00, 0x54   ; the keyboard intercept and an extended BIOS data area
        db 0, 0, 0, 0
.wait:  push cx                     ; CX:DX microseconds, to the nearest timer tick (55 ms)
        push dx
        push ds
        mov ax, 0x40
        mov ds, ax
        mov ax, cx                  ; ticks = CX * 1.19 + 1
        shr cx, 2
        add ax, cx
        inc ax
        add ax, [BD_TICKS]
.w:     hlt
        cmp ax, [BD_TICKS]
        jne .w
        pop ds
        pop dx
        pop cx
        jmp .ok
.a20:   cmp al, 1
        ja .a20q
        push ax
        shl al, 1
        out 0x92, al
        pop ax
        jmp .ok
.a20q:  cmp al, 2
        jne .a20s
        in al, 0x92
        shr al, 1
        and al, 1
        jmp .ok
.a20s:  mov bx, 3                   ; AL=3: both methods work
        jmp .ok

; AH = 87h: copy CX words between any two places of memory. ES:SI = a table with the
; source address at +12h (24 bits) and the destination at +1Ah. No protected mode: the two
; places are shown in the window at D0000 (source in its first half, destination in the
; second), 16 KB at a time. The window is left as it was.
int15_move:
        cli
        cld
        pusha
        push ds
        push es
        mov bp, sp
        xor bx, bx
.sv:    mov al, bl
        out 0xEC, al
        in al, 0xEE
        mov ah, al
        in al, 0xED
        push ax                     ; bp-2..-8: the window
        inc bx
        cmp bx, 4
        jb .sv
        push word [es:si+0x12]      ; bp-10, -12: source
        mov al, [es:si+0x14]
        xor ah, ah
        push ax
        push word [es:si+0x1A]      ; bp-14, -16: destination
        mov al, [es:si+0x1C]
        push ax
        push cx                     ; bp-18: words left
        mov ax, 0xD000
        mov ds, ax
        mov es, ax
.chunk: cmp word [bp-18], 0
        je .done
        mov ax, [bp-10]
        mov dx, [bp-12]
        xor bl, bl
        call .map2
        mov si, ax
        mov ax, [bp-14]
        mov dx, [bp-16]
        mov bl, 2
        call .map2
        mov di, ax
        or di, 0x8000
        mov cx, [bp-18]
        cmp cx, 0x2000
        jbe .n
        mov cx, 0x2000
.n:     sub [bp-18], cx
        mov ax, cx
        shl ax, 1
        add [bp-10], ax
        adc word [bp-12], 0
        add [bp-14], ax
        adc word [bp-16], 0
        rep movsw
        jmp .chunk
.done:  add sp, 10
        mov bx, 3
.rs:    mov al, bl
        out 0xEC, al
        pop ax
        out 0xED, al
        mov al, ah
        out 0xEE, al
        dec bx
        jns .rs
        pop es
        pop ds
        popa
        sti
        xor ah, ah
        retf 2
; show the 16 KB page of address DX:AX and the next one in quarters BL and BL+1 of the
; window; AX = where the address is in the first
.map2:  push cx
        mov cx, ax
        and cx, 0x3FFF
        shl ax, 1
        rcl dx, 1
        shl ax, 1
        rcl dx, 1
        call .map1
        inc bl
        inc dx
        call .map1
        mov ax, cx
        pop cx
        ret
.map1:  mov al, bl
        out 0xEC, al
        mov al, dl
        out 0xED, al
        mov al, dh
        and al, 1
        or al, 0x80
        out 0xEE, al
        ret

%include "bios/video.asm"
%include "bios/mouse.asm"
%include "bios/keyboard.asm"
%include "bios/disk.asm"

; ───────────────────────────── tables ─────────────────────────────
vector_table:                       ; vector, handler
%macro VEC 2
        db %1
        dw %2
%endmacro
        VEC 0x06, int06
        VEC 0x08, int08
        VEC 0x09, int09
        VEC 0x0A, int_hw_dummy
        VEC 0x0B, int_hw_dummy
        VEC 0x0C, int_hw_dummy
        VEC 0x0D, int_hw_dummy
        VEC 0x0E, int_hw_dummy
        VEC 0x0F, int_hw_dummy
        VEC 0x10, int10
        VEC 0x11, int11
        VEC 0x12, int12
        VEC 0x13, int13
        VEC 0x14, int14
        VEC 0x15, int15
        VEC 0x16, int16
        VEC 0x17, int17
        VEC 0x18, int18
        VEC 0x19, int19
        VEC 0x1A, int1a
        VEC 0x1D, video_parms
        VEC 0x33, int33
        VEC 0x74, int74
        VEC 0x1F, font8x8+1024
        VEC 0x43, font8x8
        VEC 0x1E, diskette_parms
        db 0

video_parms:    times 16 db 0
diskette_parms: db 0xDF, 0x02, 0x25, 0x02, 0x12, 0x1B, 0xFF, 0x6C, 0xF6, 0x0F, 0x08

msg_logo:       db " ", 0xDC, 0xDC, 0xDC, 0xDC, "  ", 0xDC, 0xDC, 0xDC, 0xDC, "  ", 0xDC, 0xDC, 0xDC, 0xDC, 13, 10
                db " ", 0xDC, 0xDC, 0xDC, 0xDB, "  ", 0xDB, 0xDC, 0xDC, 0xDB, "  ", 0xDB, 0xDC, 0xDC, 0xDC, "   ", 0
msg_banner:     db "286 on Tang Nano 20K BIOS v1.1", 13, 10, 0
msg_logo3:      db " ", 0xDB, 0xDC, 0xDC, 0xDC, "  ", 0xDB, 0xDC, 0xDC, 0xDB, "  ", 0xDB, 0xDC, 0xDC, 0xDB, "   ", 0
msg_banner2:    db "SPK286 processor core in a Gowin GW2AR-18", 13, 10, 13, 10, 0
msg_speed:      db 0xBA, " Processor : 80286 at 25 MHz, speed ", 0
msg_mem:        db 0xBA, " Memory    : ", 0
msg_devices:    db 0xBA, " Devices   : VGA, PS/2 keyboard and mouse, Sound Blaster, AdLib", 13, 10, 0
month_days:     db 0x31, 0x29, 0x31, 0x30, 0x31, 0x30, 0x31, 0x31, 0x30, 0x31, 0x30, 0x31
msg_clock:      db 0xBA, " Clock     : ", 0
msg_clock_no:   db "not set", 0
msg_bootin:     db 13, 10, "Press T on the keyboard to set the time, or any other key to boot now.", 13, 10
                db "Booting in ", 0
msg_date:       db "Date (year month day): ", 0
msg_time:       db "Time (hour minute)   : ", 0
msg_clear:      db 13, "                                        ", 13, 0
msg_crlf:       db 13, 10, 0
msg_boot_a:     db "Booting from A:", 13, 10, 0
msg_boot_c:     db "Booting from C:", 13, 10, 0
msg_noboot:     db "No boot disk. Insert a card and press a key.", 13, 10, 0

; ───────────────────────────── fixed places ─────────────────────────────
        times 0xFA6E-0xC000-($-$$) db 0xFF
        incbin "fonts/vga8x8.bin", 0, 1024      ; FFA6E: characters 0-127, 8x8, where programs look for them
        times 0xFFF0-0xC000-($-$$) db 0xFF
        jmp 0xF000:post             ; FFFF0: reset
        db "12/29/26"               ; FFFF5: date
        db 0xFF
        db 0xFC                     ; FFFFE: model (AT)
        db 0x00
