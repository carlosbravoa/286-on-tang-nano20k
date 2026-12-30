; hot.asm - the loops of the readers where the time goes, for a 286
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
; Each does exactly what the C under "#ifdef HOST" next to its call does; test/test16.py compares them.
; With -dREADERS (Pictor) only what the readers of JPEG and PNG need is there.
; SS is DGROUP all the time: DS and ES are free for the points, and what is near is reached through SS or BP.
; To load a segment register takes about 20 clocks in protected mode, so it is done once in a row.

        .286
        .model medium

ifndef READERS
        extrn   _limit_:byte, _below:byte, _obuf:byte, _palr:byte, _palg:byte, _palb:byte
        extrn   _hir:word, _hig:word, _lob:byte, _near_:dword
        extrn   _lo:word, _best:word, _who:byte
        extrn   _run:byte, _bins:word
        extrn   find_near_:far
endif
        extrn   _cr_r:word, _cb_b:word, _cr_g:word, _cb_g:word, _clamp:byte, _adds:word

        extrn   _in_ptr:word, _in_end:word, _bb:word, _nx:word, _nb:byte, _coef:word, _zz:byte, _marker:byte
        extrn   entropy_byte_:far
        extrn   _zb:word, _zn:byte, _wpos:word, _win:dword, _lit:byte, _dist:byte, _lbase:word, _lext:byte, _dbase:word
        extrn   _rev8:byte

        .data
pow2    dw      1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768
neg_    dw      0,-1,-3,-7,-15,-31,-63,-127,-255,-511,-1023,-2047,-4095,-8191,-16383,-32767

        .data?
kpos    dw      ?
actab   dw      ?
qtab    dw      ?
stop_   dw      ?
table_  dw      ?
right   dw      3 dup (?)
prevq   db      4 dup (?)
val     db      4 dup (?)
left    dw      ?
stride_ dw      ?
outstep dw      ?

        .code
        assume  ds:nothing, es:nothing, ss:DGROUP

ifndef READERS
; ---- a row in 256 colours: void h_map(u8 far *s, u16 w, i16 dir)
; SI the point, BP its place in _below, DX its place in _obuf, ES the nearest colours
first   macro   i
        mov     al,[si+i]
        xor     ah,ah
        mov     bx,ax
        mov     al,[bp+i]
        cbw
        add     bx,ax
        add     bx,ss:right[i*2]
        mov     al,ss:_limit_[bx+256]
        mov     ss:val[i],al
        endm
second  macro   i, pal, back
        mov     al,ss:val[i]
        xor     ah,ah
        sub     al,ss:pal[bx]
        sbb     ah,0
        mov     di,ax
        sar     ax,1
        sar     ax,1
        sub     di,ax
        sub     di,ax
        mov     ss:right[i*2],di
        mov     ah,al
        add     al,ss:prevq[i]
        mov     [bp+i+back],al
        mov     ss:prevq[i],ah
        endm
maploop macro   step
        local   next, have
next:   first   0
        first   1
        first   2
        xor     bh,bh
        mov     bl,al
        mov     cl,ss:_lob[bx]
        xor     ch,ch
        mov     bl,ss:val[1]
        shl     bx,1
        or      cx,ss:_hig[bx]
        xor     bh,bh
        mov     bl,ss:val[0]
        shl     bx,1
        or      cx,ss:_hir[bx]
        mov     bx,cx
        mov     al,es:[bx]
        or      al,al
        jnz     have
        call    miss
have:   dec     al
        mov     bx,dx
        mov     ss:[bx],al
        xor     bh,bh
        mov     bl,al
        second  0, _palr, -(step)
        second  1, _palg, -(step)
        second  2, _palb, -(step)
        add     si,step
        add     bp,step
        add     dx,step/3
        dec     ss:left
        jz      @f
        jmp     next
@@:     mov     al,ss:prevq[0]
        mov     [bp-(step)],al
        mov     al,ss:prevq[1]
        mov     [bp-(step)+1],al
        mov     al,ss:prevq[2]
        mov     [bp-(step)+2],al
        endm

        public  _h_map
