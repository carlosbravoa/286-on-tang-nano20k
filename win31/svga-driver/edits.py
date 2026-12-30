#!/usr/bin/env python3
"""edits.py TREE: turn the Video 7 driver of a fresh tree into the driver of the board
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

Each r(A, B, NEW, 'x', 'y') puts NEW in place of lines A to B of the original file, which
must have x in line A and y in line B. The original is not here: build.py copies it."""
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from edlib import F as _F
T=sys.argv[1]; HERE=os.path.dirname(os.path.abspath(__file__))
F=lambda n:_F(T+'/SRC',n)
for f in os.listdir(HERE+'/src'):               # the new modules
    open(f'{T}/SRC/{"INC/" if f.endswith(".inc") else ""}{f.upper()}','w',encoding='latin1',newline='').write(
        open(f'{HERE}/src/{f}',encoding='latin1').read().replace('\n','\r\n'))
def drop_lines(n, pat):
    q=T+'/SRC/'+n; t=open(q,encoding='latin1',newline='').read(); u=re.sub(r'(?mi)^[^\r\n]*('+pat+r')[^\r\n]*\r?\n','',t); assert t!=u,n
    open(q,'w',encoding='latin1',newline='').write(u)

F('MACROS.MAC').r(1010,1022,"""
SET_BANK macro				;;no banks on this board
        endm""",'externNP set_bank_select','endm').done()
F('INC/VGAUTIL.INC').r(24,35,None,'IFNDEF','ENDIF').done()
F('INC/CURSOR.INC').r(44,45,None,'cursor_save_state','cursor_restore_state').r(30,30,'MEMORY_WIDTH	EQU	640','1024').done()
drop_lines('INC/COMPBLT.INC', 'screen_yupdate|splitbank_yupdate')

# ---- start, mode, switching ------------------------------------------------
F('EGAINIT.ASM').r(91,101,"""
        xor     ax,ax
        mov     bx,__WinFlags
        test    bx,WF_CPU086+WF_CPU186
        jnz     dev_init_exit
	call	board_init			; is this the board?  selectors
	sbb	ax,ax				; AX = 0 if not: do not load
	inc	ax""",'mov ax,__A000','mov ax,1')\
 .r(48,48,'assumes cs,Code\n	externNP board_init		; in BOARD.ASM','assumes cs,Code')\
 .r(33,33,None,'__A000').done()

v=F('VGA.ASM')
v.r(863,1547,'sEnd    InitSeg','assumes ds,Data','sEnd')
v.r(853,856,None,'push es','call set_dacsize').r(839,839,None,'restore_int_10h')
v.r(757,758,None,'set_board_flags','set_cursor_addr').r(730,730,None,'hook_int_10h')
v.r(722,722,None,'init_hw_regs')
v.r(706,715,"""
	push	di
	push	si
	call	farsetmode			; in BOARD.ASM
	or	ax,ax
	jnz	@F
	pop	si
	pop	di
	pop	es
	cCall	FreeSelector,<ScratchSel>
	xor	ax,ax				; no such mode: fail
	ret
@@:""",';some','set_dacsize')
v.r(457,457,"physical_device BITMAP <SCRSEL,W,H,WB,P,B,0,0,0,IS,SSG,SCR_SEG_FILL,0,0>",'physical_device')
v.r(454,455,"""
IS		equ	0				;index to next segment (enable.asm sets it)
SSG		equ	SCR_SEG_LINES			;scanlines per segment""",'IS','SSG')
v.r(273,275,None,'enable_216','bank_select')
v.r(269,270,"VScreen_Width		DW	SCR_WIDTH\nVScreen_Height		DW	SCR_HEIGHT",'VScreen_Width','VScreen_Height')
v.r(130,130,"	externFP farsetmode		;set the mode of the board",'init_hw_regs')
v.r(86,86,None,'far_set_bank_select').r(74,74,'	include vgautil.inc\n	include board.inc','vgautil')
v.done()

e=F('ENABLE.ASM')
e.r(537,583,None,';','ENDP')
e.r(507,507,"""
        mov     es:[si].bmBits.sel,cx           ;fixup device pointer
	mov	cx,__NEXTSEG
	mov	es:[si].bmSegmentIndex,cx""",'bmBits.sel,cx')
