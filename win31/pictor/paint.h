/* paint.h - what the parts of Pictor share
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   These parts are compiled twice: for Windows 3.1 on a 286 (Open Watcom, 16 bits, medium model: near data unless
   FAR is said) and, with -DHOST, for the tests on Linux.  An int has 16 bits in one and 32 in the other. */
#ifndef PAINT_H
#define PAINT_H
#include <string.h>
#include <stdlib.h>

#ifndef IMAGE_H                         /* Iris's image.h, for its readers, has these too */
typedef unsigned char u8;
#ifdef HOST
typedef unsigned short u16; typedef short i16; typedef unsigned int u32; typedef int i32;
#define FAR
#define fmemcpy memcpy
#define fmemset memset
#define UMUL(a,b) ((u32)(u16)(a) * (u16)(b))
#else
#include <windows.h>
typedef unsigned short u16; typedef short i16; typedef unsigned long u32; typedef long i32;
#define fmemcpy _fmemcpy
#define fmemset _fmemset
u32 UMUL(u16 a, u16 b);
#pragma aux UMUL = "mul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
#endif
#endif
#ifdef HOST
#define HOT
#define IMUL(a,b) ((i32)(i16)(a) * (i16)(b))
#else
#include <i86.h>
#undef NULL
#define NULL 0
#define HOT __far __cdecl
i32 IMUL(i16 a, i16 b);
#pragma aux IMUL = "imul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
#endif
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))

/* ---- memory ---- */
void FAR *mem_get(u16 size);            /* NULL if there is none; contents undefined */
void mem_free(void FAR *p);

/* ---- the picture: layers of tiles ----
   A tile has 64 x 64 points of 4 bytes: red, green, blue, each already multiplied by the fourth, how much it covers.
   So a point is at y << 8 | x << 2.  Where nothing has been painted there is no tile: NULL.
   Colours never are more than the cover; every operation keeps it so. */
#define TS 64
#define TCOLS 32
#define TROWS 32
#define NT (TCOLS * TROWS)
#define MAX_W 2000                      /* in 1/16 of a point it has to go into 16 bits, with a little on both sides */
#define MAX_H 2000
#define OUT_LOW (-4000)                 /* the limits of a place in 1/16 */
#define OUT_HIGH 32000
#define TILE_BYTES 16384u
#define LAYERS 12
typedef u8 FAR *Tile;
typedef Tile FAR *Map;                  /* NT of them, a row of TCOLS after the other */
#define T_AT(x,y) (((y) >> 6) * TCOLS + ((x) >> 6))

enum { M_NORMAL, M_MULTIPLY, M_SCREEN, MODES };
typedef struct { char name[20]; u8 used, op, mode, vis; } Props;
typedef struct {
    u16 w, h;
    u8  paper, rgb[3];                  /* 0: there is nothing under the layers; 1: this colour */
    u8  n, cur;                         /* layers; the one that is worked on, a place in order */
    u8  order[LAYERS];                  /* their slots, from below */
    Props p[LAYERS];                    /* by slot */
} Meta;
extern Meta doc;
extern Map  grid[LAYERS];               /* by slot */
#define CUR_SLOT (doc.order[doc.cur])

int  doc_init(void);                    /* once, 0 if there is no memory */
int  doc_new(u16 w, u16 h, u8 paper, u8 r, u8 g, u8 b);         /* one empty layer; forgets everything */
int  layer_add(const char *name);       /* over the current one, inside a step; its place, or -1 */
void layer_remove(u8 place);            /* inside a step */
int  layer_first(void);                 /* when there is none, after reading */
void forget_steps(void);                /* what was done cannot be undone */

