/* image.h - what the parts of Iris that read pictures share
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   These parts are compiled twice: for Windows 3.1 on a 286 (Open Watcom, 16 bits, medium model: near data
   unless __far is said) and, with -DHOST, for the tests on Linux.  An int has 16 bits in one and 32 in the
   other: use the types below, and cast before a product or a shift that needs 32 bits. */
#ifndef IMAGE_H
#define IMAGE_H
#include <setjmp.h>
#include <string.h>
#include <stdlib.h>

typedef unsigned char u8;
#ifdef HOST
typedef unsigned short u16; typedef short i16; typedef unsigned int u32; typedef int i32;
#define FAR
#define NEAR
#define fmemcpy memcpy
#define fmemset memset
#else
#include <windows.h>
typedef unsigned short u16; typedef short i16; typedef unsigned long u32; typedef long i32;
#undef NEAR
#define NEAR __near                     /* a function that only its own file calls */
#define fmemcpy _fmemcpy
#define fmemset _fmemset
#endif

/* products of 16 x 16 bits: one instruction, but the compiler calls a routine for them if it is not told */
#ifdef HOST
#define MULH(a,b) ((i16)(((i32)(i16)(a) * (i16)(b)) >> 16))
#define UMULH(a,b) ((u16)(((u32)(u16)(a) * (u16)(b)) >> 16))
#define UMUL(a,b) ((u32)(u16)(a) * (u16)(b))
#define DEQ(v,q) ((i16)(((i32)(i16)(v) * (i16)(q) + 4) >> 3))   /* five bits after the point: two stay */
#else
i16 MULH(i16 a, i16 b);
#pragma aux MULH = "imul dx" parm [ax] [dx] value [dx] modify exact [ax dx] nomemory;
u16 UMULH(u16 a, u16 b);
#pragma aux UMULH = "mul dx" parm [ax] [dx] value [dx] modify exact [ax dx] nomemory;
u32 UMUL(u16 a, u16 b);
#pragma aux UMUL = "mul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
i16 DEQ(i16 v, i16 q);
#pragma aux DEQ = "imul dx" "add ax,4" "adc dx,0" "shr ax,3" "shl dl,5" "or ah,dl" parm [ax] [dx] value [ax] modify exact [ax dx] nomemory;
struct huff;
/* hot.asm */
u8   __far __cdecl h_block(struct huff *dc, struct huff *ac, i16 *q, i16 *pred);
void __far __cdecl h_filter(u16 kind, u8 FAR *p, u8 FAR *up, u16 n, u16 bpp);
u16  __far __cdecl h_inflate(u16 bytes);
void __far __cdecl h_count(u8 FAR *p, u16 FAR *counts, u16 n, u16 step);
void __far __cdecl h_bins(u16 FAR *cell, u16 FAR *count, u16 n);
u16  __far __cdecl h_split(u16 FAR *cell, u16 FAR *count, u16 n, u16 mask, u16 top);
void __far __cdecl h_map(u8 FAR *s, u16 w, i16 dir);
u16  __far __cdecl h_lo(u16 FAR *table, u16 r, u16 g, u16 b, u16 n);
void __far __cdecl h_cand(u16 who, u16 *rg, u16 *b);
void __far __cdecl h_chroma(u8 FAR *cb, u8 FAR *cr, u16 n);
void __far __cdecl h_ycc(u8 FAR *y, u8 FAR *rgb, u16 n, u16 two);
void __far __cdecl h_narrow(u8 FAR *s, u8 FAR *d, u16 w);
void __far __cdecl h_sum(u8 FAR *s, u16 FAR *acc, u16 n, u16 more);
void __far __cdecl h_mean(u16 FAR *acc, u8 FAR *d, u16 n, u16 rows);
#endif

/* ---- errors: the readers do not return them, they jump out ---- */
enum { OK, E_OPEN, E_FORMAT, E_MEMORY, E_DATA, E_SIZE, E_STOP };
extern jmp_buf img_jmp;
void fail(int code);                    /* does not return */
void poll(void);                        /* now and then: lets Windows run, may fail(E_STOP) */

/* ---- memory of the picture that is being read: all of it goes at the end ---- */
void FAR *getmem(u16 size);             /* contents undefined; fails if there is none; 0 means 65536 */
void FAR *trymem(u16 size);             /* NULL if there is none */
u32  memleft(void);                     /* about how much there is */

/* ---- the file ---- */
#define IN_SIZE 6144
extern u8 in_buf[IN_SIZE], *in_ptr, *in_end;
extern u16 in_past;                     /* bytes asked for after the end of the file */
extern u32 in_size, in_done;            /* length; bytes before in_buf */
int  in_fill(void);                     /* the next byte, after reading more; 0 past the end */
#define GETC() (in_ptr < in_end ? *in_ptr++ : (u8)in_fill())
u16  get16be(void); u32 get32be(void); u16 get16le(void); u32 get32le(void);
void in_skip(u32 n);
void in_seek(u32 pos);

/* ---- a picture in blocks of less than 64 KB, each of whole rows ---- */
#define MAX_BLOCKS 320
typedef struct {
    u16 w, h, stride, rpb, blocks;      /* rpb: rows in a block */
    u8 FAR *b[MAX_BLOCKS];
} Grid;
#define MAX_WIDE 3071                   /* no picture is kept wider, so that a row of it can be near data */
extern Grid pic;                        /* what comes out of the readers: 3 bytes a point, red first */
u8 FAR *grid_row(Grid *g, u16 y);

/* ---- where the readers put their rows (scale.c) ---- */
extern u16 box_w, box_h;                /* the room there is for the picture on the screen */
extern u8  full_size;                   /* do not make it fit, as far as memory goes */
extern u8  orient;                      /* 1-8 as in EXIF; set before out_begin */
extern u16 src_w, src_h;                /* size of the picture in the file, after turning it */
extern u8  out_flip;                    /* the rows come from the last to the first */
extern u16 out_rows;                    /* rows that have come */
void out_target(u16 w, u16 h, u16 *tw, u16 *th);        /* size at which a picture of w x h will be kept */
void out_begin(u16 w, u16 h);           /* what will come */
void out_row(u8 FAR *rgb);              /* the next row; may be changed */
void out_some(u16 y, u16 x, u16 dx, u16 n, u8 FAR *rgb);        /* n points of row y, dx apart: interlaced pictures */
void out_end(void);
#ifdef WITH_ALPHA
extern u8 FAR *row_alpha;               /* how much the points that come cover, or NULL: all */
#endif

/* ---- the readers ---- */
void read_jpeg(void); void read_png(void); void read_gif(void); void read_bmp(void);
void read_picture(void);                /* looks at the first bytes */

/* ---- 256 colours (quant.c) ---- */
#define MAX_COLORS 236
extern u8  pal[256][3];
extern u16 pal_n;
void make_palette(u16 most);            /* the best colours for pic, at most so many */
void fixed_palette(const u8 *rgb, u16 n);
void map_begin(void);
void map_row(u8 FAR *rgb, u8 FAR *out, u16 w);  /* rows from the top; spreads the error */
#endif
