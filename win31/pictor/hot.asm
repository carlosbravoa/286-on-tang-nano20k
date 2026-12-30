; hot.asm - the loops of Pictor where the time goes, for a 286
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
; Each does exactly what hotc.c does; test/test16.py compares them.  SS is DGROUP all the time: what is near is reached
; through SS or BP, and DS and ES are free.  _mul is a table of 64 KB that begins at offset 0: with a in BH and b in BL,
; [bx] is a * b / 255.

        .286
        .model medium

        extrn   _mul:dword, _dith:dword

        .data?
last    dw      ?
red     dw      ?
blue    dw      ?
row     db      128 dup (?)

        .code
        assume  ds:nothing, es:nothing, ss:DGROUP

enter_  macro
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        endm
leave_  macro
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
        endm

; ---- void h_over(u8 *dst, u8 far *src, u16 n): 4 bytes over 3
; Most points cover all or nothing: for those ES is DGROUP, for the others it is the table.
        public  _h_over
_h_over proc    far
        enter_
        mov     cx,[bp+12]
        lds     si,[bp+8]
        mov     di,[bp+6]
        mov     dx,word ptr ss:_mul+2
ov0:    mov     ax,ss
        mov     es,ax
ov1:    mov     al,[si+3]
        cmp     al,255
        jne     ov2
        movsw
        movsb
        inc     si
        loop    ov1
        jmp     short ov9
ov2:    or      al,al
        jnz     ov3
        add     si,4
        add     di,3
        loop    ov1
        jmp     short ov9
ov3:    mov     es,dx
        mov     bp,di
ov4:    mov     bh,al
        not     bh
        mov     bl,[bp]
        mov     al,es:[bx]
        add     al,[si]
        mov     [bp],al
        mov     bl,[bp+1]
        mov     al,es:[bx]
        add     al,[si+1]
        mov     [bp+1],al
        mov     bl,[bp+2]
        mov     al,es:[bx]
        add     al,[si+2]
        mov     [bp+2],al
        add     si,4
        add     bp,3
        dec     cx
        jz      ov9
        mov     al,[si+3]                       ; what covers in part comes in rows as well
        cmp     al,255
        je      ov5
        or      al,al
        jnz     ov4
ov5:    mov     di,bp
        jmp     ov0
ov9:    leave_
_h_over endp

; ---- void h_over4(u8 far *dst, u8 *src, u16 n): 4 bytes over 4
        public  _h_over4
_h_over4 proc   far
        enter_
        mov     cx,[bp+12]
        les     di,[bp+6]
        mov     bp,[bp+10]
        mov     ds,word ptr ss:_mul+2
of1:    mov     bh,[bp+3]
        or      bh,bh
        jz      of3
        xor     bh,255
        jz      of2
        mov     bl,es:[di]
        mov     al,[bx]
        add     al,[bp]
        stosb
        mov     bl,es:[di]
        mov     al,[bx]
        add     al,[bp+1]
        stosb
        mov     bl,es:[di]
        mov     al,[bx]
        add     al,[bp+2]
        stosb
        mov     bl,es:[di]
        mov     al,[bx]
        add     al,[bp+3]
        stosb
        add     bp,4
        loop    of1
        jmp     short of9
of2:    mov     ax,[bp]
        stosw
        mov     ax,[bp+2]
        stosw
        add     bp,4
        loop    of1
        jmp     short of9
of3:    add     di,4
        add     bp,4
        loop    of1
of9:    leave_
_h_over4 endp

; ---- void h_scale(u8 *dst, u8 far *src, u16 n, u16 by): 4 bytes, all multiplied
        public  _h_scale
_h_scale proc   far
        enter_
        mov     cx,[bp+12]
        mov     bh,[bp+14]
        lds     si,[bp+8]
        mov     bp,[bp+6]
        mov     es,word ptr ss:_mul+2
