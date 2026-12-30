/* play.h - what the parts of Lyra that read and play music share
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   These parts are compiled twice: for Windows 3.1 on a 286 (Open Watcom, 16 bits, medium model: near data unless
   FAR is said) and, with -DHOST, for the tests on Linux.  An int has 16 bits in one and 32 in the other. */
#ifndef PLAY_H
#define PLAY_H
#include <string.h>
#include <stdlib.h>

typedef unsigned char u8; typedef signed char i8;
#ifdef HOST
typedef unsigned short u16; typedef short i16; typedef unsigned int u32; typedef int i32;
#define FAR
#define fmemcpy memcpy
#define fmemset memset
#define AT(base, pos) ((base) + (pos))
#define MULH(a,b) ((i16)(((i32)(i16)(a) * (i16)(b)) >> 16))
#define UMUL(a,b) ((u32)(u16)(a) * (u16)(b))
#define IMUL(a,b) ((i32)(i16)(a) * (i16)(b))
#else
#include <windows.h>
#include <i86.h>
typedef unsigned short u16; typedef short i16; typedef unsigned long u32; typedef long i32;
#define fmemcpy _fmemcpy
#define fmemset _fmemset
/* a byte of a block that may be larger than 64 KB: Windows gives such a block selectors that are 8 apart */
#define AT(base, pos) ((u8 FAR *)MK_FP(FP_SEG(base) + ((u16)((u32)(pos) >> 16) << 3), (u16)(pos)))
i16 MULH(i16 a, i16 b);
#pragma aux MULH = "imul dx" parm [ax] [dx] value [dx] modify exact [ax dx] nomemory;
u32 UMUL(u16 a, u16 b);
#pragma aux UMUL = "mul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
i32 IMUL(i16 a, i16 b);
#pragma aux IMUL = "imul dx" parm [ax] [dx] value [dx ax] modify exact [ax dx] nomemory;
/* hot.asm */
void __far __cdecl h_mix(i16 FAR *mix, u16 n, u8 FAR *smp, u16 frac, u16 inc_frac, u16 inc, u16 table);
void __far __cdecl h_out(i16 FAR *mix, u8 FAR *out, u16 n, u16 post);
void __far __cdecl h_loud(u8 FAR *from, u8 FAR *to, u16 n);
#endif

enum { OK, E_OPEN, E_FORMAT, E_MEMORY, E_DATA };

/* ---- memory of the song: all of it goes when another one is opened ---- */
void FAR *getmem(u32 size);             /* full of zeros, may be larger than 64 KB; NULL if there is none */

/* ---- the file ---- */
extern u32 in_size;
u16  in_read(u32 pos, void *buf, u16 n);        /* what is missing after the end is 0; returns the bytes there were */
#define IN_BUF 2048
extern u8 in_buf[IN_BUF];               /* for whoever is reading */
#define LE16(p) ((u16)((p)[0] | (u16)(p)[1] << 8))
#define LE32(p) ((u32)LE16(p) | (u32)LE16((p) + 2) << 16)
#define BE16(p) ((u16)((p)[1] | (u16)(p)[0] << 8))
#define BE32(p) ((u32)BE16((p) + 2) | (u32)BE16(p) << 16)

/* ---- the song that is open ---- */
enum { K_NONE, K_WAVE, K_OPL };         /* sound that is made here, or music for the AdLib */
typedef struct {
    u8  kind;
    u16 rate;                           /* samples a second, K_WAVE */
    u32 ms;                             /* how long it is */
    char name[64], what[64];            /* its title, if it has one; what kind of file */
} Song;
extern Song song;
extern u16 want_rate;                   /* the highest rate wanted */
int  song_open(const char *ext);        /* the file is open already; ext: its extension, in capitals */
void song_title(const u8 *p, u16 n);

/* K_WAVE */
extern u16 (*pcm_fill)(u8 FAR *out, u16 n);     /* the next n samples, 8 bits, 80h = silence; fewer only at the end */
extern void (*pcm_seek)(u32 ms);
int  mod_open(void); int s3m_open(void); int wav_open(void);

/* K_OPL: a list of words, the register of the AdLib in the low byte and what to write in the high one, and in between:
   WAIT + ms * 256, LONGWAIT + ms / 256 * 256, STOP.  All of it is made when the song is opened. */
#define WAIT 0
#define LONGWAIT 2
#define STOP 3
#define OPL_BLOCK 32000                 /* words in a block */
#define OPL_BLOCKS 96
extern u16 FAR *opl_list[OPL_BLOCKS];
int  imf_open(u16 hz); int dro_open(void); int vgm_open(void); int cmf_open(void); int mid_open(void); int mus_open(void);
int  opl_begin(void);                   /* 0, or an error */
int  opl_again(void);                   /* the same, for a song that is made once more */
void opl_put(u8 reg, u8 val);           /* a register that has this value already is left out */
void opl_time(u32 ms);                  /* what is put from now on comes at this time */
int  opl_end(void);
extern const u8 FAR *gm_bank;           /* gm.op2 */

/* a small synthesizer for the AdLib (synth.c): notes of General MIDI become registers */
void syn_reset(void);
void syn_note(u8 chan, u8 key, u8 vel);         /* vel 0: the end of the note */
void syn_control(u8 chan, u8 num, u8 val);
void syn_program(u8 chan, u8 num);
void syn_bend(u8 chan, i16 by);         /* -8192 to 8191 */

/* bars.c */
#define BARS 16
#define BAR_TOP 15
#define BAR_LEN 1024
void bars_of(u8 FAR *s, u8 *out);
#endif
