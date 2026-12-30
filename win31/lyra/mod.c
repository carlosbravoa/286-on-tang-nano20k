/* mod.c - music of samples and patterns: MOD of ProTracker and its relatives, S3M of Scream Tracker 3
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Periods are in quarters of the Amiga's, as in Scream Tracker, for both kinds.  Everything is mixed into one
   channel: the card has no more. */
#include "play.h"

#define MAX_CH 32
#define NONE 255
typedef struct { u8 FAR *data; u32 len, loop; u8 looped, vol, fine; u16 c2; } Sample;   /* len: where it ends, or goes back to loop */
typedef struct { u16 note; u8 ins, vol, fx, par; } Cell;        /* note: a period in a MOD; key + 1 in an S3M; CUT */
#define CUT 0xFFFFu
typedef struct {
    Sample FAR *s, FAR *next; u32 pos; u16 frac, period, base, target, inc_f, inc_i; i16 bend, tremv; u8 on;
    u8 vol, out, fine, porta, vib, vibpos, vibwave, trem, trempos, tremwave, offs, mem, retrig, tremor, lrow, lcount, skip, arp, dead;
    Cell c;
} Chan;

enum { F_NONE, F_ARP, F_UP, F_DOWN, F_PORTA, F_VIB, F_PORTAVOL, F_VIBVOL, F_TREM, F_OFFS, F_VOLS, F_JUMP, F_VOL, F_BREAK, F_EXT, F_SPEED,
       F_TEMPO, F_S3UP, F_S3DOWN, F_RETRIG, F_TREMOR, F_FINEVIB, F_GVOL };

static Chan ch[MAX_CH];
static u8  nch, s3m, chmap[MAX_CH], orders[256], limits, fastslide;
static u16 nord, nsmp, npat;
static Sample FAR *smp;
static u8 FAR * FAR *pats;
static u16 rowoff[64], rowpat;                  /* S3M: where the rows of a pattern are */
static u16 ord, tick; static u8 row, speed, tempo, gvol, gvol0, speed0, tempo0, times, ended;
static i16 jump_ord, jump_row, loop_row;
static u16 left, left_frac;                     /* samples until the next tick */
static u32 kfreq;                               /* 65536 * clock / rate */
static u16 loops;                               /* turns inside patterns: a damaged song could have them without end */
static u8  seen[2048];                          /* rows that have been played: where the song begins again */
static u16 post;                                /* 1, 2: louder by 2, by 4 at the end */
#define MIX 512
static i16 FAR *mix;                            /* MIX words of sound, then 65 volumes of 256 words */
static i16 rest;                                /* what the last sample lacked: goes into the next one */

static const u16 semi[16] = { 65535u, 61858u, 58386u, 55109u, 52016u, 49097u, 46341u, 43740u, 41285u, 38968u, 36781u, 34716u, 32768u, 30929u, 29193u, 27554u };
static const u16 fines[16] = { 0, 65065u, 64596u, 64132u, 63670u, 63212u, 62757u, 62305u, 34716u, 34467u, 34219u, 33973u, 33728u, 33486u, 33245u, 33005u };
static const u16 s3per[12] = { 1712, 1616, 1524, 1440, 1356, 1280, 1208, 1140, 1076, 1016, 960, 907 };
static const u8 sine[32] = { 0, 24, 49, 74, 97, 120, 141, 161, 180, 197, 212, 224, 235, 244, 250, 253, 255, 253, 250, 244, 235, 224, 212, 197, 180, 161, 141, 120, 97, 74, 49, 24 };

static u16 scale(u16 p, u16 by) { return (u16)((UMUL(p, by) + 32768u) >> 16); }

static u16 tuned(u16 p, u8 fine)                /* up to 7 eighths of a semitone up, 8 down */
{
    u32 r;
    if (!fine) return p;
    if (fine < 8) return scale(p, fines[fine]);
    r = (UMUL(p, fines[fine]) + 16384u) >> 15;  /* these are above 1 */
    return r > 65535u ? 65535u : (u16)r;
}

static u16 period_of(u16 note, Sample FAR *s, u8 fine)
{
    u32 p; u8 n;
    if (!s3m) return tuned(note, fine);
    n = (u8)(note - 1);
    p = ((u32)8363 * 16 * s3per[n % 12] >> (n / 12)) / (s && s->c2 ? s->c2 : 8363);
    return p > 65535u ? 65535u : (u16)p;
}

