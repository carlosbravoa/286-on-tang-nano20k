	page	,132
;  btext.asm - letters in 256 colours, four points at a time
;  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
;  build_string (of the original driver) gives a letter in columns of up to 8
;  points.  Its own routines made each point from a bit; here a table with the
;  four points of every value of four bits serves for a whole string.

.286
	.xlist
	include cmacros.inc
	include gdidefs.inc
	include display.inc
	include strblt.inc
	.list

sBegin	Code
	assumes	cs,Code
	assumes	ds,nothing
	assumes	es,nothing
	assumes	ss,StrStuff

;-----------------------------------------------------------------------;
; board_text_table - make the table for the colours of a string
;
; Entry:	SS:AX = 64 bytes for it, ss_colors
; Returns:	ss_height = its offset (nobody else uses that in colour)
; Preserves:	all but AX,BX,CX,DX
;-----------------------------------------------------------------------;
	public	board_text_table
board_text_table proc near
	push	di
	push	si
	push	es
	mov	ss_height,ax
	mov	di,ax
	push	ss
	pop	es
	cld
	mov	dx,ss_colors		; DL = letter, DH = background
	mov	bl,dh			; BX = two points of background
	mov	bh,dh
	mov	cl,dl			; CX = two points of a letter
	mov	ch,dl
	mov	si,dx			; DX = letter, background; SI = the
	xchg	dl,dh			;  other way round
	xchg	dx,si
irp	left,<bx,si,dx,cx>
irp	right,<bx,si,dx,cx>
	mov	ax,left
	stosw
	mov	ax,right
	stosw
endm
endm
	pop	es
	pop	si
	pop	di
	ret
board_text_table endp

;-----------------------------------------------------------------------;
; board_text_opaque, board_text_transp - a column of a letter
;
; Entry:	DS:SI = its bytes, ES:DI = place for it
;		DL = colour of the letter
;		CL = width, 1 to 8;  BP = lines
;		ss_clip_mask = bits to leave out at the left
;		ss_next_scan = from the end of a line to the next one
; Returns:	DI = right of it, CX = width, BP = 0
; Destroys:	AX,BX,DX,SI
;-----------------------------------------------------------------------;
	public	board_text_opaque
	public	board_text_transp

;  put N points (1 to 4) from the table at SS:BX
put_points macro n
if	n ge 2
	mov	ax,ss:[bx]
	stosw
endif
if	n eq 1
	mov	al,ss:[bx]
	stosb
endif
if	n eq 3
	mov	al,ss:[bx+2]
	stosb
endif
if	n eq 4
	mov	ax,ss:[bx+2]
	stosw
endif
	endm

board_text_opaque proc near
	xor	ch,ch
	push	cx
	push	di
	mov	bx,cx
	add	bx,bx
	mov	bx,cs:to_widths[bx][-2]
	mov	dx,ss_height		; the table
	mov	cl,ss_clip_mask
	jmp	bx

irpc	w,<12345678>
to_width_&w:
	lodsb
	shl	al,cl
if	w gt 4
	mov	ch,al
endif
	mov	bl,al			; left four bits, times 4
	and	bx,0F0h
	shr	bx,2
	add	bx,dx
if	w gt 4
	put_points 4
	mov	bl,ch			; right four bits, times 4
	and	bx,0Fh
	shl	bx,2
	add	bx,dx
	put_points w-4
else
	put_points w
endif
	add	di,ss_next_scan
	dec	bp
	jnz	to_width_&w
	jmp	to_done
endm
to_done:
	pop	di
	pop	cx
	add	di,cx
	ret

to_widths label	word
irpc	w,<12345678>
	dw	to_width_&w
endm
board_text_opaque endp

board_text_transp proc near
	xor	ch,ch
	push	cx
	push	di
	add	ss_next_scan,cx		; DI stays at the first point
	mov	dh,dl			; two points of the letter
	mov	bx,cx
	mov	ah,cs:tt_masks[bx][-1]	; the bits that count
	mov	cl,ss_clip_mask
	jmp	short tt_line

tt_next:
	add	di,ss_next_scan
	dec	bp
	jz	tt_done
tt_line:
	lodsb
	shl	al,cl
	and	al,ah
	jz	tt_next			; nothing in this line
	mov	ch,al
	mov	bl,al
	and	bx,0F0h
	shr	bx,3
	jmp	cs:tt_lefts[bx]
tt_done:
	pop	di
	pop	cx
	add	di,cx
	ret

;  the points of four bits P, Q, R, S from offset AT on
tt_points macro at,p,q,r,s
if	p and q
	mov	es:[di+at],dx
else
if	p
	mov	es:[di+at],dl
endif
if	q and r
	mov	es:[di+at+1],dx
else
if	q
	mov	es:[di+at+1],dl
endif
endif
endif
if	r and s
if	(q and (p eq 0)) eq 0
	mov	es:[di+at+2],dx
else
	mov	es:[di+at+3],dl
endif
else
if	r and ((q and (p eq 0)) eq 0)
	mov	es:[di+at+2],dl
endif
if	s
	mov	es:[di+at+3],dl
endif
endif
	endm

tt_left	macro	n
tt_left_&n:
	tt_points 0,%(n/8 and 1),%(n/4 and 1),%(n/2 and 1),%(n and 1)
	mov	bl,ch
	and	bx,0Fh
	add	bx,bx
	jmp	cs:tt_rights[bx]
	endm
tt_right macro	n
tt_right_&n:
	tt_points 4,%(n/8 and 1),%(n/4 and 1),%(n/2 and 1),%(n and 1)
	jmp	tt_next
	endm

irp	n,<0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15>
	tt_left	n
endm
irp	n,<1,2,3,4,5,6,7,8,9,10,11,12,13,14,15>
	tt_right n
endm

tt_lefts label	word
irp	n,<0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15>
	dw	tt_left_&n
endm
tt_rights label	word
	dw	tt_next
irp	n,<1,2,3,4,5,6,7,8,9,10,11,12,13,14,15>
	dw	tt_right_&n
endm
tt_masks db	80h,0C0h,0E0h,0F0h,0F8h,0FCh,0FEh,0FFh
board_text_transp endp

sEnd	Code
	end