e.r(742,761,"""
	cmp	dpi_size,96
	jne	short GDR_Exit
	cmp	vela_look,0			;the second set (look.py) has numbers + 4000
	je	short GDR_Usual
	cmp	seg_lpResType,0
	jne	short GDR_Usual
	mov	dx,4000
	cmp	off_lpResType,14		;group of icons: those of messages
	je	short GDR_Icon
	cmp	off_lpResType,2 		;bitmap: all but the oldest
	jne	short GDR_Usual
	cmp	ax,32759			;check boxes
	je	short GDR_MapIt
	cmp	ax,32734
	jb	short GDR_Usual
	cmp	ax,32754
	jbe	short GDR_MapIt
	jmp	short GDR_Usual
GDR_Icon:
	cmp	ax,32513
	jb	short GDR_Usual
	cmp	ax,32516
	jbe	short GDR_MapIt
GDR_Usual:
	mov	dx,2000
	cmp	ax,OCR_ICOCUR			;above it, bitmaps
	jg	short GDR_MapIt
	cmp	ax,1
	je	short GDR_MapIt
	cmp	ax,3
	jne	short GDR_Exit
GDR_MapIt:
        add     ax,dx""",'cmp dpi_size,96','add ax,dx')
e.r(378,487,"""
	cmp	look_read,0			;[286svga] look=vela in SYSTEM.INI, asked once
	jne	look_done
	inc	look_read
	push	es
	push	ds
	lea	ax,look_section
	push	ax
	push	ds
	lea	ax,look_key
	push	ax
	push	ds
	lea	ax,look_none
	push	ax
	push	ds
	lea	ax,look_value
	push	ax
	push	8
	push	ds
	lea	ax,aszSystemIni
	push	ax
	call	GetPrivateProfileString
	pop	es
	mov	ax,word ptr look_value
	or	ax,2020h
	cmp	ax,6576h			;"ve"
	jne	look_done
	inc	vela_look
look_done:""",'cmp Profile_read,1','enable_read_profile_done:')
e.r(80,133,"""
aszSystemIni	db	"system.ini",0
look_section	db	"286svga",0
look_key	db	"look"
look_none	db	0
look_value	db	8 dup(0)
look_read	db	0
vela_look	db	0""",'Profile_read','768').r(76,76,None,'dac_size')
e.done()

F('3XSWITCH.ASM').r(161,162,None,'sub bx,bx','far_set_dacsize').r(123,123,None,'far_set_cursor_addr')\
 .r(119,119,None,'init_hw_regs').r(105,112,'        call    farsetmode','ScreenSelector','far_set_dacsize')\
 .r(75,75,'        externFP        farsetmode	; in BOARD.ASM','init_hw_regs')\
 .r(54,58,None,'_INIT','sEnd').r(43,44,None,'far_set_dacsize','far_set_cursor_addr').done()

# ---- mouse pointer ---------------------------------------------------------
c=F('CURSOR.ASM')
c.r(342,868,"""
;
;	cursor_kludge -- the pointer comes back by itself after a switch
;
PUBLIC	cursor_kludge
cursor_kludge	PROC	FAR
	ret
cursor_kludge	ENDP""",None,'cursor_kludge')
c.r(236,245,"""
	cmp	enabled_flag,0			;the screen is not ours now
	je	CheckCursor_Done
	test	cursor_flags,LOCAL_LOAD
	jz	@F
	push	ds
	pop	es
	lea	si,cursor_data
	mov	exclude_global,0
	and	cursor_flags,NOT LOCAL_LOAD
	call	cursor_funcs.CURSFUNC_SET	;pass cursor info to submodule
@@:	test	cursor_flags,NEW_COORDS 	;a move that came while the screen
	jz	CheckCursor_check		; was busy
	EnterCrit
	mov	cx,cursor_xcoord
	mov	bx,cursor_ycoord
	and	cursor_flags,NOT NEW_COORDS
	LeaveCrit a
	mov	cursor_xdraw,cx
	mov	cursor_ydraw,bx
	call	cursor_funcs.CURSFUNC_MOVE
CheckCursor_check:""",'LOCAL_LOAD','@@:')
c.r(247,247,"CheckCursor_Done:\n	mov	screen_busy,1",'screen_busy,1')
c.r(205,212,"""
	test	cursor_flags,LOCAL_LOAD
	jz	@F
	push	ds
	pop	es
	lea	si,cursor_data
	mov	exclude_global,0
	and	cursor_flags,NOT LOCAL_LOAD
	call	cursor_funcs.CURSFUNC_SET	;pass cursor info to submodule""",'LOCAL_LOAD','LOCAL_LOAD')
