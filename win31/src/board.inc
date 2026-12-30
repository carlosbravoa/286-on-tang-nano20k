;  board.inc - the 640x480x256 screen of the 286 computer on the Tang Nano 20K
;  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
;
;  The picture lies in one piece at the physical address 7B0000h, 640 bytes a
;  line.  The driver sees it as Windows sees a large bitmap in memory: some
;  selectors one after the other, each with a whole number of lines, so that
;  no line crosses from one selector to the next:
;       102 lines of 640 bytes = 65280 (FF00h) bytes, and 256 left over.

SCR_WIDTH	equ	640
SCR_HEIGHT	equ	480
SCR_PITCH	equ	640
SCR_SEG_LINES	equ	102			; lines a selector covers
SCR_SEG_BYTES	equ	0FF00h			; SCR_SEG_LINES * SCR_PITCH
SCR_SEG_FILL	equ	0100h			; 65536 - SCR_SEG_BYTES
SCR_SELECTORS	equ	5			; selectors the picture needs
SCR_SPARE	equ	27			; more of them for code that works
						;  out the address of a line
						;  below the screen, and draws
						;  only what is on it
SCR_BASE_HI	equ	007Bh			; the picture is at 7B0000h
