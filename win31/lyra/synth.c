/* synth.c - MIDI (MID, RMI, and MUS of Doom) on the AdLib: nine voices, the instruments of Freedoom
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

const u8 FAR *gm_bank;
#define VOICES 9
#define NOBODY 255
typedef struct { u8 chan, key, on, held, second; u16 age; const u8 FAR *ins, FAR *made; u8 add, note; } Voice;     /* on: the key is down; held: by the pedal */
typedef struct { u8 prog, vol, expr, pedal, range, rpn_h, rpn_l; i16 bend; } Part;
static Voice vo[VOICES]; static Part part[16]; static u16 age;
static const u8 ops[VOICES] = { 0, 1, 2, 8, 9, 10, 16, 17, 18 };

/* 40 log10(127 / v) decibels, in steps of 0.75 */
static const u8 quiet[128] = { 63, 63, 63, 63, 63, 63, 63, 63, 63, 61, 59, 57, 55, 53, 51, 49, 48, 47, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 33, 32, 31, 31, 30, 29, 29, 28, 27, 27, 26, 26, 25, 25, 24, 24, 23, 23,
    22, 22, 21, 21, 20, 20, 19, 19, 19, 18, 18, 17, 17, 17, 16, 16, 16, 15, 15, 14, 14, 14, 13, 13, 13, 13, 12, 12, 12, 11, 11, 11, 10, 10, 10, 10, 9, 9, 9, 8, 8, 8, 8, 7, 7, 7, 7, 6, 6, 6, 6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 4, 3, 3, 3, 3, 3, 2, 2, 2,
    2, 2, 1, 1, 1, 1, 1, 0, 0, 0 };
/* the frequency of the notes of an octave, 8 steps in a semitone, for the block of the octave */
static const u16 fnum[97] = {
    345, 347, 350, 352, 355, 358, 360, 363, 365, 368, 371, 373, 376, 379, 382, 384, 387, 390, 393, 396, 398, 401, 404, 407,
    410, 413, 416, 419, 422, 425, 428, 431, 435, 438, 441, 444, 447, 450, 454, 457, 460, 464, 467, 470, 474, 477, 481, 484,
    488, 491, 495, 498, 502, 506, 509, 513, 517, 520, 524, 528, 532, 536, 540, 544, 547, 551, 555, 559, 563, 568, 572, 576,
    580, 584, 588, 593, 597, 601, 606, 610, 615, 619, 623, 628, 633, 637, 642, 646, 651, 656, 661, 665, 670, 675, 680, 685,
    690 };

static void level(u8 i)
{
    Voice *v = vo + i; Part *p = part + v->chan; const u8 FAR *q = v->ins; u16 a = v->add + (u16)quiet[p->vol] + quiet[p->expr], t;
    t = q[12] + a; opl_put(0x43 + ops[i], (u8)(q[11] | (t > 63 ? 63 : t)));
    t = q[5]; if (q[6] & 1) t += a;             /* the modulator is heard as well */
    opl_put(0x40 + ops[i], (u8)(q[4] | (t > 63 ? 63 : t)));
}

static void pitch(u8 i)                         /* key 0 of the instruments is an octave above that of MIDI */
{
    Voice *v = vo + i; i16 n = (i16)v->note * 32 + (i16)(IMUL(part[v->chan].bend, part[v->chan].range * 32) >> 13), b, k; u16 f; const u8 FAR *head = v->ins - (v->second ? 20 : 4);
    if (v->second) n += (i16)(head[2] >> 1) - 64;
    if (n < 0) n = 0;
    b = n / 384; n %= 384; k = n >> 2; f = fnum[k] + (u16)((fnum[k + 1] - fnum[k]) * (n & 3) >> 2);
    if (b > 7) { b = 7; }
    opl_put(0xA0 + i, (u8)f); opl_put(0xB0 + i, (u8)(f >> 8 | b << 2 | (v->on || v->held ? 0x20 : 0)));
}

static void off(u8 i) { Voice *v = vo + i; if (v->on || v->held) { v->on = v->held = 0; v->age = age++; if (v->ins) pitch(i); } }

