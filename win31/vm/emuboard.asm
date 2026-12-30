; EMUBOARD.COM - QEMU's VGA takes the place of the board's SVGA: its memory at 700000h, the picture at 7B0000h
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
        cpu 386
        org 100h
        jmp init
old     dd 0
new:    cmp ax,4F02h
        jne .out
        cmp bx,101h
        jne .out
        pushf
        call far [cs:old]
        push ax
        push dx
        mov dx,1CEh
        mov ax,6
        out dx,ax
        inc dx
        mov ax,640
        out dx,ax
        dec dx
        mov ax,8
        out dx,ax
        inc dx
        mov ax,256
        out dx,ax
        dec dx
        mov ax,9
        out dx,ax
        inc dx
        mov ax,1126
        out dx,ax
        pop dx
        pop ax
        iret
.out:   jmp far [cs:old]
init:   mov si,0                        ; device number
.dev:   mov eax,esi
        shl eax,11
        or eax,80000000h
        mov edi,eax
        mov dx,0CF8h
        mov al,8
        out dx,eax
        mov dx,0CFCh
        in eax,dx
        shr eax,16
        cmp ax,0300h
        je .found
        inc si
        cmp si,32
        jb .dev
        mov dx,m_no
        jmp short .say
.found: mov eax,edi
        mov al,10h
        mov dx,0CF8h
        out dx,eax
        mov dx,0CFCh
        mov eax,700000h
        out dx,eax
; the board's name into the BIOS: its RAM is made writable for that (i440FX register 59h)
        mov eax,80000058h
        mov dx,0CF8h
        out dx,eax
        mov dx,0CFDh
        in al,dx
        push ax
        or al,30h
        out dx,al
        push es
        mov ax,0F000h
        mov es,ax
        xor di,di
.look:  push di                         ; 40 bytes of zeros
        mov cx,20
        xor ax,ax
        repe scasw
        pop di
        je .here
        add di,16
        jnc .look
.here:  add di,8
        mov si,m_name
        mov cx,24
        rep movsb
        pop es
        pop ax
        out dx,al
        mov ax,3510h
        int 21h
        mov [old],bx
        mov [old+2],es
        mov dx,new
        mov ax,2510h
        int 21h
        mov dx,m_ok
        mov ah,9
        int 21h
        mov dx,init
        int 27h
.say:   mov ah,9
        int 21h
        int 20h
m_ok    db 'video memory at 700000h',13,10,'$'
m_name  db '286 on Tang Nano 20K BIOS'
m_no    db 'no VGA found',13,10,'$'
