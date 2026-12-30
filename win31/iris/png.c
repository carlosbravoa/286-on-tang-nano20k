/* png.c - PNG pictures: all colour types and depths, interlaced, transparent
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   What is transparent is shown over white; with WITH_ALPHA (Pictor) the colours stay and the cover comes beside them. */
#include "image.h"
#ifdef WITH_ALPHA
static u8 FAR *cover;
#define COVER(i,a) cover[i] = (a)
#else
#define COVER(i,a)
#endif

static u32 idat;            /* bytes left in this IDAT */
static u8  over;                                /* the data has ended */

/* ---- the bytes of the IDAT chunks ---- */
static u8 NEAR z_more(void)
{
    u32 name;
    for (;;) {
        if (over) return 0;
        if (idat) { idat--; return GETC(); }
        in_skip(4);                             /* the check sum */
        idat = get32be(); name = get32be();
        if (name != 0x49444154L || in_past) { over = 1; idat = 0; }
    }
}
#define ZBYTE() (idat && in_ptr < in_end ? (idat--, *in_ptr++) : z_more())

/* ---- inflate ---- */
u16 zb; u8 zn;   /* zn bits, the lowest first */
static u16 zpast;

static u16 NEAR zbits(u8 n)                          /* n <= 8 */
{
    u16 v;
    if (zn < n) { zb |= (u16)ZBYTE() << zn; zn += 8; if (over && ++zpast > 64) fail(E_DATA); }
    v = zb & ((1u << n) - 1); zb >>= n; zn -= n;
    return v;
}
static u16 NEAR zbits2(u8 n) { u16 v; if (n <= 8) return zbits(n); v = zbits(8); return v | zbits(n - 8) << 8; }

#define FAST 8
typedef struct { u8 len[1 << FAST]; u16 sym[1 << FAST]; u16 count[16]; u16 symbol[288]; u16 first9, index9; } Code;  /* as h_inflate knows it */
Code lit, dist;
u8 rev8[256];                                   /* the bits the other way around */

static void NEAR make_code(Code *c, u8 *len, u16 n)
{
    u16 off[16], next[16], i, k, r, code, l;
    memset(c->count, 0, sizeof c->count); memset(c->len, 0, sizeof c->len);
    for (i = 0; i < n; i++) c->count[len[i]]++;
    c->count[0] = 0;
    off[1] = 0; next[1] = 0;
    for (l = 1; l < 15; l++) { off[l + 1] = off[l] + c->count[l]; next[l + 1] = (next[l] + c->count[l]) << 1; }
    c->first9 = next[9]; c->index9 = off[9];
    for (i = 0; i < n; i++) if ((l = len[i]) != 0) {
        c->symbol[off[l]++] = i; code = next[l]++;
        if (l > FAST) continue;
        for (r = 0, k = l; k; k--) { r = r << 1 | (code & 1); code >>= 1; }
        for (; r < (1u << FAST); r += 1u << l) { c->len[r] = (u8)l; c->sym[r] = i; }
    }
}

static u16 NEAR zsymbol(Code *c)
{
    u16 l; i16 code, first, index, n;
    if (zn < 8) { zb |= (u16)ZBYTE() << zn; zn += 8; if (over && ++zpast > 64) fail(E_DATA); }
    l = c->len[zb & ((1 << FAST) - 1)];
    if (l) { u16 s = c->sym[zb & ((1 << FAST) - 1)]; zb >>= l; zn -= (u8)l; return s; }
    code = first = index = 0;
    for (l = 1; l <= 15; l++) {
        code |= zbits(1); n = c->count[l];
        if (code - n < first) return c->symbol[index + (code - first)];
        index += n; first = (first + n) << 1; code <<= 1;
    }
    fail(E_DATA); return 0;
}

/* ---- where the bytes go: 32 KB of what came last; when that is full, and at the end, the rows are taken out ---- */
u8  FAR *win; u16 wpos; static u16 taken;
static u8 FAR *cur, FAR *prev; static u16 rowlen, rowgot;
static u8 done;
static void NEAR row_done(void);