/* ---- steps that can be undone.  A change of the picture goes between step_begin and step_end ---- */
extern u8 no_memory;                    /* something could not be done; whoever tells the user clears it */
void step_begin(void);
Tile touch(u8 slot, u16 t);             /* the tile, to be written; what it was is kept.  NULL: no memory */
Tile before(u8 slot, u16 t);            /* as it was when the step began */
void replace(u8 slot, u16 t, Tile p);   /* another tile, or none */
Tile tile_new(void); void tile_free(Tile t);
void step_end(void);
void step_cancel(void);                 /* as if it had not begun */
int  undo(void); int redo(void);        /* 0: there is nothing */
u8   can_undo(void); u8 can_redo(void);
void touched_area(u16 *x0, u16 *y0, u16 *x1, u16 *y1);          /* of the last undo or redo; everything if the layers changed */

/* ---- 8 bits a point, in tiles of 4096: what is selected, or what a brush has covered ---- */
int  mask_make(Map *m); void mask_clear(Map m); Tile mask_tile(Map m, u16 t);
extern Map sel; extern u8 sel_on;       /* the selection; no tile: nothing of it */

/* ---- colours on a row ---- */
extern u8 FAR *mul;                     /* 65536 bytes: mul[a << 8 | b] = a * b / 255 */
extern u8 line[TCOLS * TS * 3 + 8];
void compose(u16 y, u16 x, u16 n);      /* the picture as it is seen, into line: 3 bytes a point */
extern u8 cov[TS + 8], four[TS * 4 + 8];
void paint_row(u8 slot, u16 y, u16 x, u16 n, const u8 *rgb, u8 erase);   /* n <= 64, in one tile: the colour through cov, over what was before the step */
void over_row(u8 slot, u16 y, u16 x, u16 n);    /* n <= 64, in one tile: four over what is there now, as far as is selected */
void point(u16 x, u16 y, u8 *rgb);      /* the colour that is seen there */

/* hot.asm, or hotc.c.  Near pointers are to DGROUP */
void HOT h_over(u8 *dst, u8 FAR *src, u16 n);                 /* 4 bytes over 3 */
void HOT h_over4(u8 FAR *dst, u8 *src, u16 n);                /* 4 bytes over 4 */
void HOT h_scale(u8 *dst, u8 FAR *src, u16 n, u16 by);        /* 4 bytes, all multiplied */
u16  HOT h_most(u8 FAR *mask, u8 *tip, u8 *act, u16 n);       /* the mask becomes the greater; act: its new value where it did, else 0; how many did */
void HOT h_paint(u8 FAR *dst, u8 *was, u8 *act, u16 n, const u8 *rgb);        /* where act is not 0: the colour over was */
void HOT h_by(u8 *act, u8 FAR *m, u16 n);                     /* act times m */
void HOT h_like(u8 *rgb, u8 FAR *out, u16 n, const u8 *seed, u16 tol);   /* 255 where no part differs by more than tol, else 255 less the difference */
u16  HOT h_run(u8 FAR *p, u16 v, u16 n);                         /* how many are v, from p on */
u16  HOT h_back(u8 FAR *p, u16 v, u16 n);                        /* and from p back */
void HOT h_box(u8 FAR *p, u16 n, u16 step, u16 r, u16 by);       /* the mean of 2r + 1; by: 65536 / (2r + 1) */
void HOT h_mix(u8 FAR *o, u8 *a, u8 *b, u16 n, u16 f);           /* between a and b: f parts in 255 of b */
void HOT h_dither(u8 *rgb, u8 FAR *out, u16 n, u8 *pages);    /* 3 bytes to one: tables of dith; pages: of 8 points */

/* ---- brushes (brush.c).  Places are in 1/16 of a point ---- */
typedef struct { u8 size, hard, op, flow; } Brush;              /* 1 to 100 points; the rest 0 to 255.  flow: 0, or how much an airbrush gives */
#define MAX_SIZE 100
extern int dx0, dy0, dx1, dy1;          /* what has changed since dirty_none */
void dirty_none(void); void dirty(int x0, int y0, int x1, int y1);
int  brush_init(void);
void stroke_begin(const Brush *b, const u8 *rgb, u8 erase, u8 mirror, i16 x, i16 y);    /* begins a step.  mirror: 1 left and right, 2 up and down */
void stroke_to(i16 x, i16 y);           /* smooth through the points */
void stroke_line(i16 x, i16 y);         /* straight */
void stroke_more(void);                 /* the airbrush stays where it is */
void stroke_end(void);

