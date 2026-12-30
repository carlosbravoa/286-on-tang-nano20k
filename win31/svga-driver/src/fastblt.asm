	page	,132
;  fastblt.asm - the BitBlts a Windows desktop is made of, without compiling
;  code for them: solid and patterned rectangles, inverted ones, and copies
;  from colour to colour.  All on whole words with the string instructions,
;  which this computer runs at the speed of its video memory.
;  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
;  The screen and a bitmap in memory are the same here: a bitmap of more than
;  64 KB lies in segments with a whole number of lines each.  The work is cut
;  into bands of lines that stay in one segment on both sides, so that the
;  inner loops know nothing of segments.

.286
FASTBLT_ASM	equ	1
incLogical	= 1
incDrawMode	= 1
	.xlist
	include cmacros.inc
	include gdidefs.inc
	include display.inc
	include bblt.inc
	include ropdefs.blt
	.list

	externA	__NEXTSEG

off		equ	0			; halves of a far pointer
sel		equ	2

sBegin	Code
	assumes	cs,Code
	assumes	ds,nothing
	assumes	es,nothing
	assumes	ss,nothing
	include bitblt.var

;  locals of the frame of BitBlt that only the code for the banks of the
;  Video 7 boards used
fb_rows		equ	<vert_dir>		; lines still to do
fb_d_left	equ	<dst_page>		; lines left in this segment,
fb_s_left	equ	<src_page>		;  in the direction of the work
fb_d_seg	equ	<dst_bank>		; lines in a whole segment
fb_s_seg	equ	<src_bank>
fb_words	equ	<nibble_count>
fb_head		equ	<nibble_function>	; low: byte before the words,
						;  high: byte after them
fb_band		equ	<first_edge_mask_count>	; lines of this band
fb_color	equ	<same_pattern_row_counter>

ROP_HI		equ	byte ptr [bp+10h]	; high word of the raster op

;-----------------------------------------------------------------------;
; fastblt - do the blt if it is one of the simple ones
;
; Entry:	the frame of BitBlt, after all preparation
; Returns:	carry clear: done
;		carry set: not one of these, nothing touched
; Destroys:	everything but BP (and SS)
;-----------------------------------------------------------------------;
	public	fastblt
fastblt proc	near
	cld
	mov	ax,device_flags
	test	al,DEVFLAG_DST_COLOR
	jz	fb_not
	cmp	word ptr background_mode,OPAQUE
	jne	fb_not
	mov	bl,ROP_HI
	test	word ptr rop_flags,SOURCE_PRESENT
	jnz	fb_with_source

	xor	cx,cx				; CL = colour
	xor	bh,bh				; BH = 0: put it, 1: XOR it
	cmp	bl,00h				; BLACKNESS
	je	fb_solid
	dec	cx
	cmp	bl,0FFh				; WHITENESS
	je	fb_solid
	inc	bh
	cmp	bl,55h				; DSTINVERT
	je	fb_solid
	cmp	bl,5Ah				; PATINVERT
	je	fb_pattern
	dec	bh
	cmp	bl,0F0h				; PATCOPY
	je	fb_pattern
fb_not:
	stc
	ret

fb_pattern:					; is it all of one colour?
	push	ss
	pop	es
	mov	di,pattern_offset
	mov	al,es:[di]
	mov	ah,al
	mov	cx,SIZE_PATTERN*SIZE_PATTERN/2
	repe	scasw
	mov	cx,ax
	je	fb_solid
	or	bh,bh
	jnz	fb_not				; a pattern to XOR: not here
	jmp	fb_dither

fb_with_source:
	cmp	bl,0CCh				; SRCCOPY
	jne	fb_not
	test	al,DEVFLAG_SRC_COLOR
	jz	fb_not
	test	al,DEVFLAG_XLAT_REQUIRED
	jnz	fb_not
	jmp	fb_copy

;-----------------------------------------------------------------------;
; one colour: CX = it, twice; BH = 0 put it, 1 XOR it
;-----------------------------------------------------------------------;
fb_solid:
	mov	fb_color,cx
	push	bx
	call	fb_dst_start			; ES:DI, fb_d_left, fb_d_seg
	pop	bx
	jc	fb_not
	call	fb_split
	or	bh,bh
	jnz	fs_xor_band

fs_band:
	call	fb_next_band			; DX = lines, or carry: ready
	jc	fb_ready
	mov	bx,dst_width_bytes
	sub	bx,xExt
	mov	si,fb_words
	mov	ax,fb_color
	cmp	word ptr fb_head,0
	jne	fs_edges