/* ---- a row ---- */
static void cells_mod(u8 FAR *p)
{
    static const u8 fxs[16] = { F_ARP, F_UP, F_DOWN, F_PORTA, F_VIB, F_PORTAVOL, F_VIBVOL, F_TREM, 0, F_OFFS, F_VOLS, F_JUMP, F_VOL, F_BREAK, F_EXT, F_SPEED };
    u8 i; Cell *c;
    p += (u16)row * nch * 4;
    for (i = 0; i < nch; i++, p += 4) {
        c = &ch[i].c; c->note = (u16)((u16)((p[0] & 15) << 8 | p[1]) << 2); c->ins = (u8)((p[0] & 0xF0) | p[2] >> 4); c->par = p[3];
        c->fx = fxs[p[2] & 15];
        if (c->fx == F_ARP && !c->par) c->fx = 0;
        if (c->fx == F_SPEED && c->par >= 32) c->fx = F_TEMPO;
    }
}

static void cells_s3m(u8 FAR *p, u16 pat)
{
    static const u8 fxs[27] = { 0, F_SPEED, F_JUMP, F_BREAK, F_VOLS, F_S3DOWN, F_S3UP, F_PORTA, F_VIB, F_TREMOR, F_ARP, F_VIBVOL, F_PORTAVOL, 0, 0, F_OFFS, 0, F_RETRIG, F_TREM, F_EXT, F_TEMPO, F_FINEVIB, F_GVOL };
    static const u8 ext[16] = { 0, 3, 5, 4, 7, 0, 0, 0, 0, 0, 0, 6, 12, 13, 14, 0 };   /* as a MOD has them */
    static Cell none; Cell *t; u16 o, i, end = LE16(p); u8 b, x, v;
    if (rowpat != pat) {
        for (rowpat = pat, o = 2, i = 0; i < 64; i++) {
            rowoff[i] = o;
            while (o < end && (b = p[o++]) != 0) o += (b & 32 ? 2 : 0) + (b & 64 ? 1 : 0) + (b & 128 ? 2 : 0);
        }
    }
    o = rowoff[row];
    while (o < end && (b = p[o++]) != 0) {
        x = chmap[b & 31]; t = x == NONE ? &none : &ch[x].c;
        if (b & 32) {
            v = p[o++]; t->ins = p[o++];
            t->note = v == 255 ? 0 : v == 254 ? CUT : (v & 15) > 11 || v >> 4 > 9 ? 0 : (u16)((v >> 4) * 12 + (v & 15) + 1);
        }
        if (b & 64) { t->vol = p[o++]; if (t->vol > 64) t->vol = NONE; }
        if (b & 128) {
            u8 f = p[o++]; v = p[o++]; t->par = v; t->fx = f < 23 ? fxs[f] : 0;
            if (t->fx == F_EXT && x != NONE) { if (!v) v = ch[x].mem; else ch[x].mem = v; t->fx = ext[v >> 4] ? F_EXT : 0; t->par = (u8)(ext[v >> 4] << 4 | (v & 15)); }
            if ((t->fx == F_SPEED && !v) || (t->fx == F_TEMPO && v < 32)) t->fx = 0;
        }
    }
}

static void cells(void)
{
    u16 i, pat = orders[ord]; Cell *c;
    for (i = 0; i < nch; i++) { c = &ch[i].c; c->note = 0; c->ins = 0; c->vol = NONE; c->fx = 0; c->par = 0; }
    if (pat >= npat || !pats[pat]) return;
    if (s3m) cells_s3m(pats[pat], pat); else cells_mod(pats[pat]);
}

static void course(void)                        /* what decides where the song goes on, and how fast */
{
    u8 i, x; Chan *c;
    jump_ord = jump_row = loop_row = -1; times = 0;
    for (i = 0, c = ch; i < nch; i++, c++) {
        x = c->c.par;
        switch (c->c.fx) {
        case F_JUMP: jump_ord = x; if (jump_row < 0 || !s3m) jump_row = 0; break;
        case F_BREAK: x = (u8)((x >> 4) * 10 + (x & 15)); jump_row = x > 63 ? 0 : x; if (jump_ord < 0) jump_ord = (i16)(ord + 1); break;
        case F_SPEED: if (x) speed = x; else ended = 1; break;
        case F_TEMPO: tempo = x; break;
        case F_GVOL: if (x <= 64) gvol = x; break;
        case F_EXT:
            if (x >> 4 == 14 && !times) times = x & 15;
            else if (x >> 4 == 6) {
                if (!(x & 15)) c->lrow = row;
                else if (!c->lcount) { c->lcount = x & 15; loop_row = c->lrow; }
                else if (--c->lcount) loop_row = c->lrow;
                else if (s3m) c->lrow = (u8)(row + 1);
            }
        }
    }
    times++;                                    /* the row lasts so many times the speed */
}