_h_map  proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        mov     cx,[bp+10]
        mov     ss:left,cx
        xor     ax,ax
        mov     ss:right[0],ax
        mov     ss:right[2],ax
        mov     ss:right[4],ax
        mov     word ptr ss:prevq[0],ax
        mov     word ptr ss:prevq[2],ax
        mov     ax,[bp+12]
        lds     si,[bp+6]
        les     bx,ss:_near_
        or      ax,ax
        js      back
        mov     dx,offset DGROUP:_obuf
        mov     bp,offset DGROUP:_below+3
        maploop 3
        jmp     mapend
back:   mov     dx,offset DGROUP:_obuf-1
        add     dx,cx
        mov     bp,cx
        add     bp,cx
        add     bp,cx
        add     si,bp
        sub     si,3
        add     bp,offset DGROUP:_below
        maploop -3
mapend: pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
miss:   push    bx                      ; not known yet: C finds 128 at a time
        push    dx
        push    si
        push    bp
        push    ds
        push    ss
        pop     ds
        mov     ax,bx
        call    far ptr find_near_
        pop     ds
        pop     bp
        pop     si
        pop     dx
        pop     bx
        les     ax,ss:_near_
        mov     al,es:[bx]
        retn
_h_map  endp

; ---- least and greatest distance of all colours to a block: u16 h_lo(u16 far *table, u16 r, u16 g, u16 b, u16 n)
; r, g, b: where in the table the least distances of this block begin; the greatest are 10240 bytes further
        public  _h_lo
_h_lo   proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        lds     si,[bp+6]
        mov     bx,si
        mov     di,si
        add     si,[bp+10]
        add     di,[bp+12]
        add     bx,[bp+14]
        mov     cx,[bp+16]
        xor     bp,bp
        mov     dx,-1
lo1:    mov     ax,[si]
        add     ax,[di]
        add     ax,[bx]
        mov     ss:_lo[bp],ax
        mov     ax,[si+10240]
        add     ax,[di+10240]
        add     ax,[bx+10240]
        cmp     ax,dx
        jae     lo2
        mov     dx,ax
lo2:    add     si,2
        add     di,2
        add     bx,2
        add     bp,2
        loop    lo1
        mov     ax,dx
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_lo   endp

; ---- one colour against the 128 of a block: void h_cand(u16 who, u16 *rg, u16 *b)
        public  _h_cand
_h_cand proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    ss
        pop     ds
        mov     cl,[bp+6]
        mov     si,[bp+8]
        mov     bp,[bp+10]
        mov     bx,offset DGROUP:_best
        mov     di,offset DGROUP:_who
        mov     ch,16
ca1:    lodsw
        mov     dx,ax
i       =       0
        rept    8
        local   no
        mov     ax,[bp+i*2]
        add     ax,dx
        cmp     ax,ds:[bx+i*2]
        jae     no
        mov     ds:[bx+i*2],ax
        mov     ds:[di+i],cl
no:
i       =       i+1
        endm
        add     bx,16
        add     di,8
        dec     ch
        jz      @f
        jmp     ca1
@@:     pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_cand endp
endif

; ---- what the colour adds to red, green and blue: void h_chroma(u8 far *cb, u8 far *cr, u16 n)
        public  _h_chroma
_h_chroma proc  far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        mov     bp,offset DGROUP:_adds
ch1:    xor     bh,bh
        mov     bl,es:[di]
        shl     bx,1
        mov     ax,ss:_cr_r[bx]
        mov     [bp],ax
        mov     dx,ss:_cr_g[bx]
        xor     bh,bh
        lodsb
        mov     bl,al
        shl     bx,1
        mov     ax,ss:_cb_b[bx]
        mov     [bp+4],ax
        add     dx,ss:_cb_g[bx]
        sar     dx,6
        mov     [bp+2],dx
        inc     di
        add     bp,6
        loop    ch1
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_chroma endp

; ---- void h_ycc(u8 far *y, u8 far *rgb, u16 n, u16 two): n points, or n pairs of the same colour
ypoint  macro
        lodsb
        mov     dl,al
        mov     bx,dx
        add     bx,[bp]
        and     bx,cx
        mov     al,ss:_clamp[bx]
        stosb
        mov     bx,dx
        add     bx,[bp+2]
        and     bx,cx
        mov     al,ss:_clamp[bx]
        stosb
        mov     bx,dx
        add     bx,[bp+4]
        and     bx,cx
        mov     al,ss:_clamp[bx]
        stosb
        endm
        public  _h_ycc