sc1:    mov     bl,[si]
        mov     al,es:[bx]
        mov     bl,[si+1]
        mov     ah,es:[bx]
        mov     [bp],ax
        mov     bl,[si+2]
        mov     al,es:[bx]
        mov     bl,[si+3]
        mov     ah,es:[bx]
        mov     [bp+2],ax
        add     si,4
        add     bp,4
        loop    sc1
        leave_
_h_scale endp

; ---- u16 h_most(u8 far *mask, u8 *tip, u8 *act, u16 n)
        public  _h_most
_h_most proc    far
        enter_
        mov     cx,[bp+14]
        les     di,[bp+6]
        mov     si,[bp+10]
        mov     bx,[bp+12]
        xor     dx,dx
mo1:    mov     al,ss:[si]
        cmp     al,es:[di]
        ja      mo2
        mov     byte ptr ss:[bx],0
        inc     si
        inc     di
        inc     bx
        loop    mo1
        jmp     short mo9
mo2:    stosb
        mov     ss:[bx],al
        inc     dx
        inc     si
        inc     bx
        loop    mo1
mo9:    mov     ax,dx
        leave_
_h_most endp

; ---- void h_by(u8 *act, u8 far *m, u16 n): act times m
        public  _h_by
_h_by   proc    far
        enter_
        mov     cx,[bp+12]
        lds     si,[bp+8]
        mov     bp,[bp+6]
        mov     es,word ptr ss:_mul+2
by1:    lodsb
        mov     bh,al
        mov     bl,[bp]
        mov     al,es:[bx]
        mov     [bp],al
        inc     bp
        loop    by1
        leave_
_h_by   endp

; ---- void h_paint(u8 far *dst, u8 *was, u8 *act, u16 n, const u8 *rgb): the colour over was, as much as act says
        public  _h_paint
_h_paint proc   far
        enter_
        mov     cx,[bp+14]
        mov     di,[bp+16]                      ; the colour itself: all of it covers
        mov     ax,ss:[di]
        mov     word ptr ss:red,ax
        mov     al,ss:[di+2]
        mov     ah,255
        mov     word ptr ss:blue,ax
        mov     word ptr ss:last,di
        mov     dl,255                          ; for which cover red to blue are
        les     di,[bp+6]
        mov     si,[bp+12]
        mov     bp,[bp+10]
        mov     ds,word ptr ss:_mul+2
        jmp     short pa1
pa0:    add     di,4
        add     bp,4
        loop    pa1
        jmp     short pa7
pa4:    mov     ax,word ptr ss:red
        stosw
        mov     al,byte ptr ss:blue
        mov     ah,dl
        stosw
        add     bp,4
        loop    pa1
        jmp     short pa7
pa7:    jmp     pa9
pa1:    mov     bh,ss:[si]
        inc     si
        or      bh,bh
        jz      pa0
        cmp     bh,dl
        jne     pa5
pa2:    xor     bh,255
        jz      pa4
        mov     bl,[bp]
        mov     al,[bx]
        mov     bl,[bp+1]
        mov     ah,[bx]
        add     al,byte ptr ss:red
        add     ah,byte ptr ss:red+1
        stosw
        mov     bl,[bp+2]
        mov     al,[bx]
        mov     bl,[bp+3]
        mov     ah,[bx]
        add     al,byte ptr ss:blue
        add     ah,dl
        stosw
        add     bp,4
        dec     cx
        jz      pa8
        jmp     pa1
pa8:    jmp     short pa9
pa5:    mov     dl,bh                           ; the colour, as much as this
        push    di
        mov     di,word ptr ss:last
        mov     bl,ss:[di]
        mov     al,[bx]
        mov     bl,ss:[di+1]
        mov     ah,[bx]
        mov     word ptr ss:red,ax
        mov     bl,ss:[di+2]
        mov     al,[bx]
        mov     byte ptr ss:blue,al
        pop     di
        jmp     pa2
pa9:    leave_
_h_paint endp

; ---- void h_like(u8 *rgb, u8 far *out, u16 n, const u8 *seed, u16 tol)
        public  _h_like
differ  macro   i
        local   up
        mov     al,ss:[si+i]
        sub     al,ss:[bx+i]
        jnc     up
        neg     al
