/* folio.h - the window of Folio.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#define ENGLISH 100
#define SPANISH 200
/* menu */
#define M_NEW 1001
#define M_OPEN 1002
#define M_SAVE 1003
#define M_SAVEAS 1004
#define M_PDF 1005
#define M_PAGE 1006
#define M_PREVIEW 1007
#define M_PRINT 1008
#define M_EXIT 1009
#define M_LAST 1010
#define E_UNDO 1021
#define E_REDO 1022
#define E_CUT 1023
#define E_COPY 1024
#define E_PASTE 1025
#define E_PLAINPASTE 1026
#define E_CLEAR 1027
#define E_ALL 1028
#define E_FIND 1029
#define E_NEXT 1030
#define E_REPLACE 1031
#define E_GOTO 1032
#define F_FONT 1041
#define F_PARA 1042
#define F_BOLD 1043
#define F_ITALIC 1044
#define F_UNDER 1045
#define F_STRIKE 1046
#define F_SUPER 1047
#define F_SUB 1048
#define F_PLAIN 1049
#define F_ALIGN 1050
#define F_BULLET 1054
#define F_NUMBER 1055
#define F_STYLE 1056
#define F_LINE1 1061
#define F_LINE15 1062
#define F_LINE2 1063
#define F_LARGER 1064
#define F_SMALLER 1065
#define F_IN 1066
#define F_OUT 1067
#define I_BREAK 1071
#define I_DATE 1072
#define I_TIME 1073
#define I_CHAR 1074
#define V_ZOOM 1081
#define V_RULER 1086
#define V_BAR 1087
#define T_COUNT 1091
#define H_KEYS 1101
#define H_LANGUAGE 1102
#define H_ABOUT 1103
#define W_ESCAPE 1104
#define W_ENTER 1105
#define C_STYLE 1201
#define C_FONT 1202
#define C_SIZE 1203
/* dialogs, + language */
#define D_ABOUT 1
#define D_PARA 2
#define D_PAGE 3
#define D_CHAR 4
#define D_GOTO 5
#define D_ABORT 6
#define I_1 101
/* texts, + language */
#define T_NONAME 2
#define T_SAVEIT 3
#define T_MEMORY 4
#define T_CANTOPEN 5
#define T_CANTSAVE 6
#define T_FORMAT 7
#define T_DAMAGED 8
#define T_LOST 9
#define T_TABLES 10
#define T_PICTURES 11
#define T_OTHERS 12
#define T_FILTER 13
#define T_SAVEFILTER 14
#define T_PDFFILTER 15
#define T_NOTFOUND 16
#define T_COUNTED 17
#define T_PAGEOF 18
#define T_RECOVER 19
#define T_KEYS 20
#define T_KEYS2 21
#define T_REPLACED 22
#define T_BUSY 23
#define T_NOPRINTER 24
#define T_PLAINLOSES 25
#define T_PRINTING 26
#define T_KEYS3 27
#define T_SIGNS 28
#define T_MARKLOSES 29
#define T_STYLE 30
#define T_WORDS 36

#ifndef RC_INVOKED
#include "text.h"
#include "lay.h"
extern HINSTANCE inst; extern HWND frame, paper, bar, ruler, status; extern int lang;
char *text(int id);
extern Pos at, mark; extern Look now; extern u8 now_set;                /* caret, the other end of what is selected, how the next letter looks if it was said */
extern u16 zoom; extern int hx, vw, vh;         /* in %; how far to the right; size of the paper's window */
#define GUTTER 14
#define PX(t) ((int)UDIV(UMUL((u16)(t), zoom) + 750, 1500))            /* t: 0 to 23000 twips */

/* view.c */
void view_all(void);                            /* everything again: another zoom, other fonts, another document */
void view_update(void);                         /* what has changed */
void view_paint(HWND w);
void view_scroll(long dy);
void view_show(u8 middle);                      /* the caret has to be seen */
void view_caret(void);
Pos  view_hit(int x, int y);
void view_bars(void);
Pos  by_line(Pos p, int d, int x); int caret_x(Pos p); Pos line_end(Pos p, u8 end);
void view_top(u16 p, u16 line); u16 view_last(void);
void fonts_forget(void); u16 line_page(void);          /* the page the caret is on */
typedef struct { Look l; u8 z; HFONT h; int asc, desc, dn; u8 wid[256]; } Screen;
Screen *screen_font(Look l);
int  text_width(void);

/* bar.c */
#define BAR_H 28
#define RULER_H 20
#define STATUS_H 20
void bar_create(void); void bar_state(void); void bar_language(void); void bar_fonts(void);
long FAR PASCAL __export bar_proc(HWND w, UINT m, WPARAM a, LPARAM b);
long FAR PASCAL __export ruler_proc(HWND w, UINT m, WPARAM a, LPARAM b);
long FAR PASCAL __export status_proc(HWND w, UINT m, WPARAM a, LPARAM b);
void say(const char *s); void bar_words(void); u8 bar_idle(void); void bar_forget(void); u8 bar_key(MSG *m);
extern u8 inches;

/* folio.c */
void command(int id); void arrange(void); void selection(Pos *a, Pos *b);
#define SELECTED (at.p != mark.p || at.i != mark.i)
void set_look(Look mask, Look be); void set_props(void (*f)(Props FAR *p)); void set_style(u8 s); Look look_now(void);
void after(void);                               /* a change: shows it */
int  dialog(int id, DLGPROC f); void centre(HWND d); HCURSOR busy(void);
extern u8 printing;

/* print.c */
void print_document(void); void preview(void); void preview_close(void); u8 previewing(void);
long FAR PASCAL __export preview_proc(HWND w, UINT m, WPARAM a, LPARAM b);
#endif