_h_ycc  proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     ax,[bp+14]
        mov     ss:left,ax
        mov     ax,[bp+16]
        mov     bp,offset DGROUP:_adds
        mov     cx,1023
        xor     dx,dx
        or      ax,ax
        jnz     yc2
yc1:    ypoint
        add     bp,6
        dec     ss:left
        jnz     yc1
        jmp     short yc9
yc2:    ypoint
        ypoint
        add     bp,6
        dec     ss:left
        jnz     yc2
yc9:    pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_ycc  endp

ifndef READERS
; ---- a row made narrower: void h_narrow(u8 far *s, u8 far *d, u16 w)   _run says how many points make each
        public  _h_narrow
_h_narrow proc  far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     ax,[bp+14]
        mov     ss:left,ax
        mov     bp,offset DGROUP:_run
na1:    mov     cl,[bp]
        inc     bp
        cmp     cl,2
        ja      na3
        je      na2
        movsw
        movsb
        dec     ss:left
        jnz     na1
        jmp     naend
na2:    mov     al,[si]
        add     al,[si+3]
        rcr     al,1
        adc     al,0
        stosb
        mov     al,[si+1]
        add     al,[si+4]
        rcr     al,1
        adc     al,0
        stosb
        mov     al,[si+2]
        add     al,[si+5]
        rcr     al,1
        adc     al,0
        stosb
        add     si,6
        dec     ss:left
        jnz     na1
        jmp     naend
na3:    xor     ch,ch                   ; three or more: sums, times 65536/n
        push    bp
        push    di
        mov     bx,cx
        shl     bx,1
        push    word ptr ss:_recip[bx]
        mov     bx,cx
        shr     bx,1
        mov     dx,bx
        mov     bp,bx
        xor     ah,ah
na4:    lodsb
        add     bx,ax
        lodsb
        add     dx,ax
        lodsb
        add     bp,ax
        loop    na4
        pop     cx
        pop     di
        push    dx
        mov     ax,bx
        mul     cx
        mov     al,dl
        stosb
        pop     ax
        mul     cx
        mov     al,dl
        stosb
        mov     ax,bp
        mul     cx
        mov     al,dl
        stosb
        pop     bp
        dec     ss:left
        jz      naend
        jmp     na1
naend:  pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_narrow endp
        extrn   _recip:word

; ---- void h_sum(u8 far *s, u16 far *acc, u16 n, u16 more): the first row is put there, the others added
        public  _h_sum
_h_sum  proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        xor     ah,ah
        cmp     word ptr [bp+16],0
        jne     su3
su1:    lodsb
        stosw
        loop    su1
        jmp     short su9
su3:    mov     dx,cx
        shr     cx,2
        jcxz    su5
su4:    lodsb
        add     es:[di],ax
        lodsb
        add     es:[di+2],ax
        lodsb
        add     es:[di+4],ax
        lodsb
        add     es:[di+6],ax
        add     di,8
        loop    su4
su5:    mov     cx,dx
        and     cx,3
        jcxz    su9
su6:    lodsb
        add     es:[di],ax
        add     di,2
        loop    su6
su9:    pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_sum  endp

; ---- void h_mean(u16 far *acc, u8 far *d, u16 n, u16 rows)
        public  _h_mean
_h_mean proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        mov     bx,[bp+16]
        cmp     bx,2
        jne     me2
me1:    lodsw
        shr     ax,1
        adc     ax,0
        stosb
        loop    me1
        jmp     short me9
me2:    mov     bp,bx
        shr     bp,1
        xor     dx,dx
        mov     ax,-1
        div     bx
        inc     ax
        mov     bx,ax
me3:    lodsw
        add     ax,bp
        mul     bx
        mov     al,dl
        stosb
        loop    me3
me9:    pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_mean endp
endif