static void find_order(void)                    /* ord may be past the end, or at a mark */
{
    while (ord < nord && s3m && orders[ord] == 254) ord++;
    if (ord >= nord || (s3m && orders[ord] == 255)) { ended = 1; ord = 0; while (ord + 1 < nord && s3m && orders[ord] == 254) ord++; }
}

static void next_row(void)
{
    u16 k; u8 i;
    if (loop_row >= 0 && ++loops < 4000) {       /* these rows may be played again */
        for (i = (u8)loop_row & 63; i <= row; i++) seen[ord * 8 + (i >> 3)] &= ~(1 << (i & 7));
        row = (u8)loop_row & 63; seen[ord * 8 + (row >> 3)] |= 1 << (row & 7); return;
    }
    if (jump_ord >= 0 || ++row > 63) {
        if (jump_ord >= 0) { ord = (u16)jump_ord; row = (u8)jump_row; } else { row = 0; ord++; }
        for (i = 0; i < nch; i++) ch[i].lrow = 0;
    }
    find_order();
    k = ord * 8 + (row >> 3); i = (u8)(1 << (row & 7));
    if (seen[k] & i) ended = 1;                 /* from here it would go on for ever */
    seen[k] |= i;
}

static void restart(void)
{
    memset(ch, 0, sizeof ch); memset(seen, 0, sizeof seen);
    speed = speed0; tempo = tempo0; gvol = gvol0; ord = 0; row = 0; tick = 0; left = left_frac = 0; rest = 0; loops = 0; rowpat = 0xFFFF;
    find_order(); ended = 0; seen[ord * 8] = 1;
}

/* goes to the row that is played after so many ms, or to the end; returns when that is */
static u32 run_to(u32 ms)
{
    u32 us = 0, to = ms > 4000000ul ? 4000000000ul : ms * 1000;
    restart();
    while (!ended && us < to) { cells(); course(); us += 2500000ul / tempo * ((u16)speed * times); next_row(); }
    return us / 1000;
}

/* ---- the notes ---- */
static void swap(Chan *c) { if (c->next) { c->s = c->next; c->next = NULL; } }

static void start(Chan *c)
{
    c->on = 0; if (!c->s || !c->s->data) return;
    c->pos = 0; c->frac = 0; c->on = 1; c->dead = 0;
}

static void instrument(Chan *c)                 /* its volume at once, its sample with the next note */
{
    Cell *k = &c->c; u8 porta = k->fx == F_PORTA || k->fx == F_PORTAVOL; Sample FAR *s;
    if (k->ins > nsmp) { c->s = c->next = NULL; c->on = 0; }
    else if (k->ins && ((s = smp + (k->ins - 1))->data || !s3m)) {
        c->vol = s->vol; c->fine = s->fine;
        if (!s3m || !porta || !k->note || !c->on) c->next = s == c->s ? NULL : s;
    }
    if (k->vol != NONE) c->vol = k->vol;
}

static void note(Chan *c)
{
    Cell *k = &c->c; u8 porta = k->fx == F_PORTA || k->fx == F_PORTAVOL; u16 p;
    if (k->note == CUT) { c->on = 0; if (k->vol == NONE) c->vol = 0; return; }
    if (!k->note) return;
    if (k->fx == F_EXT && k->par >> 4 == 5) c->fine = (u8)(k->par & 15);
    p = period_of(k->note, c->next && !(porta && c->on) ? c->next : c->s, c->fine); c->base = p;
    if (porta && c->period) {
        c->target = p;
        if (!c->on && (c->next || k->ins || !s3m)) { swap(c); start(c); }         /* what had ended sounds again, from its old pitch */
        return;
    }
    swap(c); c->period = p; if (s3m) c->target = p;
    start(c);
    if (k->fx == F_OFFS && c->on) {
        if (k->par) c->offs = k->par;
        c->pos = (u32)c->offs << 8;
        if (c->pos >= c->s->len) { if (c->s->looped) c->pos = c->s->loop; else c->on = 0; }
    }
    if (c->vibwave < 4) c->vibpos = 0;
    if (c->tremwave < 4) c->trempos = 0;
    c->retrig = c->tremor = 0;
}

