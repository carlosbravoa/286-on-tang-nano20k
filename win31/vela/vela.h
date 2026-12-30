/* vela.h - Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "velahook.h"
#undef NULL
#define NULL 0                                  /* for handles too */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;

/* icons.c: icons of 16 x 16 points, in one long bitmap */
#define NSLOT 200
#define SLOT_WIN 0                              /* 32 for the windows */
#define SLOT_ART 32                             /* 16 of our own, in the order of art.h */
#define SLOT_GRP 48                             /* the rest for the program groups */
enum { ART_LOGO = SLOT_ART, ART_PROGRAMS, ART_FILES, ART_SETTINGS, ART_HELP, ART_RUN, ART_OFF, ART_WINDOW, ART_GROUP };
BOOL icons_open(void); void icons_close(void);
void icon_draw(HDC dc, int slot, int x, int y);
void icon_from_handle(int slot, HICON icon);
void icon_from_group(int slot, u8 FAR *hidden, u8 FAR *colour, int planes, int bits);

/* menu.c */
#define M_LINE 1
#define M_SUB  2
#define M_GREY 4
#define M_MARK 8                                /* with a check mark */
#define MAX_ITEMS 64
#define MAX_TEXT 40
typedef struct { char text[MAX_TEXT]; int id, icon; u8 flags; } Item;
typedef struct { Item item[MAX_ITEMS]; int n, sel, w, h, row, cols, colw, per, banner; HWND win; RECT r; } Menu;
void menu_add(Menu *m, char FAR *text, int icon, int id, int flags);
int  menu_track(HWND owner, int id, int x, int y);      /* its lower left corner; what was chosen, or 0 */
void menu_cancel(void);
BOOL menu_init(void); void menu_close(void);
void fill_menu(Menu *m, int id);                /* vela.c: what is in the menu with that number */

/* groups.c */
#define ID_GROUP 1000                           /* + group: its menu */
#define ID_ITEM  2000                           /* + group * MAX_ITEMS + item */
void groups_menu(Menu *m); void group_menu(Menu *m, int g); void group_run(int id);

/* vela.c */
extern HINSTANCE inst; extern HWND bar; extern HFONT plain, bold; extern int cx_screen, cy_screen;
char *text(int id);
void copy(char FAR *to, char FAR *from, int most);
void run(char FAR *line, char FAR *dir, int show);
void draw_box(HDC dc, int x, int y, int w, int h, int down);     /* two lines of light and shadow */
void draw_text(HDC dc, char FAR *s, int x, int y, int w);        /* cut to w points */