fs_even:					; words only
	mov	cx,si
	rep	stosw
	add	di,bx
	dec	dx
	jnz	fs_even
	jmp	short fs_band_done
fs_edges:
	test	byte ptr fb_head,1
	jz	@F
	stosb
@@:	mov	cx,si
	rep	stosw
	test	byte ptr fb_head[1],1
	jz	@F
	stosb
@@:	add	di,bx
	dec	dx
	jnz	fs_edges
fs_band_done:
	call	fb_dst_down
	jmp	fs_band
fb_ready:
	clc
	ret

fs_xor_band:
	call	fb_next_band
	jc	fb_ready
	mov	bx,dst_width_bytes
	sub	bx,xExt
	mov	ax,fb_color
	mov	si,2
fs_xor_line:
	test	byte ptr fb_head,1
	jz	@F
	xor	es:[di],al
	inc	di
@@:	mov	cx,fb_words
	shr	cx,1
	jnc	@F
	xor	es:[di],ax
	add	di,si
@@:	jcxz	fs_xor_tail
fs_xor_loop:					; two words a turn
	xor	es:[di],ax
	xor	es:[di+2],ax
	add	di,4
	dec	cx
	jnz	fs_xor_loop
fs_xor_tail:
	test	byte ptr fb_head[1],1
	jz	@F
	xor	es:[di],al
	inc	di
@@:	add	di,bx
	dec	dx
	jnz	fs_xor_line
	call	fb_dst_down
	jmp	fs_xor_band

;-----------------------------------------------------------------------;
; a pattern of 8x8 points, already turned so that its first point belongs to
; the first point of the rectangle
;-----------------------------------------------------------------------;
fb_dither:
	call	fb_dst_start
	jnc	@F
	jmp	fb_not
@@:	call	fb_split
	mov	word ptr fb_color,0		; line of the pattern, times 8
fd_band:
	call	fb_next_band
	jc	fb_ready
fd_line:
	push	dx
	mov	si,fb_color			; SS:SI = line of the pattern
	mov	ax,si
	add	ax,SIZE_PATTERN
	and	ax,SIZE_PATTERN*SIZE_PATTERN-1
	mov	fb_color,ax
	add	si,pattern_offset
	mov	bx,di
	mov	ax,ss:[si]			; two colours in turn?
	cmp	ax,ss:[si+2]
	jne	fd_four
	cmp	ax,ss:[si+4]
	jne	fd_four
	cmp	ax,ss:[si+6]
	jne	fd_four
	test	byte ptr fb_head,1
	jz	@F
	stosb
	xchg	al,ah
@@:	mov	cx,fb_words
	rep	stosw
	test	byte ptr fb_head[1],1
	jz	fd_line_done
	stosb
	jmp	short fd_line_done

fd_four:
	mov	cx,xExt
	push	ss
	pop	ds
	cmp	cx,SIZE_PATTERN
	jbe	fd_short
	movsw					; once from the pattern, and the
	movsw					;  rest from what is 8 points to
	movsw					;  the left
	movsw
	push	es
	pop	ds
	mov	si,bx
	sub	cx,SIZE_PATTERN
	shr	cx,1
	rep	movsw
	adc	cx,cx
fd_short:
	rep	movsb
fd_line_done:
	mov	di,bx
	add	di,dst_width_bytes
	pop	dx
	dec	dx
	jnz	fd_line
	call	fb_dst_down
	jmp	fd_band

;-----------------------------------------------------------------------;
; a copy.  From the last line to the first if the destination is below the
; source, from right to left if it is in the same lines and to the right: so
; it is also right when both are parts of the same picture.
;-----------------------------------------------------------------------;
fb_copy:
	mov	ax,dst_top_edge
	cmp	ax,src_top_edge
	jg	fc_up

	call	fb_dst_start
	jnc	@F
	jmp	fb_not
@@:	call	fb_src_start
	jnc	@F
	jmp	fb_not
@@:	call	fb_split
	mov	ax,dst_top_edge
	cmp	ax,src_top_edge
	jne	fc_down_band
	mov	ax,dst_left_edge
	cmp	ax,src_left_edge
	jle	fc_down_band
	jmp	fc_left

fc_down_band:
	call	fb_next_band_2
	jnc	@F
	jmp	fb_ready
@@:	mov	bx,dst_width_bytes
	sub	bx,xExt
	mov	ax,src_width_bytes
	sub	ax,xExt
	call	fb_copy_lines
	call	fb_dst_down
	call	fb_src_down
	jmp	fc_down_band