c.r(188,189,"""
	test	cursor_flags,YES_CURSOR 	;if NULL cursor data, done
	jz	MoveCursor_Busy
	cmp	enabled_flag,0			;the screen is not ours now
	je	MoveCursor_Busy""",'YES_CURSOR','MoveCursor_Busy')
c.r(158,158,"	and	cursor_flags,NOT LOCAL_LOAD	;this one is newer",'Set_Cursor_Type')
c.r(121,125,"""
	and	cursor_flags,NOT (YES_CURSOR + LOCAL_LOAD)
	mov	exclude_global,1
        lds     si,lp_cursor
	mov	ax,ds
	or	ax,si
	je	SetCursor_Busy""",'YES_CURSOR','SetCursor_Busy')
c.r(67,87,"""
cursor_funcs	DW	swcursor_set, swcursor_move, swcursor_check
		DW	swcursor_off, swcursor_exclude, swcursor_unexclude""",'cursor_state_lock','swcursor_unexclude')
c.r(60,60,"exclude_global		DW	1			;no cursor yet",'exclude_global')
c.r(45,45,"EXTRN	enabled_flag:BYTE",'WORD').r(23,23,None,'hwcurs.inc').done()

# ---- palette ---------------------------------------------------------------
t=F('TRN_PAL.ASM')
t.r(570,616,"""
	mov	ax,wStartY		; the segment the first row is in
	mov	dx,ScreenSelector
@@:	cmp	ax,SCR_SEG_LINES
	jb	@F
	sub	ax,SCR_SEG_LINES
	add	dx,__NEXTSEG
	jmp	@B
@@:	mov	es,dx
	assumes es,nothing
	mov	bx,SCR_PITCH
	mul	bx
	mov	di,ax
	add	di,wStartX		; ES:DI has starting byte position

	lds	si,lpTranslate
	assumes ds,nothing
	mov	bx,wExtY		; initialize row count
	mov	nRows,bx
	mov	dx,wExtX		; no of bytes to touch
	or	dx,dx
	jz	pel_convert_done
	or	bx,bx
	jz	pel_convert_done

pel_convert_loop:
	mov	cx,dx
byte_loop:
	mov	bl,es:[di]
	xor	bh,bh
	add	bx,bx
	mov	al,ds:[bx+si]
	stosb				; save the translated value
	loop	byte_loop

	sub	di,dx			; go to the next scan
	add	di,SCR_PITCH
	jc	@F
	cmp	di,SCR_SEG_BYTES
	jb	row_completed
@@:	add	di,SCR_SEG_FILL
	mov	ax,es
	add	ax,__NEXTSEG
	mov	es,ax
row_completed:
	dec	nRows			; count down the rows
	jnz	pel_convert_loop
pel_convert_done:""",'mov ax,ScreenSelector','jnz pel_convert_loop')
t.r(326,326,'''	stosb				; save accelartor byte
	mov	cx,SIZE_PATTERN		; and which points a hatched brush
	rep	movsb			;  leaves alone
	errnz	oem_brush_mask-oem_brush_accel-1''','save accelartor')
t.r(543,543,None,'UCBankSelect')
t.r(55,55,'dac_size	DB	2,0	  ;byte quantity but maintain word alignment','dac_size')
t.r(32,32,'	externA  __NEXTSEG','far_set_bank_select').r(27,27,'	include	ega.inc\n	include board.inc','ega.inc').done()