up:     cmp     al,ah
        jbe     $+4
        mov     ah,al
        endm
_h_like proc    far
        enter_
        mov     cx,[bp+12]
        les     di,[bp+8]
        mov     si,[bp+6]
        mov     bx,[bp+14]
        mov     dx,[bp+16]
li1:    mov     ax,ss:[si]
        cmp     ax,ss:[bx]
        jne     li2
        mov     al,ss:[si+2]
        cmp     al,ss:[bx+2]
        jne     li2
        mov     al,255
        stosb
        add     si,3
        loop    li1
        jmp     short li9
li2:    xor     ah,ah
        differ  0
        differ  1
        differ  2
        mov     al,255
        cmp     ah,dl
        jbe     li3
        sub     al,ah
li3:    stosb
        add     si,3
        dec     cx
        jnz     li1
li9:    leave_
_h_like endp

; ---- u16 h_run(u8 far *p, u16 v, u16 n), u16 h_back(...): how many are v, from p on, or back
        public  _h_run
_h_run  proc    far
        enter_
        les     di,[bp+6]
        mov     al,[bp+10]
        mov     cx,[bp+12]
        mov     dx,cx
        or      cx,cx                           ; none: ZF, and nothing to look at
        repe    scasb
        je      ru1
        inc     cx
ru1:    mov     ax,dx
        sub     ax,cx
        leave_
_h_run  endp
        public  _h_back
_h_back proc    far
        enter_
        les     di,[bp+6]
        mov     al,[bp+10]
        mov     cx,[bp+12]
        mov     dx,cx
        or      cx,cx
        std
        repe    scasb
        cld
        je      ba1
        inc     cx
ba1:    mov     ax,dx
        sub     ax,cx
        leave_
_h_back endp

; ---- void h_box(u8 far *p, u16 n, u16 step, u16 r, u16 by): the mean of 2r + 1.  Beyond the ends it is as at the ends
; First the points go to the middle of row, with r + 1 before and r after them that repeat the ends.
        public  _h_box
_h_box  proc    far
        enter_
        mov     cx,[bp+10]
        lds     si,[bp+6]
        mov     bx,[bp+12]
        mov     dx,[bp+14]
        mov     ax,ss
        mov     es,ax
        lea     di,row
        push    cx
        mov     al,[si]
        mov     cx,dx
        inc     cx
        rep     stosb
        pop     cx
        push    cx
bo1:    mov     al,[si]
        stosb
        add     si,bx
        loop    bo1
        mov     cx,dx
        rep     stosb
        pop     cx
        mov     ax,dx                           ; the first sum: r + 1 before, and r, and r to round
        lea     si,row
        push    cx
        mov     cx,dx
        shl     cx,1
        inc     cx
        xor     bh,bh
bo2:    mov     bl,ss:[si]
        add     ax,bx
        inc     si
        loop    bo2
        pop     cx
        mov     di,[bp+6]                       ; SI: the one that comes in; the one that goes is 2r + 1 before it
        mov     bx,dx
        shl     bx,1
        inc     bx
        neg     bx
        mov     dx,[bp+12]
        mov     word ptr ss:last,dx
        mov     bp,[bp+16]
        mov     dx,ax
bo3:    mov     al,ss:[si]
        xor     ah,ah
        add     dx,ax
        mov     al,ss:[bx+si]
        sub     dx,ax
        inc     si
        mov     ax,dx
        push    dx
        mul     bp
        mov     [di],dl
        pop     dx
        add     di,word ptr ss:last
        loop    bo3
        leave_
_h_box  endp

; ---- u32 h_crc(u32 c, u8 *p, u16 n, u32 far *t): the check sum of ZIP and PNG
        public  _h_crc
_h_crc  proc    far
        enter_
        mov     ax,[bp+6]
        mov     dx,[bp+8]
        mov     cx,[bp+12]
        les     di,[bp+14]
        mov     si,[bp+10]
        jcxz    cr9