static u8 wave(u8 kind, u8 pos)                 /* the size; the second half of pos is below zero */
{
    kind &= 3;
    if (kind == 0) return sine[pos & 31];
    if (kind == 1) return (u8)(pos & 32 ? 255 - (pos & 31) * 8 : (pos & 31) * 8);
    return 255;
}

static void slide(Chan *c, i16 by)              /* up is a shorter period */
{
    i32 p = (i32)c->period + by, low = limits ? 113 * 4 : 16, high = limits ? 856 * 4 : 32000;
    if (!c->period) return;
    if (s3m && p < 16) c->on = 0;               /* higher than there is */
    c->period = (u16)(p < low ? low : p > high ? high : p);
}
static void louder(Chan *c, i16 by) { i16 v = c->vol + by; c->vol = v < 0 ? 0 : v > 64 ? 64 : (u8)v; }

static void vol_slide(Chan *c, u8 x, u8 first)
{
    u8 a = x >> 4, b = x & 15;
    if (!s3m) { if (!first) louder(c, a ? a : -(i16)b); }
    else if (b == 15 && a) { if (first) louder(c, a); }
    else if (a == 15 && b) { if (first) louder(c, -(i16)b); }
    else if (!first || fastslide) louder(c, b ? -(i16)b : a);
}

static void porta_step(Chan *c)
{
    u16 by = (u16)c->porta * 4, p = c->period;
    if (!c->target || !p) return;
    if (p < c->target) { p += by; if (p > c->target) p = c->target; } else { p = p > by ? p - by : 0; if (p < c->target) p = c->target; }
    c->period = p; if (!s3m && p == c->target) c->target = 0;
}

static void vibrato(Chan *c, u8 shift)
{
    i16 d = (i16)((u16)wave(c->vibwave, c->vibpos) * (c->vib & 15) >> shift);
    c->bend = c->vibpos & 32 ? -d : d; c->vibpos = (u8)((c->vibpos + (c->vib >> 4)) & 63);
}

static u8 halves(u8 old, u8 x) { return (u8)((x & 0xF0 ? x & 0xF0 : old & 0xF0) | (x & 15 ? x & 15 : old & 15)); }

