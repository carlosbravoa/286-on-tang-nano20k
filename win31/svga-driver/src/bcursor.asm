	page	,132
;  bcursor.asm - the mouse pointer, drawn into the picture by the driver
;  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
;  cursor.asm (of the original driver) calls these with the screen locked and
;  DS = Data.  "Exclude" takes the pointer away if it touches the rectangle
;  that is about to be drawn; nothing puts it back at once: CheckCursor, which
;  USER calls from its timer, does, so that it does not flicker from one
;  drawing call to the next.

.286
	.xlist
	include cmacros.inc
	include windefs.inc
	include board.inc
	.list

CUR_SIZE	equ	32		; 32x32 points

	externA	__NEXTSEG

sBegin	Data
	externW	ScreenSelector
	externW	cursor_xdraw		; where the hot spot is to be
	externW	cursor_ydraw
	externW	exclude_global		; 1 = there is no pointer
	externW	exclude_rect_valid
	externW	exclude_rect_left	; all four inclusive
	externW	exclude_rect_right
	externW	exclude_rect_top
	externW	exclude_rect_bottom

cur_up		dw	0		; the pointer is on the screen
cur_hot_x	dw	0
cur_hot_y	dw	0
cur_left	dw	0		; left and top of the whole pointer,
cur_top		dw	0		;  may be outside of the screen
cur_addr	dd	0		; first point of it that shows
cur_wide	dw	0		; size of what shows
cur_high	dw	0
cur_skip	dw	0		; first byte of that part in cur_shape
cur_under	dw	CUR_SIZE*CUR_SIZE/2 dup (0)	; what it covers
cur_shape	dw	CUR_SIZE*CUR_SIZE dup (0)	; AND, XOR for each point
sEnd	Data

;  go to the next line: OFF is an offset, SEG the segment register to use
next_line macro	off,seg
	local	in_seg,over
	add	off,SCR_PITCH
	jc	over
	cmp	off,SCR_SEG_BYTES
	jb	in_seg
over:	add	off,SCR_SEG_FILL
	mov	ax,seg
	add	ax,__NEXTSEG
	mov	seg,ax
in_seg:
	endm

sBegin	Code
	assumes	cs,Code
	assumes	ds,Data
	assumes	es,nothing

;-----------------------------------------------------------------------;
; swcursor_reset - the picture is gone: do not restore anything into it
;-----------------------------------------------------------------------;
	public	swcursor_reset
swcursor_reset proc near
	mov	cur_up,0
	ret
swcursor_reset endp

;-----------------------------------------------------------------------;
; swcursor_set - a new pointer
;
; Entry:	ES:SI = cursorShape and its two 1-bit masks
;-----------------------------------------------------------------------;
	public	swcursor_set
swcursor_set proc near
	call	cur_restore		; with the size it was drawn with
	mov	ax,es:[si].csHotX
	mov	cur_hot_x,ax
	mov	ax,es:[si].csHotY
	mov	cur_hot_y,ax
	add	si,size cursorShape
	push	ds
	push	es
	pop	ds
	pop	es
	assumes	ds,nothing
	assumes	es,Data
	cld
	mov	di,DataOFFSET cur_shape
	mov	dx,CUR_SIZE*CUR_SIZE/8
cs_byte:
	mov	bh,[si+CUR_SIZE*CUR_SIZE/8]	; XOR mask
	mov	bl,[si]				; AND mask
	inc	si
	mov	cx,8
cs_point:
	shl	bl,1
	sbb	al,al
	shl	bh,1
	sbb	ah,ah
	stosw
	loop	cs_point
	dec	dx
	jnz	cs_byte
	push	es
	pop	ds
	assumes	ds,Data
	assumes	es,nothing
	errn$	swcursor_move
swcursor_set endp

;-----------------------------------------------------------------------;
; swcursor_move, swcursor_off - take the pointer away, and draw it at its
; new place, if there is one and it is not to be excluded
;-----------------------------------------------------------------------;
	public	swcursor_move
	public	swcursor_off
swcursor_move proc near
swcursor_off:
	call	cur_restore
	call	cur_test
	jc	@F
	call	cur_draw
@@:	ret
swcursor_move endp

;-----------------------------------------------------------------------;
; swcursor_exclude - something is about to be drawn in the rectangle
;-----------------------------------------------------------------------;
	public	swcursor_exclude
	public	swcursor_unexclude
swcursor_exclude proc near
	cmp	cur_up,0
	je	swcursor_unexclude
	call	cur_test
	jnc	swcursor_unexclude
	call	cur_restore
swcursor_unexclude:
	ret
swcursor_exclude endp

;-----------------------------------------------------------------------;
; swcursor_check - now and then: bring the pointer back
;-----------------------------------------------------------------------;
	public	swcursor_check
swcursor_check proc near
	cmp	cur_up,0
	jne	@F
	call	cur_test
	jc	@F
	call	cur_draw
@@:	ret
swcursor_check endp

