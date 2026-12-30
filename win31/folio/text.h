/* text.h - the document of Folio: paragraphs, how they look, undoing.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   All but the window is compiled twice: for Windows 3.1 on a 286 (Open Watcom, 16 bits, medium model: near data unless
   FAR is said) and, with -DHOST, for the tests on Linux.  An int has 16 bits in one and 32 in the other. */
#ifndef FOLIO_TEXT
#define FOLIO_TEXT
#include <string.h>
#include <stdlib.h>
typedef unsigned char u8; typedef signed char i8;
#ifdef HOST
typedef unsigned short u16; typedef short i16; typedef unsigned int u32; typedef int i32;
#define FAR
#define fmemcpy memcpy
#define fmemmove memmove
#define fmemset memset
#define fmemcmp memcmp
#define UMUL(a,b) ((u32)(u16)(a) * (u16)(b))
#define UDIV(a,b) ((u16)((u32)(a) / (u16)(b)))
#else
#include <windows.h>
#include <i86.h>
#undef NULL
#define NULL 0                                  /* also for handles */
typedef unsigned short u16; typedef short i16; typedef unsigned long u32; typedef long i32;
#define fmemcpy _fmemcpy
#define fmemmove _fmemmove
#define fmemset _fmemset
#define fmemcmp _fmemcmp
u32 UMUL(u16 a, u16 b);
#pragma aux UMUL = "mul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
u16 UDIV(u32 a, u16 b);                         /* only when the result fits */
#pragma aux UDIV = "div bx" parm [dx ax] [bx] value [ax] modify exact [ax dx] nomemory;
#endif
#define MIN(a,b) ((a) < (b) ? (a) : (b))
#define MAX(a,b) ((a) > (b) ? (a) : (b))

/* ---- how characters look: four bytes ---- */
typedef u32 Look;                               /* these four are for a Look in near memory: copy one out of a paragraph first */
#define FONT(l)   (((u8 *)&(l))[0])             /* number in fonts[] */
#define SIZE(l)   (((u8 *)&(l))[1])             /* in halves of a point */
#define FLAGS(l)  (((u8 *)&(l))[2])
#define COLOUR(l) (((u8 *)&(l))[3])             /* number in colours[]; 0: that of the window */
enum { BOLD = 1, ITALIC = 2, UNDER = 4, STRIKE = 8, SUPER = 16, SUB = 32 };
#define LOOK(f,s,g,c) ((u32)(f) | (u32)(s) << 8 | (u32)(g) << 16 | (u32)(c) << 24)
#define FONTS 32
#define COLOURS 64
extern char fonts[FONTS][32]; extern u8 nfonts;
extern u32 colours[COLOURS]; extern u8 ncolours;        /* red in the low byte, as Windows */
u8 font_of(const char *name);                   /* its number; a new one if it was not there */
u8 colour_of(u32 rgb);

/* ---- paragraphs.  Lengths are in twentieths of a point: 1440 in an inch ---- */
#pragma pack(1)
enum { LEFT, CENTRE, RIGHT, JUSTIFY };
enum { NORMAL, HEAD1, HEAD2, HEAD3, TITLE, STYLES };
enum { NO_LIST, BULLET, NUMBER };
#define TABS 8
#define PAGE_BEFORE 1
#define KEEP_NEXT 2
typedef struct { i16 left, right, first; u16 before, after, line; u8 align, style, list, level, flags, ntabs; u16 tab[TABS]; } Props;    /* line: 240 is one; tab: two high bits LEFT, CENTRE, RIGHT */
typedef struct { u8 size, bold; u16 before, after; } Shape; extern const Shape st_[STYLES];       /* how the styles look; size 0: that of the document */
typedef struct { u16 n; Look l; } Run;
typedef struct { u16 cap, step, len, nr; Look last; Props p; } Rec;     /* and after it nr runs and len characters.  last: of what would be typed in an empty one */
#pragma pack()
#define RUNS(r) ((Run FAR *)((r) + 1))
#define TEXT(r) ((u8 FAR *)(RUNS(r) + (r)->nr))
#define MAXTEXT 16000u                          /* in one paragraph */
#define MAXRUNS 2000u
#define NEWLINE 11                              /* a new line in the same paragraph */