void outline(u8 round, int x0, int y0, int x1, int y1, const Brush *b, const u8 *rgb);   /* a rectangle or an ellipse with a brush */

/* ---- areas (area.c): each is a step ---- */
void fill_at(u16 x, u16 y, const u8 *rgb, u8 op, u8 tolerance);
void fill_rect(int x0, int y0, int x1, int y1, const u8 *rgb, u8 op);
void fill_ellipse(int x0, int y0, int x1, int y1, const u8 *rgb, u8 op);
enum { G_LINEAR, G_RADIAL };
void gradient(int x0, int y0, int x1, int y1, u8 kind, const u8 *from, const u8 *to, u8 op);    /* to NULL: to nothing */
void merge_down(void);                  /* the current layer into the one below */
void clear_layer(void);                 /* what is selected of it, or all */

/* ---- edit.c ---- */
enum { S_NEW, S_ADD, S_TAKE };
extern Map done; int find_like(u16 x, u16 y, u8 tolerance);     /* area.c: into done, which has to be cleared */
void sel_none(void); void sel_invert(void); u8 sel_box(int *x0, int *y0, int *x1, int *y1);
void sel_rect(int x0, int y0, int x1, int y1, u8 how); void sel_ellipse(int x0, int y0, int x1, int y1, u8 how);
void sel_lasso(i16 FAR *p, u16 n, u8 how); void sel_like(u16 x, u16 y, u8 tolerance, u8 how);
void move_by(int dx, int dy);
extern Map clip; extern u16 clip_w, clip_h;
int  copy_sel(u8 merged); int paste_at(int x, int y, const char *name);
void flat_row(u16 y, u16 x, u16 n);     /* everything that is seen, with its cover, into four; in one tile */
void blend4(u8 FAR *d, u8 *s, u16 n, u8 mode);          /* area.c */
enum { T_SHIFT, T_FLIP_H, T_FLIP_V, T_HALF, T_RIGHT, T_LEFT, T_SCALE };
void transform_layer(u8 slot, u8 kind, u16 nw, u16 nh, int ox, int oy);
int  transform(u8 kind, u16 nw, u16 nh, int ox, int oy);        /* T_SHIFT: also to cut, or a larger paper */
enum { A_TABLE, A_MATRIX };
void adjust(u8 kind, const u8 *table, const i16 *matrix);
int  blur(u8 r, u8 sharpen);
int  working(u16 at, u16 of);           /* the window's: shows how far it is; 1 to stop.  Then no_memory is 2 */

/* ---- the window (view.c): 256 colours, 216 of them a cube ---- */
#define V_BLOCKS 26
#define OUTSIDE 216                     /* the grey around the picture */
#define DARKER 217                      /* lines between the points when they are large */
extern u8 FAR *dith;                    /* 64 x 3 pages of 256 */
extern u8 FAR *vb[V_BLOCKS];            /* the window's points; as a DIB: in each block the last row comes first */
extern u16 vw, vh, vstride, vrpb;       /* size, bytes in a row, rows in a block */
extern i16 vx, vy;                      /* the point of the picture at the corner, times zoom if it is enlarged */
extern i16 zoom;                        /* 2: twice as large; -2: half; 1 */
int  view_init(u8 levels);              /* 6: the cube; 2: a screen of 16 colours */
int  view_size(u16 w, u16 h);
void view_fix(void);                    /* the picture in the middle if it is small, and not away from the window */
void view_draw(int x0, int y0, int x1, int y1);
void to_doc(int x, int y, i16 *dx, i16 *dy);    /* window to picture, in 1/16 */
void to_view(int x, int y, int *wx, int *wy);   /* the corner of a point */
u8 FAR *view_row(u16 y);
void view_shift(int dx, int dy);        /* by steps of 8: what is seen moves so far; the rest is to be drawn */
void dither_row(u8 *rgb, u8 FAR *out, u16 n, u16 x, u16 y);      /* 3 bytes a point to the 216 colours, at that place of the pattern */
#endif