; ---- a block of a JPEG picture: u8 h_block(Huff *dc, Huff *ac, i16 *q, i16 *pred), the place of the last coefficient
; DI the next 16 bits of the file, BP the 16 after them, of which CH (8 to 15) are there; SI = _in_ptr
H_VAL   equ     256
H_SYM   equ     512
H_TOP   equ     768
H_END   equ     802

dropcl  macro                           ; CL bits (1 to 8) are done with
        local   ok
        mov     bl,cl
        xor     bh,bh
        shl     bx,1
        mov     ax,bp
        mul     pow2[bx]
        mov     bp,ax
        shl     di,cl
        or      di,dx
        sub     ch,cl
        cmp     ch,8
        jae     ok
        call    refill
ok:
        endm

        public  _h_block
        assume  ds:DGROUP
_h_block proc   far
        push    bp
        mov     bp,sp
        push    si
        push    di
        mov     bx,[bp+6]
        mov     table_,bx
        mov     ax,[bp+8]
        mov     actab,ax
        mov     ax,[bp+10]
        mov     qtab,ax
        push    word ptr [bp+12]
        mov     si,_in_ptr
        mov     di,_bb
        mov     ch,_nb
        mov     bp,_nx
        call    symbol                  ; the first one: a difference
        and     al,15
        call    value
        pop     bx
        add     ax,[bx]
        mov     [bx],ax
        mov     bx,qtab
        imul    word ptr [bx]
        call    deq
        mov     _coef[0],ax
        mov     ax,actab
        mov     table_,ax
        xor     ax,ax
        mov     kpos,ax
        push    ax                      ; the last one
bl1:    mov     bx,di
        mov     bl,bh
        xor     bh,bh
        add     bx,actab
        mov     cl,[bx]
        or      cl,cl
        jz      bl5
        mov     al,[bx+H_VAL]
        mov     bl,al
        and     bx,15
        jz      bl7
        add     bl,cl
        cmp     bl,8
        ja      bl6
        mov     dx,bx                   ; code and number together have 8 bits at most
        shr     al,4
        cbw
        inc     ax
        add     kpos,ax
        mov     ax,di
        shl     ax,cl
        sub     bl,cl
        shl     bx,1
        mov     cl,dl
        or      ax,ax
        js      bl2
        mul     pow2[bx]
        add     dx,neg_[bx]
        jmp     short bl3
bl2:    mul     pow2[bx]
bl3:    push    dx
        dropcl
        pop     ax
bl4:    mov     bx,kpos                 ; AX goes to its place
        cmp     bx,63
        ja      bl8
        pop     dx
        push    bx
        mov     bl,_zz[bx]
        shl     bx,1
        mov     dx,bx
        add     bx,qtab
        mov     bx,[bx]
        xchg    bx,dx
        imul    dx
        add     ax,4                    ; DEQ
        adc     dx,0
        shr     ax,3
        shl     dl,5
        or      ah,dl
        mov     _coef[bx],ax
        cmp     kpos,63
        jb      bl1
        jmp     short bl9
bl5:    call    symbol
        jmp     short bl65
bl6:    call    dropn
bl65:   mov     dl,al                   ; the long way: AL is the symbol, its code is gone
        and     al,15
        jz      bl75
        shr     dl,4
        xor     dh,dh
        inc     dx
        add     kpos,dx
        call    value
        jmp     bl4
bl7:    call    dropn                   ; no number: 16 zeros, or the end
bl75:   cmp     al,0
        je      bl77
bl76:   add     kpos,16
        cmp     kpos,63
        jb      bl1
        jmp     short bl9
bl77:   cmp     dl,0F0h
        je      bl76
bl8:
bl9:    pop     ax
        mov     _in_ptr,si
        mov     _bb,di
        mov     _nx,bp
        mov     _nb,ch
        pop     di
        pop     si
        pop     bp
        ret

deq:    add     ax,4
        adc     dx,0
        shr     ax,3
        shl     dl,5
        or      ah,dl
        retn

dropn:  push    ax                      ; CL bits, 1 to 16; keeps AX, and DL = AL
        cmp     cl,8
        jbe     dropl
        push    cx
        mov     cl,8
        dropcl
        pop     ax
        mov     cl,al
        sub     cl,8
dropl:    dropcl
        pop     ax
        mov     dl,al
        retn