typedef struct { Rec FAR *r; u32 h; } Ent;      /* h: how high it is, 0 if not known */
#define CHUNK 1000
#define CHUNKS 70
typedef struct { Ent FAR *ch[CHUNKS]; u16 n[CHUNKS]; u32 h[CHUNKS]; u16 nch, count; } Seq;
extern Seq doc;
#define MAXPARAS 60000u
typedef struct { u16 p, i; } Pos;               /* paragraph, and the character that is after it */
#define BEFORE(a,b) ((a).p < (b).p || ((a).p == (b).p && (a).i < (b).i))

Ent FAR *ent(Seq *s, u16 p);
Rec FAR *rec(u16 p);                            /* of the document, as it is now */
u16  len_of(u16 p);
void set_height(u16 p, u32 h);
void forget_heights(void);
u32  y_of(u16 p);                               /* what is above it, as far as it is known */
u16  para_at(u32 y, u32 *top);                  /* the one there */
u32  total_height(void);

/* ---- the paragraph that is being changed ---- */
#pragma pack(1)
typedef struct { Rec r; Run run[MAXRUNS + 4]; u8 text[MAXTEXT + 16]; } Work;
#pragma pack()
extern Work FAR *w; extern u16 w_p;             /* NOBODY: none */
#define NOBODY 0xFFFFu
void w_open(u16 p);
void w_close(void);                             /* back to its place */
u8   w_ins(u16 at, const u8 FAR *s, u16 n, Look l);     /* 0: it does not fit */
void w_del(u16 at, u16 n);
void w_look(u16 from, u16 to, Look mask, Look to_be);   /* the bits of mask are changed */
Look look_at(u16 p, u16 i, u8 left);            /* of the character after that place, or before */

/* ---- changes, which can be undone ---- */
enum { K_OTHER, K_TYPE, K_ERASE };
void step(u8 kind, Pos caret);                  /* what follows is one step; the same kind goes on where the last one ended */
void step_done(Pos caret);
u8   undo(Pos *a, u8 again);                    /* 0: there is nothing.  a: where to look; again: the other way */
void undo_forget(void); u8 can_undo(u8 again);
Pos  do_insert(Pos at, const u8 FAR *s, u32 n, Look l);  /* 13 or 10 or both begin a paragraph */
Pos  do_delete(Pos a, Pos b);
void do_look(Pos a, Pos b, Look mask, Look to_be);
void do_props(u16 a, u16 b, void (*f)(Props FAR *p));    /* b too */
Pos  do_paste(Pos at, Seq *s);                  /* takes the paragraphs of s */
extern u8 changed, full;                        /* since it was saved; there was no memory, or no room, for all */
extern u16 dirty_from, dirty_n, dirty_was;      /* paragraphs that are new since layout asked */

/* ---- new paragraphs at the end of a sequence, for the files that are read ---- */
void b_begin(Seq *s); void b_text(const u8 FAR *s, u16 n, Look l); void b_para(const Props *p, Look last); void b_end(void);
void seq_free(Seq *s); u8 doc_begin(void); void doc_new(void); void doc_take(Seq *s);
extern const Props plain; extern Look plain_look;

/* ---- searching ---- */
extern const u8 lower[256]; u8 is_letter(u8 c);
u8   find(Pos *at, const char *s, u8 how, u8 back);      /* from there on */
enum { F_CASE = 1, F_WORD = 2 };
void count_all(u32 *words, u32 *chars);

/* ---- memory ---- */
void FAR *mem_big(u16 size); void mem_free(void FAR *p); u32 mem_left(void);     /* of the window, or of the tests */
void FAR *take(u16 n); void give(void FAR *p);  /* small pieces; NULL if there is none */
#endif
