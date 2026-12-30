/* opl.c - music for the AdLib as games recorded it: IMF of id Software, DRO of DOSBox, VGM; and the list that is played
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

u16 FAR *opl_list[OPL_BLOCKS];
static u16 blocks, at; static u8 full;
static u32 now, then;                           /* time of the last word, and of the next */
static i16 shadow[256];

static void word(u16 w)
{
    if (at == OPL_BLOCK - 1 || !blocks) {       /* the last word of a block is not used */
        if (blocks == OPL_BLOCKS || (!opl_list[blocks] && !(opl_list[blocks] = (u16 FAR *)getmem(OPL_BLOCK * 2L)))) { full = 1; if (blocks) opl_list[blocks - 1][at] = STOP; return; }
        blocks++; at = 0;
    }
    opl_list[blocks - 1][at++] = w;
}

int opl_begin(void) { memset(opl_list, 0, sizeof opl_list); return opl_again(); }

int opl_again(void)                             /* from the start, in the same memory */
{
    u16 i;
    blocks = at = 0; full = 0; now = then = 0;
    for (i = 0; i < 256; i++) shadow[i] = -1;
    song.kind = K_OPL; opl_put(1, 0x20);
    return full ? E_MEMORY : OK;
}

void opl_time(u32 ms) { if (ms > then) then = ms; }

static void wait(void)
{
    u32 d = then - now;
    while (d > 255 && !full) { u16 k = d > 65535ul ? 255 : (u16)(d >> 8); word((u16)(k << 8 | LONGWAIT)); d -= (u32)k << 8; }
    if (d && !full) word((u16)((u16)d << 8 | WAIT));
    now = then;
}

void opl_put(u8 reg, u8 val)
{
    if (full || shadow[reg] == val || (reg < 0x20 && reg != 1 && reg != 8) || reg > 0xF5) return;
    if (then != now) wait();
    if (full) return;
    shadow[reg] = val; word((u16)(val << 8 | reg));
}

int opl_end(void) { if (!full) { wait(); if (!full) word(STOP); } song.ms = now; return full && blocks < OPL_BLOCKS ? E_MEMORY : OK; }

/* ---- bytes of the file, one after the other ---- */
static u32 pos, end; static u16 have, next;
static void from(u32 p, u32 e) { pos = p; end = e > in_size ? in_size : e; have = next = 0; }
static u8 get(void)
{
    if (next == have) { u32 n = end > pos ? end - pos : 0; if (!n) return 0; have = n > IN_BUF ? IN_BUF : (u16)n; in_read(pos, in_buf, have); pos += have; next = 0; }
    return in_buf[next++];
}
static int more(void) { return next < have || pos < end; }
static u16 get16(void) { u16 a = get(); return (u16)(a | get() << 8); }
static void skip(u32 n) { if (n < (u16)(have - next)) next += (u16)n; else { pos += n - (have - next); if (pos > end) pos = end; have = next = 0; } }

int imf_open(u16 hz)
{
    u32 ticks = 0, ms = 0; u16 n, d; u8 r, v; int e;
    in_read(0, in_buf, 8); n = LE16(in_buf); if (in_size < 8 || (n & 3)) return E_FORMAT;
    if ((e = opl_begin()) != 0) return e;
    if (n) from(2, (u32)n + 2); else from(0, in_size);
    while (more()) {
        r = get(); v = get(); d = get16(); opl_time(ms); if (r) opl_put(r, v);
        ticks += d; while (ticks >= hz) { ticks -= hz; ms += 1000; }
        opl_time(ms + ticks * 1000 / hz);
    }
    strcpy(song.what, "IMF, AdLib"); return opl_end();
}

int dro_open(void)
{
    u8 *h = in_buf, map[128], sd, ld, r, v, n, second = 0; u32 ms = 0, len; int e;
    in_read(0, h, 160);
    if (LE16(h + 8) == 2) {
        len = LE32(h + 12); sd = h[23]; ld = h[24]; n = h[25]; if (h[21] || h[22] || n > 128) return E_FORMAT;
        memcpy(map, h + 26, n); if ((e = opl_begin()) != 0) return e;
        from(26 + n, 26 + n + len * 2);
        while (more()) {
            r = get(); v = get();
            if (r == sd) ms += v + 1; else if (r == ld) ms += (u32)(v + 1) << 8;
            else if (!(r & 0x80) && r < n) { opl_time(ms); opl_put(map[r], v); }
        }
    } else if (!LE16(h + 8) && LE16(h + 10) < 2) {
        len = LE32(h + 16); n = h[21] || h[22] || h[23] ? 21 : 24; if ((e = opl_begin()) != 0) return e;     /* the kind of card had a byte, and later four */
        from(n, n + len);
        while (more()) {
            r = get();
            if (r == 0) ms += get() + 1; else if (r == 1) ms += (u32)get16() + 1; else if (r == 2) second = 0; else if (r == 3) second = 1;
            else { if (r == 4) r = get(); v = get(); if (!second) { opl_time(ms); opl_put(r, v); } }
        }
    } else return E_FORMAT;
    opl_time(ms); strcpy(song.what, "DRO, AdLib"); return opl_end();
}