refill: push    ax                      ; one more byte into BP
        cmp     _marker,0               ; behind a marker there are only zeros
        jne     re2
        cmp     si,_in_end
        jae     re2
        lodsb
        cmp     al,0FFh
        je      re1
re0:    xor     ah,ah
        push    cx
        mov     cl,8
        sub     cl,ch
        shl     ax,cl
        pop     cx
        or      bp,ax
        add     ch,8
        pop     ax
        retn
re1:    dec     si
re2:    push    bx
        push    cx
        push    dx
        push    di
        push    bp
        push    es                      ; the caller counts on it
        mov     _in_ptr,si
        call    far ptr entropy_byte_
        mov     si,_in_ptr
        pop     es
        pop     bp
        pop     di
        pop     dx
        pop     cx
        pop     bx
        jmp     re0

symbol: mov     bx,di                   ; AL = the next symbol of table_
        mov     bl,bh
        xor     bh,bh
        add     bx,table_
        mov     cl,[bx]
        mov     al,[bx+H_VAL]
        or      cl,cl
        jnz     dropn
        mov     dx,9                    ; a code of more than 8 bits
sy1:    mov     ax,di
        mov     cl,16
        sub     cl,dl
        shr     ax,cl
        mov     bx,dx
        shl     bx,1
        add     bx,table_
        cmp     word ptr [bx+H_END],0
        jl      sy2
        cmp     ax,[bx+H_TOP]
        jbe     sy3
sy2:    inc     dx
        cmp     dx,16
        jbe     sy1
        mov     cl,16
        xor     al,al
        jmp     dropn
sy3:    sub     ax,[bx+H_TOP]
        add     ax,[bx+H_END]
        dec     ax
        xor     ah,ah
        mov     bx,ax
        add     bx,table_
        mov     al,[bx+H_SYM]
        mov     cl,dl
        jmp     dropn

value:  mov     cl,al                   ; AX = a number of AL bits
        xor     ah,ah
        or      al,al
        jz      va2
        mov     bx,ax
        shl     bx,1
        mov     ax,di
        mul     pow2[bx]
        or      di,di
        js      va1
        add     dx,neg_[bx]
va1:    mov     ax,dx
        call    dropn
va2:    retn
_h_block endp
        assume  ds:nothing

; ---- PNG: undo a filter: void h_filter(u16 kind, u8 far *p, u8 far *up, u16 n, u16 bpp): p[-bpp] and up[-bpp] exist
        public  _h_filter
_h_filter proc  far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        les     di,[bp+8]
        lds     si,[bp+12]
        mov     cx,[bp+16]
        mov     ax,[bp+6]
        mov     bx,[bp+18]
        cmp     al,2
        jb      fi1
        je      fi2
        cmp     al,3
        je      fi3
        neg     bx                      ; Paeth: of left, above, corner the one next to left + above - corner
fi4:    push    cx
        mov     al,es:[di+bx]
        mov     cl,[si+bx]
        xor     ah,ah
        xor     ch,ch
        mov     dx,ax                   ; left - corner
        sub     dx,cx
        mov     bp,dx
        jns     @f
        neg     dx                      ; DX: how far from above
@@:     xor     ah,ah
        mov     al,[si]
        sub     ax,cx                   ; above - corner
        add     bp,ax
        or      ax,ax
        jns     @f
        neg     ax                      ; AX: how far from left
@@:     or      bp,bp
        jns     @f
        neg     bp                      ; BP: how far from corner
@@:     cmp     ax,dx
        ja      fi5
        cmp     ax,bp
        ja      fi6
        mov     cl,es:[di+bx]
        jmp     short fi7
fi5:    cmp     dx,bp
        ja      fi6
        mov     cl,[si]
        jmp     short fi7
fi6:                                    ; the corner is in CL
fi7:    add     es:[di],cl
        inc     di
        inc     si
        pop     cx
        loop    fi4
        jmp     short fi9
fi1:    push    es                      ; the point to the left
        pop     ds
        mov     si,di
        sub     si,bx
@@:     lodsb
        add     [di],al
        inc     di
        loop    @b
        jmp     short fi9
fi2:    lodsb                           ; the one above
        add     es:[di],al
        inc     di
        loop    fi2
        jmp     short fi9
