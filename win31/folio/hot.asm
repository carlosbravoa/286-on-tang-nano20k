; hot.asm - the inner loops of line breaking and of packing.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
        .286
        .model medium
        .code
; u16 h_word(const u8 FAR *s, u16 n, const u16 FAR *wid, u16 *wide): the characters that stand together, up to a space or with
; the first -, and what they add up to
        public _h_word
_h_word proc far
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        les     di, [bp+12]             ; the widths
        mov     cx, [bp+10]
        lds     si, [bp+6]
        xor     dx, dx                  ; the sum
        jcxz    done
next:   lodsb
        cmp     al, 32
        jbe     back
        mov     bl, al
        xor     bh, bh
        add     bx, bx
        add     dx, es:[bx+di]
        cmp     al, '-'
        je      last
        loop    next
        jmp     short done
back:   dec     si
        jmp     short done
last:
done:   mov     ax, si
        sub     ax, [bp+6]
        pop     ds
        mov     bx, [bp+16]
        mov     [bx], dx
        pop     di
        pop     si
        pop     bp
        ret
_h_word endp
; void h_crc(u32 *c, const u8 *p, u16 n, const u32 FAR *t): the check of a ZIP
        public _h_crc
_h_crc  proc far
        push    bp
        mov     bp, sp
        push    si
        push    di
        mov     bx, [bp+6]
        mov     ax, [bx]
        mov     dx, [bx+2]
        mov     si, [bp+8]
        mov     cx, [bp+10]
        les     di, [bp+12]
        jcxz    crc9
crc1:   mov     bl, al
        xor     bl, [si]
        inc     si
        xor     bh, bh
        shl     bx, 2
        mov     al, ah
        mov     ah, dl
        mov     dl, dh
        xor     dh, dh
        xor     ax, es:[bx+di]
        xor     dx, es:[bx+di+2]
        loop    crc1
crc9:   mov     bx, [bp+6]
        mov     [bx], ax
        mov     [bx+2], dx
        pop     di
        pop     si
        pop     bp
        ret
_h_crc  endp
; void h_adler(u16 *a, const u8 *p, u16 n): the check of a PDF, two sums modulo 65521
        public _h_adler
_h_adler proc far
        push    bp
        mov     bp, sp
        push    si
        mov     bx, [bp+6]
        mov     dx, [bx+2]
        mov     bx, [bx]
        mov     si, [bp+8]
        mov     cx, [bp+10]
        jcxz    ad9
        xor     ah, ah
ad1:    lodsb
        add     bx, ax
        jc      ad2
        cmp     bx, 65521
        jb      ad3
ad2:    add     bx, 15
ad3:    add     dx, bx
        jc      ad4
        cmp     dx, 65521
        jb      ad5
ad4:    add     dx, 15
ad5:    loop    ad1
ad9:    mov     ax, bx
        mov     bx, [bp+6]
        mov     [bx], ax
        mov     [bx+2], dx
        pop     si
        pop     bp
        ret
_h_adler endp
; u16 h_same(const u8 FAR *a, const u8 FAR *b, u16 n): how many are the same; n is not 0
        public _h_same
_h_same proc far
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        mov     cx, [bp+14]
        lds     si, [bp+6]
        les     di, [bp+10]
        cld
        repe    cmpsb
        je      sam1
        inc     cx
sam1:   mov     ax, [bp+14]
        sub     ax, cx
        pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_same endp
; void h_note(const u8 FAR *b, u16 m, u16 end, u16 FAR *head): remembers where every third place from m on is; head is in the segment of b
        public _h_note
_h_note proc far
        push    bp
        mov     bp, sp
        push    si
        push    di
        push    ds
        mov     si, [bp+10]
        mov     cx, [bp+12]
        lds     bx, [bp+6]
        mov     bp, [bp+14]
        sub     cx, 2
        jbe     not9
not1:   cmp     si, cx
        jae     not9
        mov     al, [bx+si+1]
        xor     ah, ah
        shl     ax, 4
        mov     dl, [bx+si+2]
        xor     dh, dh
        shl     dx, 7
        xor     ax, dx
        mov     dl, [bx+si]
        xor     dh, dh
        xor     ax, dx
        add     ax, dx
        and     ax, 4095
        add     ax, ax
        add     ax, bp
        mov     di, ax
        lea     ax, [si+1]
        mov     [di], ax
        add     si, 3
        jmp     not1
not9:   pop     ds
        pop     di
        pop     si
        pop     bp
        ret
_h_note endp
        end