int vgm_open(void)
{
    u8 *h = in_buf, c, r, v; u32 t = 0, ms = 0, from_ = 0x40, n; int e;                 /* t: 44100 in a second */
    in_read(0, h, 0x60); if (LE32(h + 8) >= 0x150 && LE32(h + 0x34)) from_ = LE32(h + 0x34) + 0x34;
    if (LE32(h + 8) < 0x151 || (from_ < 0x54 || !LE32(h + 0x50))) { if (from_ < 0x60 || (!LE32(h + 0x54) && !LE32(h + 0x5C))) return E_FORMAT; }       /* no chip that is like the AdLib's */
    if ((e = opl_begin()) != 0) return e;
    from(from_, in_size);
    while (more()) {
        c = get(); n = 0;
        if (c == 0x5A || c == 0x5B || c == 0x5E) { r = get(); v = get(); opl_time(ms + t * 10 / 441); opl_put(r, v); }
        else if (c == 0x61) n = get16(); else if (c == 0x62) n = 735; else if (c == 0x63) n = 882; else if (c == 0x66) break;
        else if (c >> 4 == 7) n = (c & 15) + 1; else if (c >> 4 == 8) n = c & 15;
        else if (c == 0x67) { get(); get(); n = get16(); n |= (u32)get16() << 16; skip(n); n = 0; }
        else skip(c < 0x30 ? 0 : c < 0x40 || c == 0x4F || c == 0x50 ? 1 : c < 0xC0 ? (c >= 0x90 && c < 0xA0 ? (c == 0x93 ? 10 : c == 0x94 ? 1 : c == 0x92 ? 5 : 4) : 2) : c < 0xE0 ? 3 : 4);
        t += n; while (t >= 44100ul) { t -= 44100ul; ms += 1000; }
    }
    opl_time(ms + t * 10 / 441); strcpy(song.what, "VGM, AdLib"); return opl_end();
}

/* CMF of Creative Labs: like MIDI, with instruments of its own and the percussion of the chip */
static const u8 op_of[9] = { 0, 1, 2, 8, 9, 10, 16, 17, 18 };
static u32 varlen(void) { u32 n = 0; u8 b, k = 0; do { b = get(); n = n << 7 | (b & 127); } while (b & 128 && ++k < 4 && more()); return n; }