cr1:    mov     bl,al
        xor     bl,ss:[si]
        inc     si
        xor     bh,bh
        shl     bx,2
        mov     al,ah                           ; DX:AX eight bits down
        mov     ah,dl
        mov     dl,dh
        xor     dh,dh
        xor     ax,es:[bx+di]
        xor     dx,es:[bx+di+2]
        loop    cr1
cr9:    leave_
_h_crc  endp

; ---- void h_adler(u16 *a, u8 far *p, u16 n): two sums, modulo 65521
        public  _h_adler
_h_adler proc   far
        enter_
        mov     cx,[bp+12]
        lds     si,[bp+8]
        mov     di,[bp+6]
        mov     bx,ss:[di]
        mov     dx,ss:[di+2]
        xor     ah,ah
        jcxz    ad9
ad1:    lodsb
        add     bx,ax
        jc      ad2
        cmp     bx,65521
        jb      ad3
ad2:    add     bx,15
ad3:    add     dx,bx
        jc      ad4
        cmp     dx,65521
        jb      ad5
ad4:    add     dx,15
ad5:    loop    ad1
ad9:    mov     ss:[di],bx
        mov     ss:[di+2],dx
        leave_
_h_adler endp

; ---- the search of the compressor.  All the blocks begin at offset 0, and that of the bytes goes around
hash_   macro                           ; ds:si: three bytes; di: twice their key.  Spoils ax, bx, cx, dx
        mov     bx,si
        mov     al,[bx]
        xor     ah,ah
        mov     dx,ax
        inc     bx
        mov     cl,[bx]
        xor     ch,ch
        shl     cx,4
        xor     ax,cx
        inc     bx
        mov     ch,[bx]
        xor     cl,cl
        shr     cx,1
        xor     ax,cx
        add     ax,dx
        and     ax,4095
        add     ax,ax
        mov     di,ax
        endm

; ---- u16 h_find(u8 far *b, u16 far *head, u16 far *prev, u16 at, u16 lim, u16 back, u16 *from)
        public  _h_find
_h_find proc    far
        enter_
        mov     si,[bp+18]
        mov     ds,[bp+8]
        hash_
        mov     es,[bp+12]
        mov     cx,es:[di]
        mov     es:[di],si
        mov     es,[bp+16]
        mov     bx,si
        add     bx,bx
        mov     es:[bx],cx
        xor     dx,dx                   ; the longest, si: at, cx: the candidate
        mov     ss:last,6
fi1:    mov     ax,si
        sub     ax,cx
        jz      fi9
        cmp     ax,[bp+22]
        ja      fi9
        mov     bx,cx
        mov     al,[bx]
        cmp     al,[si]
        jne     fi5
        add     bx,dx
        mov     al,[bx]
        mov     bx,dx
        cmp     al,[bx+si]
        jne     fi5
        push    cx
        push    si
        push    es
        mov     ax,ds
        mov     es,ax
        mov     di,cx
        mov     cx,[bp+20]
        mov     ax,cx
        repe    cmpsb
        je      fi2
        inc     cx
fi2:    sub     ax,cx
        pop     es
        pop     si
        pop     cx
        cmp     ax,dx
        jbe     fi5
        mov     dx,ax
        mov     ax,si
        sub     ax,cx
        mov     bx,[bp+24]
        mov     ss:[bx],ax
        cmp     dx,64
        jae     fi9
        cmp     dx,[bp+20]
        jae     fi9
fi5:    mov     bx,cx
        add     bx,bx
        mov     bx,es:[bx]
        mov     ax,si
        sub     ax,bx
        mov     di,si
        sub     di,cx
        cmp     ax,di
        jbe     fi9
        mov     cx,bx
        dec     ss:last
        jnz     fi1
fi9:    mov     ax,dx
        leave_
_h_find endp

; ---- void h_put(u8 far *b, u16 far *head, u16 far *prev, u16 at, u16 n)
        public  _h_put
_h_put  proc    far
        enter_
        mov     si,[bp+18]
        mov     ds,[bp+8]
        cmp     word ptr [bp+20],0
        je      pu9