static void effects(Chan *c, u8 first)          /* first: with the row; then with each other tick */
{
    static const i8 rv[16] = { 0, -1, -2, -4, -8, -16, 0, 0, 0, 1, 2, 4, 8, 16, 0, 0 };
    u8 x = c->c.par, fx = c->c.fx; i16 v;
    if (first) {
        if (s3m && fx && x) c->mem = x;         /* one memory for all of them, but some have their own too */
        switch (fx) {
        case F_PORTA: if (x) c->porta = x; break;
        case F_VIB: case F_FINEVIB: c->vib = halves(c->vib, x); break;
        case F_VOLS: case F_S3UP: case F_S3DOWN: case F_ARP: case F_RETRIG: case F_TREMOR: case F_VIBVOL: case F_PORTAVOL: case F_TREM:
            if (s3m && !x) x = c->c.par = c->mem;
            if (fx == F_TREM) c->trem = halves(c->trem, x);
        }
    }
    if ((first && !s3m) || (fx != F_VIB && fx != F_VIBVOL && fx != F_FINEVIB)) c->bend = 0;       /* an S3M keeps it for the first tick */
    if ((first && !s3m) || fx != F_TREM) c->tremv = 0;
    c->arp = 0; c->skip = 0;
    switch (fx) {
    case F_ARP: v = tick % 3; c->arp = v == 1 ? x >> 4 : v == 2 ? x & 15 : 0; break;
    case F_UP: if (!first) slide(c, -(i16)x * 4); break;
    case F_DOWN: if (!first) slide(c, (i16)x * 4); break;
    case F_S3UP: case F_S3DOWN:
        v = x >= 0xF0 ? (first ? (x & 15) * 4 : 0) : x >= 0xE0 ? (first ? x & 15 : 0) : first ? 0 : (i16)x * 4;
        if (v) slide(c, fx == F_S3UP ? -v : v);
        break;
    case F_PORTAVOL: vol_slide(c, x, first); if (!first) porta_step(c); break;
    case F_PORTA: if (!first) porta_step(c); break;
    case F_VIBVOL: vol_slide(c, x, first); if (!first) vibrato(c, 5); break;
    case F_VIB: if (!first) vibrato(c, 5); break;
    case F_FINEVIB: if (!first) vibrato(c, 7); break;
    case F_TREM:
        if (!first) { v = (i16)((u16)wave(c->tremwave, c->trempos) * (c->trem & 15) >> (s3m ? 7 : 6)); c->tremv = c->trempos & 32 ? -v : v; c->trempos = (u8)((c->trempos + (c->trem >> 4)) & 63); }
        break;
    case F_VOLS: vol_slide(c, x, first); break;
    case F_VOL: if (first) c->vol = x > 64 ? 64 : x; break;
    case F_RETRIG:
        if (x & 15 && ++c->retrig > (x & 15)) {
            c->retrig = 1; if (c->dead) break;
            c->next = NULL; start(c); x >>= 4; v = c->vol;
            louder(c, x == 6 ? v * 2 / 3 - v : x == 7 ? v / 2 - v : x == 14 ? v / 2 : x == 15 ? v : rv[x]);
        }
        break;
    case F_TREMOR:
        v = (x >> 4) + 1; if (c->tremor >= v + (x & 15) + 1) c->tremor = 0;
        c->skip = c->tremor >= v; c->tremor++; break;
    case F_EXT:
        x &= 15;
        switch (c->c.par >> 4) {
        case 1: if (first) slide(c, -(i16)x * 4); break;
        case 2: if (first) slide(c, (i16)x * 4); break;
        case 4: c->vibwave = x; break;
        case 7: c->tremwave = x; break;
        case 9: if (x && !(tick % x) && (tick || !c->c.note)) { if (c->c.ins) swap(c); start(c); } break;
        case 10: if (first) louder(c, x); break;
        case 11: if (first) louder(c, -(i16)x); break;
        case 12: if (tick == x) { if (!s3m) c->vol = 0; else if (x) { c->on = 0; c->dead = 1; } } break;
        }
    }
}

static u16 amiga(u16 p, u8 up, u8 fine)         /* ProTracker takes the nearest note of its table that is not lower */
{
    static const u16 pt[36] = { 856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453, 428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226, 214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113 };
    u8 i;
    for (i = 0; i < 35 && tuned(pt[i] << 2, fine) > p; i++) ;
    i += up; return tuned(pt[i > 35 ? 35 : i] << 2, fine);
}

static void do_tick(void)
{
    u8 i, late; Chan *c; i16 v; u16 p; u32 n;
    if (!tick) { cells(); course(); }
    for (i = 0, c = ch; i < nch; i++, c++) {
        late = c->c.fx == F_EXT && c->c.par >> 4 == 13 ? c->c.par & 15 : 0;
        if (tick == (s3m ? late : 0)) instrument(c);            /* a MOD has the volume at once, even if the note comes later */
        if (tick == late) note(c);
        if (!tick) effects(c, 1); else if (tick % speed) effects(c, 0);
        v = c->vol + c->tremv; if (v < 0 || c->skip) v = 0; if (v > 64) v = 64;
        c->out = gvol == 64 ? (u8)v : (u8)((u16)v * gvol >> 6);
        p = c->period;
        if (!c->on && !s3m && !tick && c->c.ins && c->next && p && c->next->looped && c->next->data) { c->s = c->next; c->next = NULL; c->pos = c->s->loop; c->frac = 0; c->on = 1; }
        if (c->on && p) {
            if (s3m && c->c.fx == F_ARP) p = c->base;           /* from the note, wherever it has slid */
            if (limits && c->c.fx == F_ARP) p = amiga(p, c->arp, c->fine);
            else if (c->arp) p = scale(p, semi[c->arp]);
            v = c->bend; if (v < 0 && p < (u16)-v + 16) p = 16; else p += v;
            if (p < 16) p = 16;
            n = kfreq / p; c->inc_i = (u16)(n >> 16); c->inc_f = (u16)n;
        }
    }
    if (++tick >= (u16)speed * times) { tick = 0; next_row(); }
    n = (u32)song.rate * 5 + left_frac; p = (u16)tempo * 2;     /* rate * 5 / (2 * tempo) samples */
    left = (u16)(n / p); left_frac = (u16)(n % p);
}