;-----------------------------------------------------------------------;
; cur_test - carry set if the pointer may not be on the screen now
;
; Of a pointer on the screen it is the place where it was drawn that
; counts, otherwise the place where it would be drawn.
;-----------------------------------------------------------------------;
cur_test proc	near
	cmp	cur_up,0
	jne	@F
	mov	ax,cursor_xdraw
	sub	ax,cur_hot_x
	mov	cur_left,ax
	mov	ax,cursor_ydraw
	sub	ax,cur_hot_y
	mov	cur_top,ax
@@:	cmp	exclude_global,0
	jne	ct_yes
	cmp	exclude_rect_valid,0
	je	ct_no
	mov	ax,cur_left
	cmp	ax,exclude_rect_right
	jg	ct_no
	add	ax,CUR_SIZE-1
	cmp	ax,exclude_rect_left
	jl	ct_no
	mov	ax,cur_top
	cmp	ax,exclude_rect_bottom
	jg	ct_no
	add	ax,CUR_SIZE-1
	cmp	ax,exclude_rect_top
	jl	ct_no
ct_yes:	stc
	ret
ct_no:	clc
	ret
cur_test endp

;-----------------------------------------------------------------------;
; cur_restore - put back what the pointer covers, if it is on the screen
;
; Preserves:	SI,ES
;-----------------------------------------------------------------------;
cur_restore proc near
	cmp	cur_up,0
	jne	@F
	ret
@@:	mov	cur_up,0
	push	si
	push	es
	cld
	les	di,cur_addr
	mov	si,DataOFFSET cur_under
	mov	bx,cur_high
	mov	dx,cur_wide
cr_line:
	push	di
	mov	cx,dx
	shr	cx,1
	rep	movsw
	adc	cx,cx
	rep	movsb
	pop	di
	next_line di,es
	dec	bx
	jnz	cr_line
	pop	es
	pop	si
	ret
cur_restore endp

;-----------------------------------------------------------------------;
; cur_draw - save what is at cur_left, cur_top and draw the pointer there
;
; Destroys:	everything but DS,BP
;-----------------------------------------------------------------------;
cur_draw proc	near
	xor	si,si			; SI = points cut off at the left
	mov	ax,cur_left
	or	ax,ax
	jns	@F
	sub	si,ax
	xor	ax,ax
@@:	mov	bx,CUR_SIZE		; BX = width of what shows
	sub	bx,si
	mov	cx,SCR_WIDTH
	sub	cx,ax
	cmp	bx,cx
	jle	@F
	mov	bx,cx
@@:	mov	cur_wide,bx
	mov	di,ax			; DI = first column

	xor	cx,cx			; the same for the lines, in CX,DX
	mov	ax,cur_top
	or	ax,ax
	jns	@F
	sub	cx,ax
	xor	ax,ax
@@:	mov	dx,CUR_SIZE
	sub	dx,cx
	push	ax
	sub	ax,SCR_HEIGHT
	neg	ax
	cmp	dx,ax
	jle	@F
	mov	dx,ax
@@:	pop	ax
	mov	cur_high,dx
	or	bx,bx
	jle	cd_nothing
	or	dx,dx
	jg	cd_shows
cd_nothing:
	ret

cd_shows:
	shl	cx,5
	add	si,cx
	add	si,si
	mov	cur_skip,si
	mov	cx,ScreenSelector	; address of the first point
@@:	cmp	ax,SCR_SEG_LINES
	jb	@F
	sub	ax,SCR_SEG_LINES
	add	cx,__NEXTSEG
	jmp	@B
@@:	mov	dx,SCR_PITCH
	mul	dx
	add	di,ax
	mov	word ptr cur_addr[0],di
	mov	word ptr cur_addr[2],cx

	cld				; save what is there
	mov	si,di
	mov	di,DataOFFSET cur_under
	mov	bx,cur_high
	mov	dx,cur_wide
	push	ds
	push	ds
	pop	es
	mov	ds,cx
	assumes	ds,nothing
cd_save:
	push	si
	mov	cx,dx
	shr	cx,1
	rep	movsw
	adc	cx,cx
	rep	movsb
	pop	si
	next_line si,ds
	dec	bx
	jnz	cd_save
	pop	ds
	assumes	ds,Data

	les	di,cur_addr		; and draw
	mov	si,cur_skip
	add	si,DataOFFSET cur_shape
	mov	bx,cur_high
cd_line:
	push	di
	push	si
	mov	cx,dx
cd_point:
	lodsw				; AL = AND, AH = XOR
	or	al,al
	jz	cd_put			; AND = 0: nothing of the picture stays
	or	ah,ah
	jz	cd_next			; 0FFh, 0: nothing changes
	and	al,es:[di]
cd_put:	xor	al,ah
	mov	es:[di],al
cd_next:
	inc	di
	loop	cd_point
	pop	si
	add	si,CUR_SIZE*2
	pop	di
	next_line di,es
	dec	bx
	jnz	cd_line
	mov	cur_up,1
	ret
cur_draw endp

sEnd	Code
	end