pu1:    hash_
        mov     es,[bp+12]
        mov     cx,es:[di]
        mov     es:[di],si
        mov     es,[bp+16]
        mov     bx,si
        add     bx,bx
        mov     es:[bx],cx
        inc     si
        dec     word ptr [bp+20]
        jnz     pu1
pu9:    leave_
_h_put  endp

; ---- void h_sub(u8 far *o, u8 far *c, u16 n, u16 bpp)
        public  _h_sub
_h_sub  proc    far
        enter_
        les     di,[bp+6]
        lds     si,[bp+10]
        mov     cx,[bp+14]
        mov     bx,[bp+16]
        neg     bx
        mov     dx,cx
        shr     cx,2
        jcxz    su2
su1:    lodsb
        sub     al,[bx+si-1]
        stosb
        lodsb
        sub     al,[bx+si-1]
        stosb
        lodsb
        sub     al,[bx+si-1]
        stosb
        lodsb
        sub     al,[bx+si-1]
        stosb
        loop    su1
su2:    mov     cx,dx
        and     cx,3
        jcxz    su9
su3:    lodsb
        sub     al,[bx+si-1]
        stosb
        loop    su3
su9:    leave_
_h_sub  endp

; ---- void h_up(u8 far *o, u8 far *c, u8 far *u, u16 n)
        public  _h_up
_h_up   proc    far
        enter_
        les     di,[bp+6]
        lds     si,[bp+10]
        mov     cx,[bp+18]
        rep     movsb
        mov     di,[bp+6]
        lds     si,[bp+14]
        mov     cx,[bp+18]
        jcxz    up9
        inc     cx
        shr     cx,1                    ; pairs; the first of an odd number goes alone
        test    byte ptr [bp+18],1
        jz      up1
        lodsb
        sub     es:[di],al
        inc     di
        dec     cx
        jz      up9
up1:    lodsw
        sub     es:[di],al
        sub     es:[di+1],ah
        add     di,2
        loop    up1
up9:    leave_
_h_up   endp

; ---- void h_mix(u8 far *o, u8 *a, u8 *b, u16 n, u16 f)
        public  _h_mix
_h_mix  proc    far
        enter_
        mov     cx,[bp+14]
        jcxz    mi9
        les     di,[bp+6]
        mov     si,[bp+10]
        mov     dh,[bp+16]
        mov     bp,[bp+12]
        mov     ds,word ptr ss:_mul+2
        cmp     dh,0
        je      mi5
mi1:    mov     bh,dh
        mov     bl,[bp]                 ; by bp: ss
        inc     bp
        mov     al,[bx]
        xor     bh,255
        mov     bl,ss:[si]
        inc     si
        add     al,[bx]
        stosb
        loop    mi1
        jmp     short mi9
mi5:    mov     ax,ss
        mov     ds,ax
        rep     movsb
mi9:    leave_
_h_mix  endp

; ---- void h_dither(u8 *rgb, u8 far *out, u16 n, u8 *pages): three bytes to one, with the tables of the 8 places
        public  _h_dither
one     macro   i
        mov     bh,ss:[si+i]
        mov     bl,[bp+3*i]
        mov     al,[bx]
        inc     bh
        mov     bl,[bp+3*i+1]
        add     al,[bx]
        inc     bh
        mov     bl,[bp+3*i+2]
        add     al,[bx]
        stosb
        endm
_h_dither proc  far
        enter_
        mov     cx,[bp+12]
        mov     dx,cx
        mov     si,[bp+14]
        les     di,[bp+8]
        mov     bp,[bp+6]
        mov     ds,word ptr ss:_dith+2
        shr     cx,3
        jnz     di1
        jmp     di3
di1:
i_      =       0
        rept    8
        one     %i_
i_      =       i_+1
        endm
        add     bp,24
        dec     cx
        jz      di3
        jmp     di1
di3:    mov     cx,dx
        and     cx,7
        jcxz    di9
di4:    one     0
        add     bp,3
        inc     si
        loop    di4
di9:    leave_
_h_dither endp
        end