void syn_reset(void)
{
    u8 i;
    memset(vo, 0, sizeof vo); age = 0;
    for (i = 0; i < 16; i++) { Part *p = part + i; p->prog = 0; p->vol = 100; p->expr = 127; p->pedal = 0; p->range = 2; p->rpn_h = p->rpn_l = 127; p->bend = 0; }
    for (i = 0; i < VOICES; i++) { vo[i].chan = NOBODY; opl_put(0x40 + ops[i], 63); opl_put(0x43 + ops[i], 63); opl_put(0xB0 + i, 0); }
    opl_put(8, 0); opl_put(0xBD, 0);
}

static u8 find(u8 must)
{
    u8 i, best = NOBODY; u16 a, most = 0;
    for (i = 0; i < VOICES; i++) if (!vo[i].on && !vo[i].held) { a = vo[i].chan == NOBODY ? 0xFFFF : age - vo[i].age; if (best == NOBODY || a > most) { best = i; most = a; } }
    if (best != NOBODY || !must) return best;
    /* all are sounding: the second voice of somebody, or what the pedal holds, or else the oldest */
    for (i = 0; i < VOICES; i++) { a = (age - vo[i].age) >> 2; if (vo[i].second) a += 0x8000; else if (!vo[i].on) a += 0x4000; if (best == NOBODY || a > most) { best = i; most = a; } }
    off(best); return best;
}

static void begin(u8 i, u8 chan, u8 key, u8 vel, const u8 FAR *ins, u8 second)
{
    Voice *v = vo + i; const u8 FAR *q = ins + (second ? 20 : 4); u8 o = ops[i]; i16 n;
    v->chan = chan; v->key = key; v->on = 1; v->held = 0; v->second = second; v->age = age++; v->ins = q; v->add = (u8)(quiet[vel] * 3 >> 2);
    if (ins[0] & 1) n = ins[3]; else { n = (chan == 9 ? 60 : key) + (i16)LE16(q + 14); while (n < 0) n += 12; while (n > 95) n -= 12; }
    v->note = (u8)n;
    if (v->made != q) {
        v->made = q; opl_put(0x20 + o, q[0]); opl_put(0x60 + o, q[1]); opl_put(0x80 + o, q[2]); opl_put(0xE0 + o, q[3]); opl_put(0xC0 + i, q[6]);
        opl_put(0x23 + o, q[7]); opl_put(0x63 + o, q[8]); opl_put(0x83 + o, q[9]); opl_put(0xE3 + o, q[10]);
    }
    level(i); pitch(i);
}

void syn_note(u8 chan, u8 key, u8 vel)
{
    u8 i, k; const u8 FAR *ins; chan &= 15; key &= 127;
    for (i = 0; i < VOICES; i++) if (vo[i].chan == chan && vo[i].key == key && (vo[i].on || (vel && vo[i].held))) {
        if (!vel && part[chan].pedal) { vo[i].on = 0; vo[i].held = 1; } else off(i);
    }
    if (!vel) return;
    if (chan == 9) { if (key < 35 || key > 81) return; ins = gm_bank + (128 + key - 35) * 36; } else ins = gm_bank + (u16)part[chan].prog * 36;
    i = find(1); begin(i, chan, key, vel, ins, 0);
    if (ins[0] & 4 && (k = find(0)) != NOBODY) begin(k, chan, key, vel, ins, 1);
}

static void all_off(u8 chan) { u8 i; for (i = 0; i < VOICES; i++) if (vo[i].chan == chan) off(i); }

void syn_control(u8 chan, u8 num, u8 val)
{
    Part *p; u8 i, lev = 0; chan &= 15; p = part + chan; val &= 127;
    switch (num) {
    case 7: p->vol = val; lev = 1; break;
    case 11: p->expr = val; lev = 1; break;
    case 64: p->pedal = val >= 64; if (!p->pedal) for (i = 0; i < VOICES; i++) if (vo[i].chan == chan && vo[i].held) off(i); break;
    case 100: p->rpn_l = val; break;
    case 101: p->rpn_h = val; break;
    case 98: case 99: p->rpn_h = 127; break;
    case 6: if (!p->rpn_h && !p->rpn_l) p->range = val > 24 ? 24 : val; break;
    case 121: p->expr = 127; p->bend = 0; p->rpn_h = p->rpn_l = 127; syn_control(chan, 64, 0); lev = 1; break;
    case 120: case 123: all_off(chan); break;
    }
    if (lev) for (i = 0; i < VOICES; i++) if (vo[i].chan == chan && (vo[i].on || vo[i].held)) level(i);
}