fi3:    neg     bx                      ; the mean of both
@@:     lodsb
        add     al,es:[di+bx]
        rcr     al,1
        add     es:[di],al
        inc     di
        loop    @b
fi9:    pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_filter endp

; ---- PNG: symbols of a block while it is easy: u16 h_inflate(u16 bytes)
; bytes: that many are in the buffer (and in this chunk) at _in_ptr.  Returns 1 at the end of the block, 0 if C has to
; do the next symbol: few bytes left, the end of the window near, or a string that began before its start.
; DX the bits, CH how many, SI _in_ptr, ES:DI the window
C_SYM   equ     256
C_COUNT equ     768
C_SYMB  equ     800
C_FIRST equ     1376
C_INDEX equ     1378

more    macro                           ; 9 bits or more
        local   ok
        cmp     ch,8
        ja      ok
        lodsb
        xor     ah,ah
        mov     cl,ch
        shl     ax,cl
        or      dx,ax
        add     ch,8
ok:
        endm
code_   macro   table                   ; AX = the next symbol
        local   far_, ok
        more
        mov     bl,dl
        xor     bh,bh
        mov     cl,table[bx]
        or      cl,cl
        jz      far_
        shl     bx,1
        mov     ax,word ptr table[bx+C_SYM]
        shr     dx,cl
        sub     ch,cl
        jmp     short ok
far_:   mov     bp,offset DGROUP:table
        call    longcode
ok:
        endm

        assume  ds:DGROUP
        public  _h_inflate
_h_inflate proc far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    es
        mov     si,_in_ptr
        mov     ax,[bp+6]
        add     ax,si
        sub     ax,10
        mov     stop_,ax
        les     di,_win
        mov     di,_wpos
        mov     dx,_zb
        mov     ch,_zn
in1:    cmp     si,stop_
        jae     in8
        cmp     di,32768-260
        ja      in8
        code_   _lit
        cmp     ax,256
        jae     in2
        stosb
        jmp     in1
in8:    xor     ax,ax
in9:    mov     _in_ptr,si
        mov     _wpos,di
        mov     _zb,dx
        mov     _zn,ch
        pop     es
        pop     di
        pop     si
        pop     bp
        ret
in10:   mov     ax,1
        jmp     in9
in2:    je      in10
        cmp     ax,285
        ja      in7
        mov     bx,ax
        mov     cl,_lext[bx-257]
        shl     bx,1
        mov     bp,_lbase[bx-514]
        or      cl,cl
        jz      in3
        push    cx
        more
        pop     bx
        mov     cl,bl
        mov     bx,1
        shl     bx,cl
        dec     bx
        and     bx,dx
        add     bp,bx
        shr     dx,cl
        sub     ch,cl
in3:    push    bp
        code_   _dist
        cmp     ax,29
        ja      in6
        mov     bx,ax
        shl     bx,1
        mov     bp,_dbase[bx]
        shr     bx,2                    ; extra bits: half of it less one
        dec     bx
        jle     in5
        push    bx
        more
        pop     ax
        xor     bx,bx
        cmp     al,8
        jbe     in4
        push    ax                      ; 8 of them first
        xor     bh,bh
        mov     bl,dl
        add     bp,bx
        mov     dl,dh
        xor     dh,dh
        sub     ch,8
        more
        pop     ax
        sub     al,8
        mov     cl,al
        mov     bx,1
        shl     bx,cl
        dec     bx
        and     bx,dx
        shr     dx,cl
        sub     ch,cl
        xchg    bl,bh
        add     bp,bx
        jmp     short in5
in4:    mov     cl,al
        mov     bx,1
        shl     bx,cl
        dec     bx
        and     bx,dx
        add     bp,bx
        shr     dx,cl
        sub     ch,cl
in5:    pop     ax                      ; AX bytes from BP back
        push    si
        push    cx
        mov     cx,ax
        mov     si,di
        sub     si,bp
        jnc     @f
        add     si,32768                ; it goes around the end of the window
        mov     bx,32768
        sub     bx,si
        cmp     cx,bx
        jbe     @f
        sub     cx,bx
        xchg    bx,cx
        push    ds
        push    es
        pop     ds
        rep     movsb
        xor     si,si
        mov     cx,bx
        rep     movsb
        pop     ds
        pop     cx
        pop     si
        jmp     in1