fc_up:						; from the last line
	mov	ax,dst_top_edge
	add	ax,yExt
	dec	ax
	call	fb_dst_at
	jnc	@F
	jmp	fb_not
@@:	mov	ax,src_top_edge
	add	ax,yExt
	dec	ax
	call	fb_src_at
	jnc	@F
	jmp	fb_not
@@:	inc	cx				; lines left upwards
	mov	fb_s_left,cx
	mov	ax,fb_d_seg			; fb_dst_at counted downwards
	sub	ax,fb_d_left
	inc	ax
	mov	fb_d_left,ax
	call	fb_split
fc_up_band:
	call	fb_next_band_2
	jnc	@F
	jmp	fb_ready
@@:	mov	bx,dst_width_bytes
	add	bx,xExt
	neg	bx
	mov	ax,src_width_bytes
	add	ax,xExt
	neg	ax
	call	fb_copy_lines
	call	fb_dst_up
	call	fb_src_up
	jmp	fc_up_band

fc_left:					; each line from its end
	mov	ax,xExt
	dec	ax
	add	di,ax
	add	si,ax
fl_band:
	call	fb_next_band_2
	jnc	@F
	jmp	fb_ready
@@:	std
	mov	bx,xExt
fl_line:
	push	si
	push	di
	mov	cx,bx
	test	di,1				; words end at an odd address
	jnz	@F
	movsb
	dec	cx
@@:	dec	si
	dec	di
	shr	cx,1
	rep	movsw
	jnc	@F
	inc	si
	inc	di
	movsb
@@:	pop	di
	pop	si
	add	di,dst_width_bytes
	add	si,src_width_bytes
	dec	dx
	jnz	fl_line
	cld
	call	fb_dst_down
	call	fb_src_down
	jmp	fl_band
fastblt endp

;-----------------------------------------------------------------------;
; fb_copy_lines - DX lines, each from left to right
;
; Entry:	DS:SI, ES:DI, AX, BX = what to add to them after each line
;-----------------------------------------------------------------------;
fb_copy_lines proc near
	cmp	word ptr fb_head,0
	jne	fcl_edges
	mov	cx,fb_words
	push	bp
	mov	bp,cx
fcl_even:
	mov	cx,bp
	rep	movsw
	add	di,bx
	add	si,ax
	dec	dx
	jnz	fcl_even
	pop	bp
	ret
fcl_edges:
	test	byte ptr fb_head,1
	jz	@F
	movsb
@@:	mov	cx,fb_words
	rep	movsw
	test	byte ptr fb_head[1],1
	jz	@F
	movsb
@@:	add	di,bx
	add	si,ax
	dec	dx
	jnz	fcl_edges
	ret
fb_copy_lines endp

;-----------------------------------------------------------------------;
; fb_split - how the lines of the destination fall on words
;
; Entry:	DI = first point; every line starts as even or odd as this one
; Preserves:	all but AX,CX
;-----------------------------------------------------------------------;
fb_split proc	near
	mov	ax,di
	and	ax,1
	mov	cx,xExt
	sub	cx,ax
	shr	cx,1
	mov	fb_words,cx
	jnc	@F
	inc	ah
@@:	mov	fb_head,ax
	mov	cx,yExt
	mov	fb_rows,cx
	ret
fb_split endp

;-----------------------------------------------------------------------;
; fb_next_band, fb_next_band_2 - the lines that stay in one segment (of the
; destination; of both)
;
; Returns:	DX = lines, carry clear; carry set if none are left
; Destroys:	AX
;-----------------------------------------------------------------------;
fb_next_band_2 proc near
	mov	ax,fb_s_left
	jmp	short fnb_1
fb_next_band:
	mov	ax,7FFFh
fnb_1:	mov	dx,fb_rows
	cmp	dx,1
	jb	fnb_done
	cmp	ax,dx
	jae	@F
	mov	dx,ax
@@:	mov	ax,fb_d_left
	cmp	ax,dx
	jae	@F
	mov	dx,ax
@@:	sub	fb_rows,dx
	mov	fb_band,dx
	clc
fnb_done:
	ret
fb_next_band_2 endp

;-----------------------------------------------------------------------;
; fb_dst_down, fb_dst_up, fb_src_down, fb_src_up - after a band: go to the
; next segment if this one is used up
;
; Destroys:	AX,CX,DX
;-----------------------------------------------------------------------;
fb_dst_down proc near
	mov	ax,fb_band
	sub	fb_d_left,ax
	jnz	fdd_done
	call	fdd_whole
	sub	di,ax
	mov	ax,es
	add	ax,__NEXTSEG