# ---- control: "les bx" destroyed the function number -----------------------
F('CONTROL.ASM').r(134,136,"""
	mov	cx,function
        les     bx,lp_in_data           ;Get pointer to the data""",'mov bx,function','les bx')\
 .r(138,138,'	cmp	cx,GETCOLORTABLE','GETCOLORTABLE').r(141,141,'        cmp     cx,QUERYESCSUPPORT','QUERYESCSUPPORT').done()

# ---- bitblt ----------------------------------------------------------------
# the word that tells of too much code was in the middle of the colour table: colours 2 and 3 became 0
F('BITBLT.VAR').r(63,64,'''color_xlat_table	EQU	<[bp - 450H]>	;for speed, tbl copied to stack
cblt_code_end           EQU     <[bp - 11CH]>   ;last word of the space for cblt_code''','color_xlat_table','cblt_code_end')\
 .r(83,83,'BLT_STACK_SIZE		EQU	0450H','BLT_STACK_SIZE').done()
b=F('BBLT.ASM')
b.r(709,710,"""
        add     sp,2                            ; remove return addr.
        sub     ax,ax
        push    ax                              ; an error, but put the
        jmp     bitblt_unexclude                ;  cursor back""",'pop bx','blt_noscreen')
b.r(616,664,"""
	call	fastblt 		; the simple ones, in FASTBLT.ASM
	jnc	bitblt_hardcode_done
	mov	ax,ss
	mov	es,ax
	lea	di,cblt_code
	lds	si,lpSrcDev
	test	word ptr device_flags,DEVFLAG_DST_COLOR""",'DEVFLAG_DST_SCREEN','DEVFLAG_DST_COLOR')
b.r(677,678,None,'dispatch_memory_to_screen')
b.r(593,593,"""
bitblt_prep_final_done:
	mov	al,device_flags 		;from here on the screen is a
	mov	exclude_flags,al		; bitmap like any other
	and	word ptr device_flags,NOT DEVFLAG_BOTH_SCREEN""",'bitblt_prep_final_done')
b.r(535,536,"@@:",'DEVFLAG_DST_SCREEN','@F').r(527,528,None,'DEVFLAG_SRC_SCREEN','@F')
b.r(495,502,"@@:",'DEVFLAG_DST_SCREEN','nibble_count')
b.r(361,370,"	mov	bx,0707H			;byte align the pattern",'0707H')
b.r(346,346,'	jmp	short	bitblt_prep_pattern_color','bitblt_prep_pattern_rotate')
b.r(358,358,'@@:	rep	movsb\nbitblt_prep_pattern_color:','rep movsb')
b.r(360,360,'''	test	word ptr device_flags,DEVFLAG_PALETTE_MODIFIED
	jz	bitblt_prep_pattern_rotate
	test	byte ptr device_flags,DEVFLAG_DST_SCREEN
	jz	bitblt_prep_pattern_rotate
	mov	ds,my_data_seg			;the palette is that of another
	assumes ds,Data 			; program: use what is nearest
	push	es				; to our colors in it
	mov	ax,ss
	mov	es,ax
	lea	di,pattern_work
	mov	cx,SIZE_PATTERN * SIZE_PATTERN
	xor	bh,bh
@@:	mov	bl,es:[di]
	mov	al,PaletteTranslationTable[bx]
	stosb
	loop	@B
	pop	es
	assumes ds,nothing

bitblt_prep_pattern_rotate:''','bitblt_prep_pattern_rotate:')
b.r(281,281,'''@@:	mov	device_flags,ax
	test	ax,DEVFLAG_PALETTE_MODIFIED
	jz	bitblt_prep_rop_colors_ok
	test	al,DEVFLAG_DST_SCREEN		;text and background color have
	jnz	@F				; to be the ones on the screen if
	test	al,DEVFLAG_SRC_SCREEN		; they are drawn there, or if the
	jz	bitblt_prep_rop_colors_ok	; screen is compared with them
	test	al,DEVFLAG_DST_COLOR
	jnz	bitblt_prep_rop_colors_ok
@@:	push	ds
	mov	ds,my_data_seg
	assumes ds,Data
	mov	ax,colors
	xor	bh,bh
	mov	bl,al
	mov	al,PaletteTranslationTable[bx]
	mov	bl,ah
	mov	ah,PaletteTranslationTable[bx]
	mov	colors,ax
	pop	ds
	assumes ds,nothing
bitblt_prep_rop_colors_ok:''','@@: mov device_flags,ax')
b.r(227,230,"	mov	byte ptr exclude_flags,0",'bank_select','local_board_flags')
b.r(135,169,"""
bitblt_unexclude:
@@:	test	byte ptr exclude_flags,DEVFLAG_BOTH_SCREEN
	je	short bitblt_noreg_restore
	call	unexclude_far""",'device_flags','set_both_pages')