static void NEAR take_rows(void)
{
    u16 n;
    while (taken < wpos && !done) {
        n = rowlen - rowgot; if (n > wpos - taken) n = wpos - taken;
        fmemcpy(cur + rowgot, win + taken, n); taken += n; rowgot += n;
        if (rowgot == rowlen) row_done();
    }
    if (wpos == 32768u) wpos = taken = 0;
}

#define EMIT(v) { win[wpos] = (v); if (++wpos == 32768u) take_rows(); }

/* the tables of the format */
const u16 lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
const u8  lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
const u16 dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };

static void NEAR inflate(void)
{
    static const u8  order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    static u8 len[320];
    u16 last, type, n, i, k, s, d, nl, nd;
    zb = 0; zn = 0; zpast = 0; wpos = taken = 0;
    for (i = 0; i < 256; i++) for (k = i, rev8[i] = 0, n = 8; n; n--, k >>= 1) rev8[i] = rev8[i] << 1 | (k & 1);
    zbits(8); zbits(8);
    do {
        last = zbits(1); type = zbits(2);
        if (type == 3) fail(E_DATA);
        if (type == 0) {
            zbits(zn & 7); n = zbits(8); n |= zbits(8) << 8; zbits(8); zbits(8);
            for (; n && !done; n--) { EMIT((u8)zbits(8)) if (over) fail(E_DATA); }
            if (done) return;
            continue;
        }
        if (type == 1) {
            for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            make_code(&lit, len, 288);
            for (i = 0; i < 30; i++) len[i] = 5;
            make_code(&dist, len, 30);
        } else {
            nl = zbits(5) + 257; nd = zbits(5) + 1; k = zbits(4) + 4;
            if (nl > 286 || nd > 30) fail(E_DATA);
            memset(len, 0, 19);
            for (i = 0; i < k; i++) len[order[i]] = (u8)zbits(3);
            make_code(&lit, len, 19);
            for (i = 0; i < nl + nd; ) {
                s = zsymbol(&lit);
                if (s < 16) { len[i++] = (u8)s; continue; }
                k = 0;
                if (s == 16) { if (!i) fail(E_DATA); k = len[i - 1]; n = 3 + zbits(2); }
                else if (s == 17) n = 3 + zbits(3); else n = 11 + zbits(7);
                if (i + n > nl + nd) fail(E_DATA);
                while (n--) len[i++] = (u8)k;
            }
            make_code(&dist, len + nl, nd); make_code(&lit, len, nl);
        }
        for (;;) {
#ifndef HOST
            n = (u16)(in_end - in_ptr); if (idat < n) n = (u16)idat;
            if (n > 20) {               /* most of it is done here */
                u8 *was = in_ptr;
                s = h_inflate(n); idat -= (u16)(in_ptr - was);
                if (s == 1) break;
                if (s) fail(E_DATA);
            }
#endif
            s = zsymbol(&lit);
            if (s < 256) { EMIT((u8)s) if (done) return; continue; }
            if (s == 256) break;
            s -= 257; if (s > 28) fail(E_DATA);
            n = lbase[s] + (lext[s] ? zbits(lext[s]) : 0);
            s = zsymbol(&dist); if (s > 29) fail(E_DATA);
            d = dbase[s]; if (s > 3) d += zbits2((u8)((s >> 1) - 1));
            for (d = (wpos - d) & 0x7FFF; n; n--) {
                EMIT(win[d]) d = (d + 1) & 0x7FFF;
            }
        }
        if (done) return;
    } while (!last);
    take_rows();
}

/* ---- rows ---- */
static u16 width, height, pw, ph, y; static u8 depth, ctype, lace, pass, chans, bpp;
static u8  plte[256][3], alpha[256]; static u16 tr[3]; static u8 has_tr;
static u8 FAR *rgb;
static const u8 x0[8] = { 0,4,0,2,0,1,0, 0 }, dx[8] = { 8,8,4,4,2,2,1, 1 }, y0[8] = { 0,0,4,0,2,0,1, 0 }, dy[8] = { 8,8,8,4,4,2,2, 1 };