fdd_set:
	cmp	word ptr fb_rows,0		; do not load a selector that
	je	fdd_done			;  is not needed any more
	mov	es,ax
fdd_done:
	ret
fdd_whole:					; AX = bytes of the lines in it
	mov	ax,fb_d_seg
	mov	fb_d_left,ax
	mul	word ptr dst_width_bytes
	ret
fb_dst_up:
	mov	ax,fb_band
	sub	fb_d_left,ax
	jnz	fdd_done
	call	fdd_whole
	add	di,ax
	mov	ax,es
	sub	ax,__NEXTSEG
	jmp	fdd_set
fb_dst_down endp

fb_src_down proc near
	mov	ax,fb_band
	sub	fb_s_left,ax
	jnz	fsd_done
	call	fsd_whole
	sub	si,ax
	mov	ax,ds
	add	ax,__NEXTSEG
fsd_set:
	cmp	word ptr fb_rows,0
	je	fsd_done
	mov	ds,ax
fsd_done:
	ret
fsd_whole:
	mov	ax,fb_s_seg
	mov	fb_s_left,ax
	mul	word ptr src_width_bytes
	ret
fb_src_up:
	mov	ax,fb_band
	sub	fb_s_left,ax
	jnz	fsd_done
	call	fsd_whole
	add	si,ax
	mov	ax,ds
	sub	ax,__NEXTSEG
	jmp	fsd_set
fb_src_down endp

;-----------------------------------------------------------------------;
; fb_dst_start, fb_dst_at - address of the first point of the destination, or
; of the one in line AX; and how many lines follow in its segment
;
; Returns:	ES:DI, fb_d_left (this line included), fb_d_seg
;		carry set if the bitmap is not one for us
; Preserves:	DS,SI
; Destroys:	AX,BX,CX,DX
;-----------------------------------------------------------------------;
fb_dst_start proc near
	mov	ax,dst_top_edge
fb_dst_at:
	push	ds
	push	si
	lds	si,lpDestDev
	mov	bx,dst_left_edge
	call	fb_address
	mov	es,dx
	mov	di,ax
	pop	si
	pop	ds
	mov	fb_d_seg,bx
	pushf
	sub	bx,cx
	mov	fb_d_left,bx
	popf
	ret
fb_dst_start endp

;-----------------------------------------------------------------------;
; fb_src_start, fb_src_at - the same for the source, in DS:SI
;
; Returns:	also CX = lines before this one in its segment
;-----------------------------------------------------------------------;
fb_src_start proc near
	mov	ax,src_top_edge
fb_src_at:
	lds	si,lpSrcDev
	mov	bx,src_left_edge
	call	fb_address
	mov	ds,dx
	mov	si,ax
	mov	fb_s_seg,bx
	pushf
	sub	bx,cx
	mov	fb_s_left,bx
	popf
	ret
fb_src_start endp

;-----------------------------------------------------------------------;
; fb_address - where a point of a bitmap is
;
; Entry:	DS:SI = the bitmap, AX = y, BX = x
; Returns:	DX:AX = address, BX = lines in a segment, CX = lines before
;		this one in the segment;  carry set: do not use it
;-----------------------------------------------------------------------;
fb_address proc near
	push	bx
	push	ax
	mov	ax,[si].bmHeight	; does it fit in 64 KB?
	mul	[si].bmWidthBytes
	sub	ax,1
	sbb	dx,0
	add	ax,word ptr [si].bmBits[off]
	adc	dx,0
	mov	cx,dx
	pop	ax
	mov	bx,7FFFh
	mov	dx,word ptr [si].bmBits[sel]
	jcxz	fa_segment_found
	cmp	word ptr [si].bmBits[off],0	; it does not: only if its segments
	jne	fa_no			;  begin at the first line of each
	mov	bx,[si].bmScanSegment
fa_next_segment:
	cmp	ax,bx
	jb	fa_segment_found
	sub	ax,bx
	add	dx,__NEXTSEG
	jmp	fa_next_segment
fa_segment_found:
	mov	cx,ax
	push	dx
	mul	[si].bmWidthBytes
	pop	dx
	add	ax,word ptr [si].bmBits[off]
	push	bp			; add x, which is on the stack
	mov	bp,sp
	add	ax,[bp+2]
	pop	bp
	add	sp,2
	clc
	ret
fa_no:
	pop	bx
	stc
	ret
fb_address endp

sEnd	Code
	end