b.r(59,59,'include bitblt.var\nexclude_flags	EQU	<global_bank>	;device_flags as they were at the start\nexternNP fastblt','bitblt.var')
b.r(49,49,None,'bank_select').r(41,41,None,'set_bank_select').r(33,35,None,'blt216.inc','bltpat.inc').done()

F('BLTUTIL.ASM').r(94,94,"""
	mov	al,device_flags 	;the screen is the same device, even
	and	al,DEVFLAG_BOTH_SCREEN	; through two PDevices
	cmp	al,DEVFLAG_BOTH_SCREEN
	je	blt_same_device
	cmp	si,di			;if src and dst are not the same""",'cmp si,di')\
 .r(101,101,"blt_same_device:\n	mov	ax,SrcyOrg		;Is src_y > dst y",'SrcyOrg').done()
F('COMPBLT.ASM').r(753,870,None).r(566,722,None,None,'').r(408,486,None,';','').done()
F('BLT18.ASM').r(87,95,'	ret','DEVFLAG_DST_SCREEN','@@: ret').r(62,62,None,'compile_screen_yupdate')\
 .r(58,61,'	call	compile_dst_memory_yupdate','DEVFLAG_DST_SCREEN','update_done').done()
F('BLT81.ASM').r(102,112,'	ret','DEVFLAG_SRC_SCREEN','@@: ret').r(81,85,'	call	compile_src_memory_yupdate','DEVFLAG_SRC_SCREEN','compile_src_screen').done()
F('BLT88.ASM').r(120,140,'	ret','DEVFLAG_SRC_SCREEN','@@: ret').r(96,100,'	call	compile_dst_memory_yupdate','DEVFLAG_DST_SCREEN','compile_dst_memory')\
 .r(89,93,'	call	compile_src_memory_yupdate','DEVFLAG_SRC_SCREEN','compile_src_memory').done()

# ---- text ------------------------------------------------------------------
F('INC/STRBLT.INC').r(237,237,'	localV	ss_save_area,16\n	localV	color_table,64		; for btext.asm','ss_save_area').done()
F('BUILDSTR.ASM').r(2577,2577,'''        mov     ss_draw,bx
	lea	ax,color_table
	call	board_text_table	; in btext.asm''','mov ss_draw,bx')\
 .r(204,204,'        externW color_output_table_286      ; in SMARTPRO.ASM\n	externNP board_text_table','color_output_table_286').r(180,180,'JAK_TEXT	EQU	0','JAK_TEXT').done()
F('STRBLT.ASM').r(3096,3096,"	arg	lp_draw_mode 		; it translates the colors itself",'xlate_draw_mode')\
 .r(3034,3036,None,'IS_DEVICE').r(2411,2415,None,'IS_DEVICE','@@:').done()

F('SMARTPRO.ASM').r(2166,2167,'        dw      board_text_transp\n        dw      board_text_opaque','pcolor_transp_output_286','pcolor_opaque_output_286')\
 .r(2160,2161,'        dw      board_text_transp\n        dw      board_text_opaque','pcolor_transp_output_286','pcolor_opaque_output_286')\
 .r(2158,2158,'	externNP board_text_transp	; in btext.asm\n	externNP board_text_opaque\n	public color_output_table_286','public color_output_table_286').done()

