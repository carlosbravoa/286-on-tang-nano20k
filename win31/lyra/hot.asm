; hot.asm - the loops where the time goes, for a 286
; Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
; Each does exactly what the C under "#ifdef HOST" next to its call does; test/test16.py compares them.
; SS is DGROUP all the time.

        .286
        .model medium

        extrn   _loud:byte

        .data?
times_  dw      ?
step_   dw      ?
odd_    dw      ?

        .code
        assume  ds:nothing, es:nothing, ss:DGROUP

; ---- adds a channel: void h_mix(i16 far *mix, u16 n, u8 far *smp, u16 frac, u16 inc_frac, u16 inc, u16 table)
; DS:SI the sample, DX its fraction, ES:DI the sum, ES:BP the words of this volume, one for each byte
one     macro   i, by
        mov     bl,[si]
        xor     bh,bh
        add     bx,bx
        add     bx,bp
        mov     ax,es:[bx]
        add     es:[di+i],ax
        add     dx,cx
        adc     si,by
        endm
mixer   macro   by
        local   few, many, more, done
        mov     bx,ss:times_
        and     bx,7
        jz      many
        mov     ss:odd_,bx
few:    one     0, by
        add     di,2
        dec     ss:odd_
        jnz     few
many:   shr     ss:times_,3
        jz      done
more:   one     0, by
        one     2, by
        one     4, by
        one     6, by
        one     8, by
        one     10, by
        one     12, by
        one     14, by
        add     di,16
        dec     ss:times_
        jz      done
        jmp     more
done:   jmp     mixed
        endm

        public  _h_mix
_h_mix  proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        les     di,[bp+6]
        mov     ax,[bp+10]
        mov     ss:times_,ax
        lds     si,[bp+12]
        mov     dx,[bp+16]
        mov     cx,[bp+18]
        mov     ax,[bp+20]
        mov     ss:step_,ax
        mov     bp,[bp+22]
        or      ax,ax
        jnz     @f
        mixer   0
@@:     dec     ax
        jnz     @f
        mixer   1
@@:     mixer   ss:step_
mixed:  pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_mix  endp

; ---- the sum to 8 bits: void h_out(i16 far *mix, u8 far *out, u16 n, u16 post)
; twice as loud, or four times; what is lost goes to the next one, and from the last into mix[-1]
clip    macro
        local   ok
        jno     ok
        mov     ax,7FFFh                ; the sign is the wrong one after an overflow
        js      ok
        mov     ax,8000h
ok:
        endm
outs_   macro   four
        local   next, fits
next:   lodsw
        add     ax,ax
        clip
        if      four
        add     ax,ax
        clip
        endif
        add     ax,dx
        jno     fits
        mov     ax,7FFFh
fits:   mov     dl,al
        mov     al,ah
        xor     al,80h
        stosb
        loop    next
        jmp     outed
        endm

        public  _h_out
_h_out  proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        mov     dx,[si-2]
        cld
        cmp     word ptr [bp+16],2
        je      @f
        outs_   0
@@:     outs_   1
outed:  mov     si,[bp+6]
        mov     [si-2],dx
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_out  endp

; ---- the volume: void h_loud(u8 far *from, u8 far *to, u16 n), through the table _loud
        public  _h_loud
_h_loud proc    far
        push    bp
        mov     bp,sp
        push    si
        push    di
        push    ds
        push    es
        lds     si,[bp+6]
        les     di,[bp+10]
        mov     cx,[bp+14]
        shr     cx,1                    ; always an even number
        xor     bh,bh
        cld
@@:     lodsw
        mov     bl,al
        mov     al,ss:_loud[bx]
        mov     bl,ah
        mov     ah,ss:_loud[bx]
        stosw
        loop    @b
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_loud endp
        end
