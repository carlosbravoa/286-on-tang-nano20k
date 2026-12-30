/* pictor.h - numbers of the menu, the tools and the texts; what the window files share
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#define M_NEW 10
#define M_OPEN 11
#define M_ADD 12
#define M_SAVE 13
#define M_SAVEAS 14
#define M_EXIT 15
#define M_UNDO 20
#define M_REDO 21
#define M_CUT 22
#define M_COPY 23
#define M_COPYALL 24
#define M_PASTE 25
#define M_CLEAR 26
#define M_ALL 27
#define M_NONE 28
#define M_INVERTSEL 29
#define M_SCALE 30
#define M_CROP 31
#define M_CANVAS 32
#define M_FLIPH 33
#define M_FLIPV 34
#define M_RIGHT 35
#define M_LEFT 36
#define M_HALF 37
#define L_NEW 40
#define L_TWICE 41
#define L_DELETE 42
#define L_UP 43
#define L_DOWN 44
#define L_MERGE 45
#define L_NAME 46
#define A_BRIGHT 50
#define A_HUE 51
#define A_INVERT 52
#define A_GREY 53
#define A_SEPIA 54
#define A_BLUR 55
#define A_SHARPEN 56
#define V_LARGER 60
#define V_SMALLER 61
#define V_ACTUAL 62
#define V_FIT 63
#define V_PANELS 64
#define H_LANGUAGE 70
#define H_KEYS 71
#define H_ABOUT 72
#define K_TOOL 100                      /* and the number of the tool */
#define K_LESS 130
#define K_MORE 131
#define K_SWAP 132
#define K_PLAIN 133
#define K_STRENGTH 140                  /* and 0 to 9 */

enum { BRUSH, PENCIL, AIR, ERASER, FILL, GRADIENT, LINE, RECTANGLE, ELLIPSE, TEXT, PICK, SEL_RECT, SEL_ELLIPSE, LASSO, WAND, MOVE, HAND, ZOOM, TOOLS };

/* menus, dialogs and texts: English, and Spanish after it */
#define ENGLISH 1000
#define SPANISH 2000
#define D_ABOUT 0
#define D_NEW 1
#define D_SIZE 2
#define D_BRIGHT 3
#define D_HUE 4
#define D_BLUR 5
#define D_TEXT 6
#define D_NAME 7
#define I_FIRST 101                     /* in the dialogs: numbers or scroll bars; and what they say */
#define I_SAYS 121
#define I_FONT 130
#define I_WHITE 131
#define I_COLOUR 132
#define I_CLEAR 133
#define I_KEEP 134
#define T_TOOL 0                        /* what each does */
#define T_ERROR 30
#define T_OPENS 40
#define T_SAVES 41
#define T_CHANGED 42
#define T_NONAME 43
#define T_FLAT 44
#define T_MEMORY 45
#define T_KEYS 46                       /* and 47 */
#define T_WORKING 48
#define T_LAYER 49
#define T_COPY 50
#define T_PASTED 51
#define T_EXISTS 52
#define T_NOTHING 53
#define T_SIZE 60                       /* labels of the panel */
#define T_HARD 61
#define T_OP 62
#define T_TOL 63
#define T_FILLED 64
#define T_ROUND 65
#define T_TONONE 66
#define T_MIRROR 67                     /* and 68, 69, 70 */
#define T_LAYERS 71
#define T_MODE 72                       /* and 73, 74 */

#ifndef RC_INVOKED
typedef struct { u8 size, hard, op; } Setting;
extern HINSTANCE inst; extern HWND frame, canvas, tools, side, status; extern HPALETTE hpal; extern u8 palettes;
extern u8 fg[3], bg[3], tool, tolerance, filled, round_, to_none, mirror, modified; extern Setting set[TOOLS];
extern struct dib_ { BITMAPINFOHEADER h; WORD c[512]; } bi;
char *text(int id);
void command(u16 id);
void choose_tool(u8 t);
void say(const char *s);                /* in the line below */
void show_all(void);                    /* the picture and the panels again */
void show_part(void);                   /* what has changed: dx0 to dy1 */
void over_hide(void);
HPALETTE colours_on(HDC dc); void colours_off(HDC dc, HPALETTE old);
int  colours_again(HWND w);
/* panel.c */
int  panel_init(HINSTANCE before);
void panel_place(int w, int h);         /* of the frame */
void panel_colour(void); void panel_options(void); void panel_layers(void); void panel_tools(void);
extern int left_w, right_w, below_h;
#endif