# ---- points, runs, lines ---------------------------------------------------
F('PIXEL.ASM').r(299,299,"pixel_device:\n        mov     ax,y                    ; Need Y coordinate a few times",'mov ax,y')\
 .r(249,281,"""
        lds     si,lp_device            ; --> physical device
        assumes ds,nothing
        jmp     pixel_device            ; from here on a huge bitmap""",'MEMORY_WIDTH','pixel_70').done()
F('SCANLR.ASM').r(224,224,"scan_device:\n	mov	ax,y			; Get starting Y coordinate",'mov ax,y')\
 .r(187,202,'	jmp	scan_device		; from here on a huge bitmap','mov ax,y','scan_80').done()
F('SCANLINE.ASM').r(932,932,None,'sl216.inc').r(14,14,'THE216	EQU	0','THE216').done()

p=F('POLYLINE.ASM')
p.r(1735,1778,None,None,'dec_bank_select')
p.r(1697,1700,None,'TempBank','SET_BANK')
p.r(1538,1641,None,'TYPE_IS_DEV','dl_exit')     # with 1534..1536 below
p.r(1534,1536,None,'StyleAdvOrBypass','dl_jmpexit')
p.r(1470,1471,None,'TYPE_IS_DEV','save_vars').r(1409,1447,None,'calculate_for_screen','TempCurBit')
p.r(1355,1356,None,'TYPE_IS_DEV','calculate_for_screen')
p.r(735,737,"ifdef   EXCLUSION\n	cmp	is_screen,0\n	je	@F\n        call    unexclude_far              ; remove any exclusion area\n@@:\nendif",'EXCLUSION','endif')
p.r(654,656,"ifdef   EXCLUSION\n	cmp	is_screen,0\n	je	@F\n        call    exclude_far             ; exclude the scan from the screen\n@@:\nendif",'EXCLUSION','endif')
p.r(620,620,"""
        mov     wScans,cx                   ; no of scan lines per segment
	mov	ax,cx			    ; first byte of the last scan line
	dec	ax			    ;  of a segment: from there on the
	mul	NextScan		    ;  next line is in the next segment
	mov	LastScan,ax""",'mov wScans,cx')
p.r(604,609,"	mov	cx,[si].bmSegmentIndex	    ; is it a huge bitmap",'bmSegmentIndex','skip_set_size')
p.r(600,600,"        mov     wScans,0ffffh               ; assume 64k scan lines!\n	mov	LastScan,0ffffh",'0ffffh')
p.r(573,574,"	mov	is_screen,1",'TYPE_IS_DEV',';')
p.r(562,562,"	mov	DeviceFlags,0\n	mov	is_screen,0",'DeviceFlags,0')
p.r(500,501,"	localB	is_screen		; non-zero: the cursor is excluded\n	localW	LastScan		; offset of the last scan of a segment",'bank_select','TempBank')
p.r(251,251,None,'bank_select_byte').done()
p=None

y=F('PLYBITM8.ASM')
y.r(548,597,None,None,'SetCurrentBankDL')
y.r(529,537,None,'TYPE_IS_DEV','@@:')
y.r(495,506,"""
	cmp	di,LastScan
	jae	@F
	add	di,si
	ret
@@:
	add	di,si""",'add di,si','@@:')
y.r(455,465,None,'TYPE_IS_DEV','ret').r(408,438,None,'TYPE_IS_DEV')
y.r(380,390,"	add	di,si",'TYPE_IS_DEV','ret')
y.r(371,372,"	cmp	di,LastScan\n	jae	Bm8_Diag_incbank\n	add	di,si",'add di,si','incbank')
y.r(333,363,None,'TYPE_IS_DEV')
y.r(233,243,None,'TYPE_IS_DEV','ret').r(188,217,None,'TYPE_IS_DEV')
y.r(162,172,"		add	di,si",'TYPE_IS_DEV','ret')
y.r(154,155,"		cmp	di,LastScan\n		jae	bm8_ny_incbank\n		add	di,si",'add di,si','incbank')
y.r(117,147,None,'TYPE_IS_DEV').done()
s=F('POLYSTYL.ASM')
s.r(577,590,None,'TYPE_IS_DEV').r(419,432,None,'TYPE_IS_DEV')
s.r(98,99,"	mov	ax,di		; Numerator = remaining bank in dir of move\n	add	ax,FillBytes	;  = 64k - filler bytes - current offset - 1\n	not	ax		;  (at the first point of a line it was 1 too many)",'mov ax,di','neg ax')
s.r(102,103,"	neg	si		; Absolute delta_di\n	mov	ax,di		; Numerator = current bank offset",'neg si','neg ax').done()