void syn_program(u8 chan, u8 num) { part[chan & 15].prog = num & 127; }
void syn_bend(u8 chan, i16 by) { u8 i; chan &= 15; part[chan].bend = by; for (i = 0; i < VOICES; i++) if (vo[i].chan == chan && (vo[i].on || vo[i].held)) pitch(i); }

/* ---- files: all of it in memory, as the tracks go on at the same time ---- */
static u8 FAR *all; static u32 size;
static int whole(u32 from, u32 n)
{
    u32 k; u16 m; if (n > in_size) n = in_size; if (!(all = (u8 FAR *)getmem(n + 16))) return E_MEMORY;
    for (size = n, k = 0; k < n; k += m) { m = n - k > IN_BUF ? IN_BUF : (u16)(n - k); if (!in_read(from + k, in_buf, m)) break; fmemcpy(AT(all, k), in_buf, m); }
    return OK;
}

typedef struct { u32 at, end, tick; u8 st, done; } Track;
#define TRACKS 64
static u8 one(Track *t) { u8 b; if (t->at >= t->end) return 0; b = *AT(all, t->at); t->at++; return b; }   /* AT is a macro: it looks twice */
static u32 var(Track *t) { u32 n = 0; u8 b, k = 0; do { b = one(t); n = n << 7 | (b & 127); } while (b & 128 && ++k < 4); return n; }

/* Files made for Windows 3.1, as CANYON.MID, have the song twice: channels 1 to 10 for large synthesizers, and 13 to 16, with the
   drums in 16, for small ones as the AdLib.  Few others leave only 11 and 12 empty, and those do not repeat their notes */
static u32 hit[2][140], count[2], same[2]; static u16 used;
static void twice(u8 chan, u8 key, u32 tick)
{
    u8 low = chan < 12, drum = chan == 9 || chan == 15, k = drum ? key : 128 + key % 12;
    used |= 1 << chan; tick++;
    if (hit[low][k] == tick) return;            /* a chord counts once */
    hit[low][k] = tick; if (!low) count[drum]++;
    if (hit[!low][k] == tick) same[drum]++;
}
static int is_twice(void) { return !(used & 0x0C00) && count[0] && count[1] && same[0] * 4 >= count[0] * 3 && same[1] * 8 >= count[1] * 3; }

static int mid_play(u8 small);
int mid_open(void)
{
    int e; u32 p = 0; u8 h[4];
    in_read(0, h, 4); if (h[0] == 'R') p = 20;
    if ((e = whole(p, in_size - p)) != 0) return e;
    memset(hit, 0, sizeof hit); memset(count, 0, sizeof count); memset(same, 0, sizeof same); used = 0;
    if ((e = mid_play(0)) == OK && is_twice()) e = mid_play(1);
    if (e) return e;
    strcpy(song.what, "MIDI, AdLib"); return opl_end();
}