static void NEAR new_pass(void)
{
    for (; pass < 7; pass++) {
        pw = (u16)(((u32)width - x0[pass] + dx[pass] - 1) / dx[pass]); ph = (u16)(((u32)height - y0[pass] + dy[pass] - 1) / dy[pass]);
        if (width > x0[pass] && height > y0[pass]) break;
    }
    if (pass == 7) { done = 1; return; }
    rowlen = 1 + (u16)(((u32)pw * chans * depth + 7) >> 3);
    y = 0; rowgot = 0;
    fmemset(prev, 0, rowlen);
}

#ifdef HOST
static void h_filter(u16 kind, u8 *p, u8 *u, u16 n, u16 bpp)
{
    u8 *a = p - bpp, *c = u - bpp; i16 e, f, g;
    for (; n; n--, p++, u++, a++, c++) switch (kind) {
    case 1: *p += *a; break;
    case 2: *p += *u; break;
    case 3: *p += (*a + *u) >> 1; break;
    default:
        e = (i16)*u - *c; f = (i16)*a - *c; g = e + f;          /* distances to left, above, corner */
        if (e < 0) e = -e;
        if (f < 0) f = -f;
        if (g < 0) g = -g;
        *p += e <= f && e <= g ? *a : f <= g ? *u : *c;
    }
}
#endif

static void NEAR unfilter(void)
{
    u8 FAR *p = cur + 1, FAR *u = prev + 1; u16 n = rowlen - 1, i, k = cur[0];
    if (!k || k > 4) return;
    if (k == 2) { h_filter(2, p, u, n, 0); return; }
    for (i = 0; i < bpp && n; i++, n--, p++, u++) if (k == 3) *p += *u >> 1; else if (k == 4) *p += *u;         /* nothing to the left */
    if (n) h_filter(k, p, u, n, bpp);
}

static u8 NEAR over_white(u8 v, u8 a)
{
#ifdef WITH_ALPHA
    (void)a; return v;
#else
    u16 t;
    if (a == 255) return v;
    t = (u16)v * a + (u16)255 * (255 - a) + 128;
    return (u8)((t + (t >> 8)) >> 8);
#endif
}

static void NEAR row_done(void)
{
    u8 FAR *s = cur + 1, FAR *d = rgb; u16 x, v, i, st = depth == 16 ? 2 : 1; u8 a, k, mask;
    unfilter();
#ifdef WITH_ALPHA
    fmemset(cover, 255, pw);
#endif
    if (depth < 8) {
        mask = (u8)((1 << depth) - 1); k = 8;
        for (x = pw; x; x--, d += 3) {
            k -= depth; v = (*s >> k) & mask; if (!k) { k = 8; s++; }
            COVER(pw - x, ctype == 3 ? alpha[v] : has_tr && v == tr[0] ? 0 : 255);
            if (ctype == 3) { d[0] = plte[v][0]; d[1] = plte[v][1]; d[2] = plte[v][2]; }
            else { a = has_tr && v == tr[0] ? 255 : (u8)(v * (255 / mask)); d[0] = a; d[1] = a; d[2] = a; }
        }
    } else if (ctype == 3) for (x = pw; x; x--, d += 3) { v = *s++; COVER(pw - x, alpha[v]); d[0] = plte[v][0]; d[1] = plte[v][1]; d[2] = plte[v][2]; }
    else if (ctype == 0 || ctype == 4) for (x = pw; x; x--, d += 3) {
        a = *s;
        if (has_tr && (depth == 16 ? ((u16)s[0] << 8 | s[1]) : s[0]) == tr[0]) { a = 255; COVER(pw - x, 0); }
        s += st;
        if (ctype == 4) { COVER(pw - x, *s); a = over_white(a, *s); s += st; }
        d[0] = a; d[1] = a; d[2] = a;
    } else if (ctype == 2 && !has_tr && st == 1) d = s;         /* as they are */
    else for (x = pw; x; x--, d += 3) {
        d[0] = s[0]; d[1] = s[st]; d[2] = s[st + st];
        if (has_tr) {
            for (i = 0; i < 3 && (st == 2 ? ((u16)s[i * 2] << 8 | s[i * 2 + 1]) : s[i]) == tr[i]; i++) ;
            if (i == 3) { d[0] = d[1] = d[2] = 255; COVER(pw - x, 0); }
        }
        s += st * 3;
        if (ctype == 6) {
            a = *s; s += st; COVER(pw - x, a);
            if (a != 255) { d[0] = over_white(d[0], a); d[1] = over_white(d[1], a); d[2] = over_white(d[2], a); }
        }
    }
#ifdef WITH_ALPHA
    row_alpha = cover;
#endif
    s = ctype == 2 && !has_tr && st == 1 ? cur + 1 : rgb;
    if (!lace) { out_row(s); y++; if (y == height) done = 1; }
    else {
        out_some(y0[pass] + y * dy[pass], x0[pass], dx[pass], pw, s);
        if (!(y & 7)) poll();
        y++;
    }
    s = prev; prev = cur; cur = s; rowgot = 0;
    if (lace && y == ph) { pass++; new_pass(); }
}