# ---- device independent bitmaps --------------------------------------------
F('RLD.ASM').r(740,749,None,'next_scan_device','ret')\
 .r(522,535,"        or      BltFlags,RLE_DEVICE         ; mark the fact it is the device",'next_scan_device','rle_init_success')\
 .r(218,218,None,'cur_bank').done()
d=F('DISCREEN.ASM')
d.r(1290,1393,None,None,'.286')
d.r(658,664,"""
        sub     di,xExt                 ; we map top to bottom
	sub	di,next_screen_scan	; we map top to bottom
	jnc	new_scan_in_bank
	sub	di,screen_fill		; into the segment before
	mov	ax,es
	sub	ax,__AHINCR
	mov	es,ax""",'sub di,xExt','SET_BANK')
d.r(571,582,'        errn$   special_case286\nspecial_case286:','WF_CPU286','special_case286')
d.r(485,496,"""
        mov     ax,DstY                 ; get the Y origin (top scan)
	add	ax,yExt			; start from bottom
	dec	ax
	push	ds
	lds	si,lpPDevice
	mov	bx,[si].bmFillBytes
	mov	screen_fill,bx
	mov	bx,[si].bmScanSegment
	mov	cx,[si].bmSegmentIndex
	pop	ds
	mov	dx,lp_screen.sel
@@:	cmp	ax,bx			; the segment this scan is in
	jb	@F
	sub	ax,bx
	add	dx,cx
	jmp	@B
@@:	mov	lp_screen.sel,dx
	mul	next_screen_scan	; no of bytes in a scan
        add     ax,DstX
        add     ax,lp_screen.off        ; this is the start offset
        mov     lp_screen.off,ax        ; save it""",'mov ax,DstY','SET_BANK')
d.r(305,313,"""
        mov     bl,bptr es:[di].bkColor     ; get BkColor
        smov    es,DataBASE
        assumes es,Data
        cmp     PaletteModified,0FFh        ; are we in background mode?
        jne     discreen_not_background     ; no, nothing to do
        xor     bh,bh                       ; yes, BkColor goes through the
        mov     bl,PaletteTranslationTable[bx]  ; translate table
        assumes es,nothing""",'mov bl','es,nothing')
d.r(247,247,'	localW	screen_fill		; filler bytes of a segment of the screen','bank_select').done()

x=F('STRETCH.ASM')
x.r(1499,1503,'''        mov     bl,bptr [si].bkColor
	test	gl_flag0,F0_DST_IS_DEV		; in a bitmap it stays what it is
	jz	stretch_init_bk_color
	mov	es,[_cstods]
        assumes es,Data
        xor     bh,bh
        mov     bl,es:PaletteTranslationTable[bx]
stretch_init_bk_color:''','mov es,[_cstods]','PaletteTranslationTable')
x.r(1464,1464,'''        jne     stretch_init_no_xlat    ;   nope
        mov     al,gl_flag0             ; from the screen to itself, or from
        and     al,F0_SRC_AND_DST_DEV   ;  bitmap to bitmap: no translation
        jz      stretch_init_no_xlat
        cmp     al,F0_SRC_AND_DST_DEV
        je      stretch_init_no_xlat''','stretch_init_no_xlat')
x.r(1624,1632,'        jmp     short map_memory        ; the screen is one, too','bmWidthBytes','ret')
x.r(1573,1573,None,'src_bank').r(1560,1560,None,'dst_bank')
x.r(1535,1535,'        and     bl,RD_DIB','RD_DEV').r(1531,1531,'        and     bl,RD_DIB+RD_TRANS','RD_DEV')
x.r(1525,1525,'        and     bl,RD_DIB','RD_DEV').r(1521,1521,'        and     bl,RD_DIB+RD_XLAT','RD_DEV')
x.r(1056,1056,'        mul     dupX','mul dupY')
x.r(939,941,'''next_dst_scan_bitmap_dec_wrap:
        cmp     clipYE,0
        jz      next_dst_scan_bitmap_exit''','next_dst_scan_bitmap_dec_wrap','exit').r(933,933,'next_dst_scan_bitmap_dec:\n	dec	clipYE','dec:')