/* ---- the sound ---- */
static void add_channel(Chan *c, u16 n)
{
    Sample FAR *s = c->s; i16 FAR *to = mix, FAR *t = mix + MIX + (u16)c->out * 256; u32 stop, q, inc = (u32)c->inc_i << 16 | c->inc_f; u16 k;
    while (n) {
        if (c->pos >= s->len) {
            if (c->next && !s3m) {
                s = c->s = c->next; c->next = NULL; c->pos = s->loop; c->frac = 0;
                if (!s->data) { c->on = 0; return; }
                continue;
            }
            if (!s->looped) { c->on = 0; return; }
            c->pos = s->loop + (c->pos - s->len) % (s->len - s->loop);
        }
        stop = (c->pos | 0xFFFF) + 1; if (stop > s->len) stop = s->len;         /* not over the end of 64 KB */
        q = stop - c->pos;
        if (c->inc_i >= 256) k = 1;
        else if (q > 0xFFFF || UMUL(c->inc_i + 1, n) < q) { k = n; if (q > 0xFFFF && UMUL(c->inc_i + 1, n) > 0xFFFF) k = 128; }
        else { q = ((q << 16) - c->frac + inc - 1) / inc; k = q > n ? n : (u16)q; }     /* so many until pos reaches stop */
        if (c->out) {
#ifdef HOST
            u8 *p = s->data + c->pos; u32 f = c->frac; u16 i;
            for (i = 0; i < k; i++, f += inc) to[i] += t[p[f >> 16]];
#else
            h_mix(to, k, AT(s->data, c->pos), c->frac, c->inc_f, c->inc_i, FP_OFF(t));
#endif
        }
        q = UMUL(c->inc_f, k) + c->frac; c->frac = (u16)q; c->pos += (q >> 16) + UMUL(c->inc_i, k);
        n -= k; to += k;
    }
}

static u16 mod_fill(u8 FAR *out, u16 n)
{
    u16 done = 0, k; u8 i;
    while (done < n) {
        if (!left) { if (ended) break; do_tick(); }
        k = n - done; if (k > left) k = left; if (k > MIX) k = MIX;
        fmemset(mix, 0, k * 2);
        for (i = 0; i < nch; i++) if (ch[i].on) add_channel(&ch[i], k);
#ifdef HOST
        { u16 j; i32 v; for (j = 0; j < k; j++) { v = (i32)mix[j] * (1 << post); if (v > 32767) v = 32767; if (v < -32768) v = -32768; v += rest; if (v > 32767) v = 32767; rest = (i16)(v & 255); out[done + j] = (u8)((v >> 8) + 128); } }
#else
        mix[-1] = rest; h_out(mix, out + done, k, post); rest = mix[-1];
#endif
        done += k; left -= k;
    }
    return done;
}

static void mod_seek(u32 ms) { run_to(ms); }

/* ---- the files ---- */
static int ready(const char *kind)
{
    /* how loud: the sum of all the channels has to fit in 16 bits, and with few of them there is room for more */
    static const u8 amp[33] = { 0, 230, 230, 230, 230, 103, 94, 87, 81, 77, 73, 69, 66, 64, 61, 59, 57, 56, 54, 52, 48, 46, 44, 42, 40, 39, 37, 36, 35, 34, 33, 32, 31 };
    u16 v, k; i16 a, FAR *t; u32 clock = s3m ? 14317056ul : 14187580ul; char *w = song.what;
    if (!nch || nch > MAX_CH || !nord) return E_FORMAT;
    if (!(mix = (i16 FAR *)getmem((MIX + 1 + 65 * 256u) * 2L))) return E_MEMORY;
    mix++;                                      /* the word before it is for rest */
    post = nch <= 4 ? 1 : 2; t = mix + MIX;
    for (v = 0; v <= 64; v++) { a = (i16)(v * amp[nch]); for (k = 0; k < 256; k++) *t++ = (i16)(IMUL((i8)k, a) >> 8); }
    song.kind = K_WAVE; song.rate = nch > 16 && want_rate > 16000 ? 16000 : want_rate;
    kfreq = (clock / song.rate << 16) + (clock % song.rate << 16) / song.rate;
    strcpy(w, kind); w += strlen(w); if (nch > 9) *w++ = (char)('0' + nch / 10); *w++ = (char)('0' + nch % 10); strcpy(w, " channels");
    pcm_fill = mod_fill; pcm_seek = mod_seek; song.ms = run_to(4000000ul); restart();
    return OK;
}