@@:     push    ds
        push    es
        pop     ds
        rep     movsb
        pop     ds
        pop     cx
        pop     si
        jmp     in1
in6:    pop     ax
in7:    mov     ax,2                    ; damaged
        jmp     in9

longcode:                               ; more than 8 bits, the table at BP
        push    di
        push    bp
        xor     bh,bh
        mov     bl,dl
        mov     al,_rev8[bx]
        xor     ah,ah
        mov     di,ax                   ; DI the code
        mov     dl,dh
        xor     dh,dh
        sub     ch,8
        more
        mov     bx,ds:[bp+C_INDEX]
        mov     ax,ds:[bp+C_FIRST]
        add     bp,C_COUNT+18
        mov     byte ptr left,7         ; 9 to 15 bits
lc1:    or      ch,ch
        jnz     lc2
        push    ax
        more
        pop     ax
lc2:    shr     dx,1
        rcl     di,1
        dec     ch
        sub     di,ax
        cmp     di,ds:[bp]
        jb      lc3
        add     bx,ds:[bp]
        add     di,ax
        add     ax,ds:[bp]
        shl     ax,1
        add     bp,2
        dec     byte ptr left
        jnz     lc1
lc4:    mov     ax,999                  ; no such code
        pop     bp
        pop     di
        retn
lc3:    add     bx,di
        pop     bp
        shl     bx,1
        add     bx,bp
        mov     ax,[bx+C_SYMB]
        pop     di
        retn
_h_inflate endp
        assume  ds:nothing

ifndef READERS
; ---- counting colours of 5 bits: void h_count(u8 far *p, u16 far *counts, u16 n, u16 step), step in bytes
        public  _h_count
_h_count proc   far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        mov     di,[bp+16]
co1:    xor     bh,bh
        mov     bl,[si]
        shl     bx,1
        mov     ax,ss:_hir[bx]
        xor     bh,bh
        mov     bl,[si+1]
        shl     bx,1
        or      ax,ss:_hig[bx]
        xor     bh,bh
        mov     bl,[si+2]
        or      al,ss:_lob[bx]
        mov     bx,ax
        shl     bx,1
        inc     word ptr es:[bx]
        add     si,di
        loop    co1
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_count endp

; ---- void h_bins(u16 far *cell, u16 far *count, u16 n): sums for each red, green and blue, in _bins
        public  _h_bins
_h_bins proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
bi1:    lodsw
        mov     dx,es:[di]
        add     di,2
        mov     bl,al
        and     bx,31
        shl     bx,1
        add     ss:_bins[bx+128],dx
        shl     ax,3
        mov     bl,ah
        and     bx,31
        shl     bx,1
        add     ss:_bins[bx+64],dx
        mov     bx,[si-2]
        mov     bl,bh
        xor     bh,bh
        shr     bl,1
        and     bl,not 1
        add     ss:_bins[bx],dx
        loop    bi1
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_bins endp

; ---- u16 h_split(u16 far *cell, u16 far *count, u16 n, u16 mask, u16 top): those with (cell & mask) <= top to the
; front; how many these are
        public  _h_split
_h_split proc   far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     bx,[bp+10]
        sub     bx,si                   ; from a cell to its count
        mov     di,[bp+14]
        shl     di,1
        add     di,si
        mov     dx,[bp+16]
        mov     bp,[bp+18]
sp1:    cmp     si,di
        jae     sp3
        mov     ax,[si]
        and     ax,dx
        cmp     ax,bp
        ja      sp2
        add     si,2
        jmp     sp1
sp2:    sub     di,2                    ; change places with the last
        mov     ax,[si]
        xchg    ax,[di]
        mov     [si],ax
        mov     ax,es:[bx+si]
        xchg    ax,es:[bx+di]
        mov     es:[bx+si],ax
        jmp     sp1
sp3:    mov     ax,si
        mov     bp,sp
        sub     ax,[bp+14]              ; four registers and BP, the return address, then the first argument
        shr     ax,1
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_split endp
endif
        end