int cmf_open(void)
{
    static const u16 fnum[12] = { 345, 365, 387, 410, 435, 460, 488, 517, 547, 580, 615, 651 };
    static u8 ins[128][16]; static u8 vc[9], vk[9], vi[9], prog[16]; static u16 va[9];
    u8 *h = in_buf, rhythm = 0, bd = 0, st = 0, b, c, k, v, n, i, m; u32 tick = 0, ms, iat, mat; u16 hz, age = 0; i16 bend = 0; int e;
    in_read(0, h, 40); iat = LE16(h + 6); mat = LE16(h + 8); hz = LE16(h + 12); n = h[36]; if (!hz || !iat || !mat || n > 128) return E_FORMAT;
    if (LE16(h + 14)) { u8 t[40]; in_read(LE16(h + 14), t, 40); song_title(t, 40); }
    memset(ins, 0, sizeof ins); in_read(iat, ins, (u16)n * 16);
    if ((e = opl_begin()) != 0) return e;
    memset(vc, 255, 9); memset(vk, 0, 9); memset(vi, 255, 9); memset(prog, 0, 16); memset(va, 0, sizeof va);
    opl_put(8, 0); opl_put(0xBD, 0xC0); from(mat, in_size);
    while (more()) {
        tick += varlen(); ms = tick / hz * 1000 + tick % hz * 1000 / hz; opl_time(ms); b = get();
        if (b & 0x80) { if (b < 0xF0) st = b; k = b < 0xF0 ? get() : 0; } else { k = b; b = st; }
        c = b & 15;
        if (b >= 0xF0) { if (b == 0xFF) { k = get(); skip(varlen()); if (k == 0x2F) break; } else if (b < 0xF8) skip(varlen()); continue; }
        k &= 127; v = b >> 4 == 12 || b >> 4 == 13 ? 0 : get() & 127;
        switch (b >> 4) {
        case 8: case 9: {
            u8 on = b >> 4 == 9 && v, o; u16 f; u8 *p = ins[prog[c]], blk; u8 lev;
            if (rhythm && c >= 11) {            /* bass drum, snare, tom, cymbal, hi-hat */
                static const u8 ch_of[5] = { 6, 7, 8, 8, 7 }, op[5] = { 19, 20, 18, 21, 17 };
                u8 d = c - 11, bit = 16 >> d; i = ch_of[d];
                if (!on) { bd &= ~bit; opl_put(0xBD, bd); break; }
                bd &= ~bit; opl_put(0xBD, bd);
                if (!d) { opl_put(0x20 + 16, p[0]); opl_put(0x40 + 16, p[2]); opl_put(0x60 + 16, p[4]); opl_put(0x80 + 16, p[6]); opl_put(0xE0 + 16, p[8]); opl_put(0xC6, p[10]); }
                o = op[d]; m = !d; lev = (p[2 + m] & 63) + (u8)((127 - v) >> 3); if (lev > 63) lev = 63;
                opl_put(0x20 + o, p[m]); opl_put(0x40 + o, (p[2 + m] & 0xC0) | lev); opl_put(0x60 + o, p[4 + m]); opl_put(0x80 + o, p[6 + m]); opl_put(0xE0 + o, p[8 + m]);
                f = fnum[k % 12]; blk = k / 12 ? k / 12 - 1 : 0; if (blk > 7) blk = 7; opl_put(0xA0 + i, (u8)f); opl_put(0xB0 + i, (u8)(f >> 8 | blk << 2));
                bd |= bit; opl_put(0xBD, bd); break;
            }
            m = rhythm ? 6 : 9;
            for (i = 0; i < m && !(vc[i] == c && vk[i] == k); i++) ;
            if (i < m) { opl_put(0xB0 + i, 0); vc[i] = 255; va[i] = age++; }            /* the end of it, or it is struck again */
            if (!on) break;
            {                                   /* the voice that has been silent for longest, or else sounding for longest */
                u8 best = 255;
                for (i = 0; i < m; i++) if (vc[i] == 255 && (best == 255 || (u16)(age - va[i]) > (u16)(age - va[best]))) best = i;
                if (best == 255) for (best = 0, i = 1; i < m; i++) if ((u16)(age - va[i]) > (u16)(age - va[best])) best = i;
                i = best;
            }
            opl_put(0xB0 + i, 0); o = op_of[i];
            if (vi[i] != prog[c]) { vi[i] = prog[c]; opl_put(0x20 + o, p[0]); opl_put(0x23 + o, p[1]); opl_put(0x40 + o, p[2]); opl_put(0x60 + o, p[4]); opl_put(0x63 + o, p[5]); opl_put(0x80 + o, p[6]); opl_put(0x83 + o, p[7]); opl_put(0xE0 + o, p[8]); opl_put(0xE3 + o, p[9]); opl_put(0xC0 + i, p[10]); }
            lev = (p[3] & 63) + (u8)((127 - v) >> 3); if (lev > 63) lev = 63; opl_put(0x43 + o, (p[3] & 0xC0) | lev);
            f = (u16)((i16)fnum[k % 12] + bend * (i16)(fnum[k % 12] >> 4) / 128); blk = k / 12 ? k / 12 - 1 : 0; if (blk > 7) blk = 7;
            opl_put(0xA0 + i, (u8)f); opl_put(0xB0 + i, (u8)(0x20 | blk << 2 | (f >> 8 & 3))); vc[i] = c; vk[i] = k; va[i] = age++;
            break; }
        case 11:
            if (k == 0x67) { rhythm = v != 0; bd = rhythm ? 0xE0 : 0xC0; for (i = 6; i < 9; i++) { opl_put(0xB0 + i, 0); vc[i] = vi[i] = 255; } opl_put(0xBD, bd); }
            else if (k == 0x68) bend = v; else if (k == 0x69) bend = -(i16)v;
            else if (k == 0x63) { bd = (u8)((bd & 0x3F) | (v & 3) << 6); opl_put(0xBD, bd); }
            break;
        case 12: prog[c] = n ? k % n : 0; break;
        }
    }
    strcpy(song.what, "CMF, AdLib"); return opl_end();
}