static int samples(u16 n) { nsmp = n; smp = (Sample FAR *)getmem((u32)n * sizeof(Sample)); return smp ? OK : E_MEMORY; }

static int load(Sample FAR *s, u32 at, u8 wide, u8 flip)        /* s->len samples, kept as signed bytes */
{
    u32 k; u16 n, i;
    if (!(s->data = (u8 FAR *)getmem(s->len + 4))) return E_MEMORY;
    for (k = 0; k < s->len; k += n) {
        n = s->len - k > IN_BUF / 2 ? IN_BUF / 2 : (u16)(s->len - k);           /* pieces that do not cross 64 KB */
        if (!in_read(at + (wide ? k * 2 : k), in_buf, wide ? n * 2 : n)) break;
        if (wide) for (i = 0; i < n; i++) in_buf[i] = in_buf[i * 2 + 1];
        if (flip) for (i = 0; i < n; i++) in_buf[i] ^= 0x80;
        fmemcpy(AT(s->data, k), in_buf, n);
    }
    return OK;
}

static int channels_of(u8 *t)                   /* the mark of a MOD; 0 = none */
{
    static const char four[] = "M.K.M!K!M&K!N.T.FLT44CHN", eight[] = "OKTACD81FLT8"; u16 i;
    for (i = 0; four[i]; i += 4) if (!memcmp(t, four + i, 4)) return 4;
    for (i = 0; eight[i]; i += 4) if (!memcmp(t, eight + i, 4)) return 8;
    if (!memcmp(t + 1, "CHN", 3) && t[0] > '0' && t[0] <= '9') return t[0] - '0';
    if (t[2] == 'C' && (t[3] == 'H' || t[3] == 'N') && t[0] > '0' && t[0] < '4' && t[1] >= '0' && t[1] <= '9') return (t[0] - '0') * 10 + t[1] - '0';
    return 0;
}

int mod_open(void)
{
    static u8 h[1084]; u16 n = 31, i, j, k, size; u32 at, all = 0; u8 *t; int e; u8 FAR *p, FAR *q; Sample FAR *s;
    s3m = 0; fastslide = 0; gvol0 = 64; speed0 = 6; tempo0 = 125;
    in_read(0, h, sizeof h); nch = (u8)channels_of(h + 1080);
    if (!nch) {                                 /* the first ones had 15 samples and no mark: does it look like one? */
        nch = 4; n = 15;
        for (i = 0; i < 15; i++) {
            t = h + 20 + i * 30; if (t[24] > 15 || t[25] > 64 || BE16(t + 22) > 32768u) return E_FORMAT;
            for (j = 0; j < 22; j++) if (t[j] > 126 || (t[j] && t[j] < 32)) return E_FORMAT;
        }
        for (i = 0; i < 128; i++) if (h[472 + i] > 63) return E_FORMAT;
    }
    t = h + 20 + n * 30; nord = t[0]; if (!nord || nord > 128 || nch > MAX_CH) return E_FORMAT;
    if ((e = samples(n)) != 0) return e;
    song_title(h, 20); memcpy(orders, t + 2, 128);
    for (npat = i = 0; i < 128; i++) if (orders[i] >= npat && (i < nord || orders[i] < 100)) npat = orders[i] + 1;
    for (i = 0; i < n; i++) all += (u32)BE16(h + 42 + i * 30) * 2;
    at = n == 31 ? 1084 : 600;
    if (nch == 4 && !memcmp(h + 1080, "M.K.", 4) && in_size == at + (u32)npat * 2048 + all) nch = 8;    /* Mod's Grave: eight, with the same mark */
    limits = nch == 4; size = (u16)nch * 256;
    if (!(pats = (u8 FAR * FAR *)getmem((u32)npat * sizeof(u8 FAR *)))) return E_MEMORY;
    for (i = 0; i < npat; i++, at += size) {
        if (!(p = (u8 FAR *)getmem(size))) return E_MEMORY;
        for (j = 0; j < size; j += 256) {
            in_read(at + j, in_buf, 256); fmemcpy(p + j, in_buf, 256);
            for (k = 0; k < 256; k += 4) { u16 a = (u16)((in_buf[k] & 15) << 8 | in_buf[k + 1]); if (a && (a < 113 || a > 856)) limits = 0; }   /* more octaves than the Amiga's */
        }
        if (!memcmp(h + 1080, "FLT8", 4)) {     /* two patterns of four channels, one after the other */
            if (!(q = (u8 FAR *)getmem(2048))) return E_MEMORY;
            for (j = 0; j < 64; j++) { fmemcpy(q + j * 32, p + j * 16, 16); fmemcpy(q + j * 32 + 16, p + 1024 + j * 16, 16); }
            p = q;
        }
        pats[i] = p;
    }
    for (i = 0; i < n; i++) {
        s = smp + i; t = h + 20 + i * 30; s->len = all = (u32)BE16(t + 22) * 2; s->fine = t[24] & 15; s->vol = t[25] > 64 ? 64 : t[25];
        if (all > 2) {
            u32 a = (u32)BE16(t + 26) * (n == 15 ? 1 : 2), b = (u32)BE16(t + 28) * 2;
            if ((e = load(s, at, 0, 0)) != 0) return e;
            if (b > 2 && a < all) { s->looped = 1; s->loop = a; if (a + b < all) s->len = a + b; }
        }
        at += all;
    }
    return ready("MOD, ");
}

