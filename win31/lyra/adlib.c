/* adlib.c - plays the list of opl.c on the AdLib, from an interrupt of the timer: whatever Windows is busy with, it goes on
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Compiled with -zu: in the interrupt the stack is that of somebody else.  Nothing here may call Windows, but
   timeGetTime. */
#include "play.h"
#include <mmsystem.h>
#include "adlib.h"

u8   ad_reg[256];                       /* what the registers have, before the volume */
u8   ad_hits[9];                        /* counts the notes of each voice, for the bars */
volatile u8  ad_on, ad_end;             /* it plays; the list is over */
volatile u32 ad_now;                    /* where it is, in ms */
static u8  less;                        /* the volume: so many steps of 0.75 dB quieter */
static u16 slow_a, slow_d;              /* how many times to read the port after an address, and after a value */
static volatile u8 inside;
static u32 base, due; static u16 FAR *at; static u16 block, left;
static UINT timer;
#define EVERY 5                         /* ms */

/* 22 places: the voice of each operator, + 16 if it is the second one, which is always heard */
static const u8 whose[22] = { 0, 1, 2, 16, 17, 18, 255, 255, 3, 4, 5, 19, 20, 21, 255, 255, 6, 7, 8, 22, 23, 24 };
static const u8 first[9] = { 0, 1, 2, 8, 9, 10, 16, 17, 18 };

void port(u16 reg_val, u16 a, u16 d);   /* the register in the low byte */
#pragma aux port = "mov bx,ax" "mov dx,388h" "out dx,al" "w1: in al,dx" "loop w1" "mov al,bh" "inc dx" "out dx,al" "dec dx" "mov cx,di" "w2: in al,dx" "loop w2" \
    parm [ax] [cx] [di] modify exact [ax bx cx dx];
u8 status(void);
#pragma aux status = "mov dx,388h" "in al,dx" value [al] modify exact [al dx];

static void out(u8 r, u8 v) { port((u16)v << 8 | r, slow_a, slow_d); }

static void send(u8 r, u8 v)            /* with the volume, if it is that of an operator that is heard */
{
    if (less && r >= 0x40 && r <= 0x55) {
        u8 w = whose[r - 0x40], t;
        if (w == 255) return;
        if (w & 16 || ad_reg[0xC0 + (w & 15)] & 1 || (ad_reg[0xBD] & 0x20 && (w & 15) > 6)) { t = (v & 63) + less; v = (v & 0xC0) | (t > 63 ? 63 : t); }
    }
    out(r, v);
}

static void put(u16 w)
{
    u8 r = (u8)w, v = (u8)(w >> 8), old = ad_reg[r]; ad_reg[r] = v;
    if (r >= 0xB0 && r <= 0xB8) { if (v & 32 && !(old & 32)) ad_hits[r - 0xB0]++; }
    send(r, v);
    if (less && r >= 0xC0 && r <= 0xC8 && (old ^ v) & 1) send(0x40 + first[r - 0xC0], ad_reg[0x40 + first[r - 0xC0]]);
}

/* the next word that is not a wait; the waits go to due */
static u16 next(void)
{
    u16 w;
    for (;;) {
        if (!left) { left = OPL_BLOCK - 1; at = block < OPL_BLOCKS ? opl_list[block++] : NULL; if (!at) return STOP; }
        w = *at; if ((u8)w == STOP) return STOP;
        at++; left--;
        if ((u8)w == WAIT) due += w >> 8; else if ((u8)w == LONGWAIT) due += w & 0xFF00; else return w;
    }
}
static u16 held;                        /* a word that has been taken from the list, for the time due; 0: none */

/* without __export: its first instructions would load DS with what AX happens to have */
void FAR PASCAL __loadds ad_tick(UINT id, UINT msg, DWORD user, DWORD a, DWORD b)
{
    u16 n = 0;
    if (inside || !ad_on) return;
    inside = 1;
    { u32 t = timeGetTime() - base; if (t - ad_now > 1000) { base += t - ad_now; t = ad_now; } ad_now = t; }     /* Windows has been away, in a DOS program */
    while (ad_on && n < 100) {          /* not for too long: the rest comes with the next one */
        if (!held) { held = next(); if (held == STOP) { if (ad_now >= due) { ad_end = 1; ad_on = 0; } held = 0; break; } }
        if (due > ad_now) break;
        put(held); held = 0; n++;
    }
    inside = 0;
}

