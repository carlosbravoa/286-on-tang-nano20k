	page	,132
;  board.asm - what the display driver has to know of the 286 computer on the
;  Tang Nano 20K: is this the board, the selectors of the picture, and the mode
;  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

.286
	.xlist
	include cmacros.inc
	include board.inc
	.list

	externA	__F000h			; KERNEL: selector of the BIOS ROM
	externA	__NEXTSEG		; from a selector to the next one
	externFP AllocSelectorArray
	externFP SetSelectorBase
	externFP SetSelectorLimit

sBegin	Data
	externW	ScreenSelector
	externB	dac_size
sEnd	Data

sBegin	Code
	assumes	cs,Code
	assumes	ds,Data
	assumes	es,nothing

	externNP swcursor_reset

board_name	db	'286 on Tang Nano 20K'
BOARD_NAME_LEN	equ	$-board_name

;-----------------------------------------------------------------------;
; board_init - find the board, make the selectors of its picture
;
; The name of the board stands in its BIOS.  On any other computer the
; memory at 7B0000h may be anything, so the driver must not load there.
;
; Returns:	carry clear, ScreenSelector set
;		carry set: another computer, or no selectors
; Destroys:	AX,BX,CX,DX,ES
;-----------------------------------------------------------------------;
	public	board_init
board_init proc	near
	push	si
	push	di
	cld
	mov	ax,__F000h
	mov	es,ax
	xor	di,di
	mov	cx,-BOARD_NAME_LEN	; as far as a whole name fits
bi_look:
	mov	al,cs:board_name[0]
	repne	scasb
	jne	bi_fail
	push	cx
	push	di
	mov	si,CodeOFFSET board_name+1
	mov	cx,BOARD_NAME_LEN-1
	repe	cmps byte ptr cs:[si],es:[di]
	pop	di
	pop	cx
	jne	bi_look

	mov	ax,ScreenSelector	; only once in a session
	or	ax,ax
	jnz	bi_ok
	mov	ax,SCR_SELECTORS+SCR_SPARE
	cCall	AllocSelectorArray,<ax>
	or	ax,ax
	jz	bi_fail
	mov	ScreenSelector,ax
	mov	si,ax
	mov	cx,SCR_SELECTORS+SCR_SPARE
	xor	bx,bx			; DX:BX = where the selector begins
	mov	dx,SCR_BASE_HI
bi_next:
	cmp	cx,SCR_SPARE		; the spare ones all stand on the
	ja	@F			;  last lines: no write past the end
	xor	bx,bx			;  of the picture's memory
	mov	dx,007Fh
@@:	push	bx
	push	cx
	push	dx
	cCall	SetSelectorBase,<si,dx,bx>
	xor	ax,ax
	mov	dx,-1
	cCall	SetSelectorLimit,<si,ax,dx>
	pop	dx
	pop	cx
	pop	bx
	add	bx,SCR_SEG_BYTES
	adc	dx,0
	add	si,__NEXTSEG
	loop	bi_next
bi_ok:
	clc
	jmp	short bi_done
bi_fail:
	stc
bi_done:
	pop	di
	pop	si
	ret
board_init endp

;-----------------------------------------------------------------------;
; farsetmode - 640x480 in 256 colours; the BIOS clears the picture
;
; Entry:	DS = Data
; Returns:	AX = 1, or 0 if the BIOS does not know the mode
; Preserves:	SI,DI,BP,DS,ES
;-----------------------------------------------------------------------;
	public	farsetmode
farsetmode proc	far
	push	si
	push	di
	push	bp
	push	ds
	push	es
	call	swcursor_reset		; what it saved is of the old picture
	mov	ax,4F02h
	mov	bx,0101h
	int	10h
	pop	es
	pop	ds
	pop	bp
	pop	di
	pop	si
	cld
	mov	dac_size,2		; the DAC takes 6 bits of each colour
	cmp	ax,004Fh
	mov	ax,1
	je	@F
	dec	ax
@@:	ret
farsetmode endp

sEnd	Code
	end