static int mid_play(u8 small)                   /* small: only channels 13 to 16 */
{
    static Track tr[TRACKS]; Track *t; u16 n = 0, i, div; u32 p = 0, len, now = 0, tempo = 500000ul, us = 0, rem = 0, ms = 0, d; int e; u8 h[24], b, k, v;
    fmemcpy(h, all, 14); div = BE16(h + 12); if (!div || memcmp(h, "MThd", 4)) return E_FORMAT;
    if (div & 0x8000) { div = (u16)((256 - (div >> 8)) * (div & 255)); tempo = 1000000ul; if (!div) return E_FORMAT; }       /* parts of a second */
    p = 8 + BE32(h + 4);
    while (p + 8 <= size && n < TRACKS) {
        for (i = 0; i < 8; i++) h[i] = *AT(all, p + i);
        len = BE32(h + 4); p += 8; if (len > size - p) len = size - p;
        if (!memcmp(h, "MTrk", 4)) { t = tr + n++; t->at = p; t->end = p + len; t->st = 0; t->done = !len; t->tick = len ? var(t) : 0; }
        p += len;
    }
    if (!n) return E_FORMAT;
    if ((e = small ? opl_again() : opl_begin()) != 0) return e;
    syn_reset();
    for (;;) {
        for (t = NULL, i = 0; i < n; i++) if (!tr[i].done && (!t || tr[i].tick < t->tick)) t = tr + i;
        if (!t) break;
        for (d = t->tick - now, now = t->tick; d; ) {           /* ticks of tempo / div millionths of a second */
            u16 k_ = d > 250 ? 250 : (u16)d; u32 x = tempo * k_ + rem; us += x / div; rem = x % div; d -= k_;
            while (us >= 1000000ul) { us -= 1000000ul; ms += 1000; }
            if (ms > 7200000ul) break;          /* two hours: a damaged file */
        }
        if (ms > 7200000ul) break;
        b = one(t);
        if (b < 0x80) { k = b; b = t->st; } else { if (b < 0xF0) t->st = b; k = b < 0xF0 ? one(t) : 0; }
        if (b == 0xFF) {
            k = one(t); len = var(t); if (len > t->end - t->at) len = t->end - t->at;
            if (k == 0x51 && len >= 3 && !(BE16(h) == 0xFFFF)) { tempo = (u32)*AT(all, t->at) << 16 | (u32)*AT(all, t->at + 1) << 8 | *AT(all, t->at + 2); if (!tempo) tempo = 500000ul; }
            else if (k == 3 && !song.name[0] && t == tr && len) { u8 s[64]; for (i = 0; i < len && i < 63; i++) s[i] = *AT(all, t->at + i); s[i] = 0; song_title(s, 63); }
            if (k == 0x2F) t->done = 1;
            t->at += len;
        } else if (b >= 0xF0) { len = var(t); t->at += len > t->end - t->at ? t->end - t->at : len; }
        else if (b >= 0x80) {
            v = b >> 4 == 12 || b >> 4 == 13 ? 0 : one(t);
            opl_time(ms + us / 1000);
            if (!small) { if (b >> 4 == 9 && v & 127) twice(b & 15, k & 127, now); }
            else if ((b & 15) < 12) b = 0;
            else if ((b & 15) == 15) b -= 6;    /* the drums, to channel 10 */
            switch (b >> 4) {
            case 8: syn_note(b, k, 0); break;
            case 9: syn_note(b, k, v & 127); break;
            case 11: syn_control(b, k, v); break;
            case 12: syn_program(b, k); break;
            case 14: syn_bend(b, (i16)(((v & 127) << 7 | (k & 127)) - 8192)); break;
            }
        }
        if (t->at >= t->end) t->done = 1;
        if (!t->done) t->tick += var(t);
    }
    opl_time(ms + us / 1000); for (i = 0; i < VOICES; i++) off((u8)i);
    return OK;
}

int mus_open(void)                              /* 140 ticks in a second */
{
    static const u8 ctl[15] = { 0, 0, 1, 7, 10, 11, 91, 93, 64, 67, 120, 123, 126, 127, 121 };
    static Track t; u8 h[16], b, c, k, v, last[16]; u32 tick = 0, ms = 0; int e;
    in_read(0, h, 16); if ((e = whole(LE16(h + 6), LE16(h + 4))) != 0) return e;
    if ((e = opl_begin()) != 0) return e;
    syn_reset(); memset(last, 100, 16); t.at = 0; t.end = size;
    while (t.at < t.end) {
        do {
            b = one(&t); c = b & 15; c = c == 15 ? 9 : c == 9 ? 15 : c; opl_time(ms);
            switch (b >> 4 & 7) {
            case 0: syn_note(c, one(&t), 0); break;
            case 1: k = one(&t); if (k & 128) last[c] = one(&t) & 127; syn_note(c, k & 127, last[c] ? last[c] : 1); break;
            case 2: v = one(&t); syn_bend(c, (i16)(v - 128) * 64); break;
            case 3: k = one(&t); if (k < 15) syn_control(c, ctl[k], 0); break;
            case 4: k = one(&t); v = one(&t); if (!k) syn_program(c, v); else if (k < 15) syn_control(c, ctl[k], v > 127 ? 127 : v); break;
            case 6: t.at = t.end; b = 0x80; break;
            }
        } while (!(b & 0x80) && t.at < t.end);
        if (t.at < t.end) tick += var(&t);
        ms = tick / 140 * 1000 + tick % 140 * 50 / 7;
    }
    opl_time(ms); for (k = 0; k < VOICES; k++) off(k);
    strcpy(song.what, "MUS, AdLib"); return opl_end();
}
