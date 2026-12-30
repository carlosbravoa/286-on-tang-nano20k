/* common.h - what the taskbar and the file windows share.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <windows.h>
#include <string.h>
#include <stdio.h>
#undef NULL
#define NULL 0                                  /* for handles too */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;

/* common.c */
extern HINSTANCE inst; extern HFONT plain, bold; extern int lang;       /* 0 English, 500 Spanish: the number of its first text */
char *text(int id);
void copy(char FAR *to, char FAR *from, int most);
int is_program(char *file); char *first_word(char FAR *command);
void paint_line(HDC dc, int x, int y, int w, int h, int gray);
void draw_box(HDC dc, int x, int y, int w, int h, int down);     /* two lines of light and shadow */
void draw_text(HDC dc, char FAR *s, int x, int y, int w);        /* cut to w points */
void fonts_open(void);

/* icons.c: icons of 16 x 16 points, in one long bitmap of NSLOT */
BOOL icons_open(void); void icons_close(void);
void icon_draw(HDC dc, int slot, int x, int y); void icon_grey(HDC dc, int slot, int x, int y);
void icon_from_handle(int slot, HICON icon);
void icon_from_group(int slot, u8 FAR *hidden, u8 FAR *colour, int planes, int bits);