int s3m_open(void)
{
    static u8 h[96]; static u16 para[256]; u16 i, j, k, n, ni, len; u32 at, end; int e; u8 *b = in_buf, FAR *p; Sample FAR *s;
    s3m = 1; limits = 0; in_read(0, h, 96); song_title(h, 28);
    n = LE16(h + 0x20); ni = LE16(h + 0x22); npat = LE16(h + 0x24);
    if (!n || n > 256 || ni > 255 || npat > 255) return E_FORMAT;
    fastslide = (h[0x26] & 64) || LE16(h + 0x28) == 0x1300;
    gvol0 = !h[0x30] || h[0x30] > 64 ? 64 : h[0x30]; speed0 = h[0x31] ? h[0x31] : 6; tempo0 = h[0x32] < 33 ? 125 : h[0x32];
    for (nch = 0, i = 0; i < 32; i++) chmap[i] = h[0x40 + i] < 16 ? nch++ : NONE;
    memset(orders, 255, sizeof orders); in_read(0x60, orders, n); nord = n;
    if ((e = samples(ni ? ni : 1)) != 0) return e;
    in_read(0x60 + n, b, ni * 2); for (i = 0; i < ni; i++) para[i] = LE16(b + i * 2);
    for (i = 0; i < ni; i++) {
        s = smp + i; in_read((u32)para[i] << 4, b, 80); if (b[0] != 1 || b[0x1E]) continue;
        s->len = LE32(b + 0x10); s->loop = LE32(b + 0x14); end = LE32(b + 0x18); s->vol = b[0x1C] > 64 ? 64 : b[0x1C];
        s->c2 = LE32(b + 0x20) > 65535u ? 65535u : LE16(b + 0x20);
        at = ((u32)b[0x0D] << 16 | LE16(b + 0x0E)) << 4;
        if (s->len > in_size) s->len = in_size > at ? in_size - at : 0;         /* a damaged file */
        if (!s->len) continue;
        if (b[0x1F] & 1 && s->loop < end) { if (end < s->len) s->len = end; s->looped = s->loop < s->len; }
        if ((e = load(s, at, b[0x1F] & 4, h[0x2A] != 1)) != 0) return e;
    }
    if (!(pats = (u8 FAR * FAR *)getmem((u32)(npat + 1) * sizeof(u8 FAR *)))) return E_MEMORY;
    in_read(0x60 + n + ni * 2, b, npat * 2); for (i = 0; i < npat; i++) para[i] = LE16(b + i * 2);
    for (i = 0; i < npat; i++) {
        if (!para[i]) continue;
        at = (u32)para[i] << 4; in_read(at, b, 2); len = LE16(b); if (len < 3 || len > 20000) continue;
        if (!(p = (u8 FAR *)getmem(len + 8))) return E_MEMORY;                  /* zeros after it: the reading of a row stops there */
        for (j = 0; j < len; j += k) { k = len - j > IN_BUF ? IN_BUF : len - j; in_read(at + j, b, k); fmemcpy(p + j, b, k); }
        pats[i] = p;
    }
    return ready("S3M, ");
}