x.r(924,926,'''next_dst_scan_bitmap_inc_wrap:
        cmp     clipYE,0
        jz      next_dst_scan_bitmap_exit''','next_dst_scan_bitmap_inc_wrap','exit').r(915,915,'next_dst_scan_bitmap_inc:\n	dec	clipYE			; scans still to write','inc:')
x.r(825,825,'next_src_scan_bitmap_dec_wrap:\n	cmp	ret_scans,1\n	je	next_src_scan_bitmap_exit','dec_wrap').r(810,810,'next_src_scan_bitmap_inc_wrap:\n	cmp	ret_scans,1		; this was the only one\n	je	next_src_scan_bitmap_exit','inc_wrap')
x.r(887,908,None,'next_dst_scan_device PROC','ENDP').r(773,794,None,'next_src_scan_device PROC','ENDP')
for l,n in (118,'next_dst_scan_bitmap_dec'),(114,'next_dst_scan_bitmap_inc'),(109,'next_src_scan_bitmap_dec'),(105,'next_src_scan_bitmap_inc'):
    x.r(l,l,'	dw	'+n,n.replace('bitmap','device'))
x.r(713,717,None,'F0_SRC_IS_DEV','@@:').r(678,682,None,'F0_SRC_IS_DEV','@@:')
x.r(517,521,None,'F0_DST_IS_DEV','@@:').r(471,475,None,'F0_DST_IS_DEV','@@:')
x.r(185,186,None,'src_bank','dst_bank').done()

# ---- colors of windows as with the VGA driver: dark blue title bars, white desktop of programs ----
for d,o in ('RES31',0),('RES96',2):
    c=F(f'../{d}/CONFIG.ASM')
    for l,n,v in (34,'Desktop','192,192,192'),(35,'ActiveCaption','000,000,128'),(42,'CaptionText','255,255,255'),\
                 (45,'AppWorkspace','255,255,255'),(46,'HiliteBk','000,000,128'),(47,'HiliteText','255,255,255'):
        c.r(l+o,l+o,f'        RGB {v}     ;clr{n}',';clr'+n)
    c.done()

# ---- the second set of pictures --------------------------------------------
import subprocess
subprocess.run([sys.executable,HERE+'/look.py',T+'/RESV'],check=True)
q=T+'/RES31/DRV256.RC'; s=open(q,encoding='latin1',newline='').read(); k='#include "v731vga.rcv"'; assert s.count(k)==1
open(q,'w',encoding='latin1',newline='').write(s.replace(k,open(T+'/RESV/LOOK.RC',newline='').read()+'\r\n'+k))

# ---- link ------------------------------------------------------------------
m=T+'/MAK/LNKCMD'; s=open(m,encoding='latin1',newline='').read()
for o in 'blt216 bltstos bltpat vgautil hwcurs vgastate bs216 swcurs'.split():
    n=re.sub(r'(?m)^'+o+r'\.obj( \+)? *\r?\n','',s); assert n!=s,o; s=n
s=re.sub(r'3xswitch\.obj *\+','3xswitch.obj + \r\nboard.obj + \r\nbcursor.obj + \r\nfastblt.obj + \r\nbtext.obj',s); open(m,'w',encoding='latin1',newline='').write(s)
m=T+'/MAK/V7256.DEF'; s=open(m,encoding='latin1',newline='').read()
s=s.replace("Multi-resolution 256 color driver.","286 on Tang Nano 20K, 640x480, 256 colors")
s=re.sub(r' *__A000 *= KERNEL\.174',"    __F000h                     = KERNEL.194\r\n    AllocSelectorArray          = KERNEL.206\r\n    SetSelectorBase             = KERNEL.187\r\n    SetSelectorLimit            = KERNEL.189",s)
open(m,'w',encoding='latin1',newline='').write(s)
