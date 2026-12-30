; SETDRV.COM - put another display driver in Windows' SYSTEM.INI
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
;   SETDRV C:\WINDOWS\SYSTEM.INI 286svga.drv
;
; Changes the value of display.drv= in the section [boot], nothing else.
; Errorlevel 1, and the file as it was, if there is no such line.
;   nasm -f bin setdrv.asm -o SETDRV.COM
        cpu 8086
        org 100h
MAXSIZE equ 50000

start:  cld
        mov sp,stack_top
        mov si,81h
        call word_arg                   ; the file
        jc usage
        mov [file],bx
        call word_arg                   ; the driver
        jc usage
        mov [driver],bx
        mov [driver_len],cx
        mov ax,3D00h
        mov dx,[file]
        int 21h
        jc no_file
        mov bx,ax
        mov ah,3Fh
        mov cx,MAXSIZE+1
        mov dx,buffer
        int 21h
        jc no_file
        mov bp,ax                       ; its size
        mov ah,3Eh
        int 21h
        cmp bp,MAXSIZE
        ja no_file
        add bp,buffer                   ; BP = its end
        mov di,bp
        mov byte [di],0

; ---- line by line: DL = 1 in [boot]
        mov si,buffer
        xor dl,dl
line:   cmp si,bp
        jae no_line
        cmp byte [si],'['
        jne not_section
        mov dl,1
        mov di,s_boot
        call same
        je next
        xor dl,dl
        jmp short next
not_section:
        or dl,dl
        jz next
        mov di,s_display
        call same
        je found
next:   lodsb
        cmp si,bp
        jae no_line
        cmp al,10
        jne next
        jmp short line

; ---- found: SI = after the "=".  Write what is before, the name, what is after
found:  mov di,si
.end:   cmp di,bp
        jae .got
        cmp byte [di],13
        je .got
        cmp byte [di],10
        je .got
        inc di
        jmp short .end
.got:   mov [after],di
        mov ah,3Ch
        xor cx,cx
        mov dx,[file]
        int 21h
        jc bad_write
        mov bx,ax
        mov dx,buffer
        mov cx,si
        sub cx,dx
        call write
        mov dx,[driver]
        mov cx,[driver_len]
        call write
        mov dx,[after]
        mov cx,bp
        sub cx,dx
        call write
        mov ah,3Eh
        int 21h
        jc bad_write
        mov ax,4C00h
        int 21h

write:  jcxz .ret
        mov ah,40h
        int 21h
        jc bad_write
        cmp ax,cx
        jne bad_write
.ret:   ret

; ---- ZF if the text at SI starts with the one at DI (small letters); SI = after it then
same:   push si
.next:  mov ah,[di]
        inc di
        or ah,ah
        jz .yes
        lodsb
        cmp al,'A'
        jb .cmp
        cmp al,'Z'
        ja .cmp
        or al,20h
.cmp:   cmp al,ah
        je .next
        pop si
        ret                             ; ZF clear
.yes:   add sp,2
        cmp al,al
        ret

; ---- a word of the command line: BX -> it, with a 0 after it, CX = length; carry: none
word_arg:
        lodsb
        cmp al,' '
        je word_arg
        cmp al,9
        je word_arg
        cmp al,13
        je .none
        lea bx,[si-1]
.more:  lodsb
        cmp al,' '
        ja .more
        dec si
        mov cx,si
        sub cx,bx
        cmp al,13
        mov byte [si],0
        je .last
        inc si
        clc
        ret
.last:  mov byte [si+1],13              ; the next call finds the end
        inc si
        clc
        ret
.none:  stc
        ret

usage:  mov dx,m_usage
        jmp short fail
no_file: mov dx,m_file
        jmp short fail
no_line: mov dx,m_line
        jmp short fail
bad_write: mov dx,m_write
fail:   mov ah,9
        int 21h
        mov ax,4C01h
        int 21h

s_boot  db '[boot]',0
s_display db 'display.drv=',0
m_usage db 'SETDRV C:\WINDOWS\SYSTEM.INI DRIVER.DRV',13,10,'$'
m_file  db 'SETDRV: cannot read the file',13,10,'$'
m_line  db 'SETDRV: no display.drv= in [boot]; nothing changed',13,10,'$'
m_write db 'SETDRV: cannot write the file: is the disk full?',13,10,'$'

section .bss
file    resw 1
driver  resw 1
driver_len resw 1
after   resw 1
        resb 256
stack_top:
buffer  resb MAXSIZE+2