void read_png(void)
{
    u32 len, name, w, h; u16 i, n; u8 seen = 0;
    in_ptr += 8; has_tr = 0; done = 0; over = 0;
    memset(alpha, 255, sizeof alpha); memset(plte, 0, sizeof plte);
    for (;;) {
        len = get32be(); name = get32be();
        if (in_past) fail(E_DATA);
        if (name == 0x49484452L) {              /* IHDR */
            w = get32be(); h = get32be(); depth = GETC(); ctype = GETC(); GETC(); GETC(); lace = GETC(); len -= 13;
            if (!w || !h) fail(E_DATA);
            if (w > 21000 || h > 65000L) fail(E_SIZE);
            width = src_w = (u16)w; height = src_h = (u16)h;
            chans = ctype == 2 ? 3 : ctype == 4 ? 2 : ctype == 6 ? 4 : 1;
            if (ctype > 6 || ctype == 1 || ctype == 5 || lace > 1) fail(E_DATA);
            if (depth != 8 && depth != 16 && ((depth != 1 && depth != 2 && depth != 4) || chans > 1)) fail(E_DATA);
            if (depth == 16 && ctype == 3) fail(E_DATA);
            bpp = depth == 16 ? chans * 2 : chans;
            if (w * chans * depth / 8 > 64000L) fail(E_SIZE);
            seen = 1;
        } else if (name == 0x504C5445L) {       /* PLTE */
            for (i = 0; i < 256 && len >= 3; i++, len -= 3) { plte[i][0] = GETC(); plte[i][1] = GETC(); plte[i][2] = GETC(); }
        } else if (name == 0x74524E53L && seen) {       /* tRNS */
            if (ctype == 3) for (i = 0; i < 256 && len; i++, len--) alpha[i] = GETC();
            else if (ctype == 0 && len >= 2) { tr[0] = get16be(); len -= 2; has_tr = 1; }
            else if (ctype == 2 && len >= 6) { for (i = 0; i < 3; i++) tr[i] = get16be(); len -= 6; has_tr = 1; }
        } else if (name == 0x49444154L) break;  /* IDAT */
        else if (name == 0x49454E44L) fail(E_DATA);
        in_skip(len + 4);
    }
    if (!seen) fail(E_DATA);
    for (i = 0; i < 256; i++) if (alpha[i] != 255) for (n = 0; n < 3; n++) plte[i][n] = over_white(plte[i][n], alpha[i]);
    idat = len;
    out_begin(width, height);
    n = (u16)(((u32)width * chans * depth + 7) >> 3) + 16;
    cur = getmem(n); prev = getmem(n); rgb = getmem(width * 3 + 24); win = getmem(32768u);
#ifdef WITH_ALPHA
    cover = getmem(width + 8);
#endif
    fmemset(win, 0, 32768u);
    pass = lace ? 0 : 7;
    if (lace) new_pass();
    else { pw = width; ph = height; rowlen = n - 15; y = 0; rowgot = 0; fmemset(prev, 0, n); }
    inflate();
    out_end();
}