static void silence(void)               /* there are instruments that do not fade by themselves when their key is up */
{
    u8 i; for (i = 0; i < 22; i++) if (whose[i] != 255) out(0x80 + i, ad_reg[0x80 + i] | 15);
    for (i = 0; i < 9; i++) out(0xB0 + i, ad_reg[0xB0 + i] & 0xDF); out(0xBD, ad_reg[0xBD] & 0xE0);
}
static void restore(void)
{
    u16 r;
    for (r = 0x20; r < 0xB0; r++) if (((r & 31) < 22 && whose[r & 31] != 255) || (r >= 0xA0 && r < 0xA9)) send((u8)r, ad_reg[r]);
    for (r = 0xE0; r < 0xF6; r++) if (whose[r - 0xE0] != 255) out((u8)r, ad_reg[r]);
    for (r = 0xC0; r < 0xC9; r++) out((u8)r, ad_reg[r]);
    out(1, ad_reg[1]); out(8, ad_reg[8]); out(0xBD, ad_reg[0xBD]);
    for (r = 0xB0; r < 0xB9; r++) out((u8)r, ad_reg[r]);
}

void ad_seek(u32 ms)                    /* what has been written until then, without playing it */
{
    u16 w;
    ad_on = 0; silence(); memset(ad_reg, 0, sizeof ad_reg);
    block = left = held = 0; due = 0; ad_end = 0;
    while ((w = next()) != STOP) { if (due > ms) { held = w; break; } ad_reg[(u8)w] = (u8)(w >> 8); }
    ad_now = ms; restore(); silence();
}

void ad_play(void) { if (ad_end) return; restore(); base = timeGetTime() - ad_now; ad_on = 1; }
void ad_pause(void) { if (ad_on) { ad_on = 0; ad_now = timeGetTime() - base; } silence(); }

void ad_volume(u8 steps)
{
    u8 i, on = ad_on;
    ad_on = 0; if (!less && !steps) { ad_on = on; return; }
    less = steps ? steps : 1; for (i = 0; i < 22; i++) if (whose[i] != 255) { if (!steps) out(0x40 + i, ad_reg[0x40 + i]); else send(0x40 + i, ad_reg[0x40 + i]); }
    less = steps; ad_on = on;
}

static u16 reads(u16 ms) { u16 n = 0; DWORD t = timeGetTime(); u8 i; while (timeGetTime() == t) ; t = timeGetTime(); do { for (i = 0; i < 50; i++) status(); n++; } while (timeGetTime() - t < ms && n < 1200); return n; }

int ad_open(void)                       /* is there one?  1 = yes, and the timer runs */
{
    u8 a, b; u16 n; UINT code, data;
    timeBeginPeriod(EVERY);
    n = reads(20); slow_a = n / 100 + 2; slow_d = n / 14 + 4;           /* 50 n reads take 20 ms: at least 3.3 and 23 millionths of a second */
    if (slow_d < 12) slow_d = 12;
    out(4, 0x60); out(4, 0x80); a = status(); out(2, 0xFF); out(4, 0x21); for (n = 0; n < 20000 && ((b = status()) & 0xE0) != 0xC0; n++) ; out(4, 0x60); out(4, 0x80);
    if ((a & 0xE0) || (b & 0xE0) != 0xC0) { timeEndPeriod(EVERY); return 0; }
    code = FP_SEG(ad_tick); data = FP_SEG((void FAR *)&base);
    GlobalFix((HGLOBAL)LOWORD(GlobalHandle(code))); GlobalFix((HGLOBAL)LOWORD(GlobalHandle(data)));
    if (GetWinFlags() & WF_ENHANCED) { GlobalPageLock((HGLOBAL)code); GlobalPageLock((HGLOBAL)data); }
    memset(ad_reg, 0, sizeof ad_reg); ad_on = 0;
    timer = timeSetEvent(EVERY, EVERY, ad_tick, 0, TIME_PERIODIC);
    return timer != 0;
}

void ad_close(void)
{
    u8 i; if (!timer) return;
    ad_on = 0; timeKillEvent(timer); timer = 0; silence(); for (i = 0; i < 22; i++) if (whose[i] != 255) out(0x40 + i, 63);
    timeEndPeriod(EVERY);
}
