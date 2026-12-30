/* quant.c - from 24 bits to a palette of the picture's own
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Few colours: just these, exactly.  Only greys: the 64 that a VGA has.  Otherwise the colours are counted with 5 bits each,
   the box of them that varies most is cut in two until there are enough boxes, and the rows are drawn with
   the error of each point spread over its neighbours (half to the next one, a quarter to each of two below). */
#include "image.h"

u8  pal[256][3];
u16 pal_n;
static u8 mode;                         /* 0 exact, 1 greys, 2 colours; 1 and 2 with the error spread */

/* A VGA has 6 bits for each of red, green, blue: the palette has only such colours, so that the error that
   is spread is the one that will be seen. */
#define VGA6(v) ((u8)(((u16)(((v) * 63u + 127) / 255) * 255u) / 63))

/* ---- exact ---- */
#define HASHES 1024
static u8  hpal[HASHES];                /* number of the colour + 1 */

static u16 NEAR look(u8 r, u8 g, u8 b)       /* its place, or the free place for it */
{
    u16 h = (u16)((((u16)r << 4) ^ ((u16)g << 2) ^ b ^ ((u16)g >> 3)) & (HASHES - 1)); u8 n, *p;
    while ((n = hpal[h]) != 0) {
        p = pal[n - 1];
        if (p[0] == r && p[1] == g && p[2] == b) break;
        h = (h + 1) & (HASHES - 1);
    }
    return h;
}

static u8 NEAR few(u16 most)
{
    u16 x, y, h; u8 FAR *p; u8 r = 0, g = 0, b = 0, any = 0;
    memset(hpal, 0, sizeof hpal); pal_n = 0;
    for (y = 0; y < pic.h; y++) {
        p = grid_row(&pic, y);
        for (x = pic.w; x; x--, p += 3) {
            if (p[0] == r && p[1] == g && p[2] == b && any) continue;
            r = p[0]; g = p[1]; b = p[2]; any = 1;
            h = look(r, g, b);
            if (hpal[h]) continue;
            if (pal_n == most) return 0;
            pal[pal_n][0] = r; pal[pal_n][1] = g; pal[pal_n][2] = b; hpal[h] = (u8)++pal_n;
        }
        if (!(y & 15)) poll();
    }
    return 1;
}

/* ---- greys ---- */
static u8 ramp[256];

static u8 NEAR greys(u16 step)
{
    u16 x, y; u8 FAR *p; u8 v;
    for (y = 0; y < pic.h; y += step) {
        p = grid_row(&pic, y);
        for (x = pic.w; x; x--, p += 3) { v = p[0]; if (v != p[1] || v != p[2]) return 0; }
    }
    return 1;
}

/* ---- counting and cutting ---- */
typedef struct { u16 from, n; u32 var; u8 axis, mid; u32 sum[3], total; } Box;
static Box FAR *box;
static u16 FAR *cell, FAR *count;       /* the colours there are, 5 bits each, and how often */
#define CELLS 16000
static const u8 shift[3] = { 10, 5, 0 };

u8  lob[256]; u16 hir[256], hig[256];   /* 8 bits to 5, in their place */
u16 bins[96];

static void NEAR fives(void)
{
    u16 i;
    for (i = 0; i < 256; i++) { hir[i] = (i >> 3) << 10; hig[i] = (i >> 3) << 5; lob[i] = (u8)(i >> 3); }
}

#ifdef HOST
static void h_count(u8 *p, u16 *t, u16 n, u16 step) { for (; n; n--, p += step) t[hir[p[0]] | hig[p[1]] | lob[p[2]]]++; }
static void h_bins(u16 *p, u16 *m, u16 n) { for (; n; n--, p++, m++) { bins[*p >> 10] += *m; bins[32 + (*p >> 5 & 31)] += *m; bins[64 + (*p & 31)] += *m; } }
static u16 h_split(u16 *p, u16 *m, u16 n, u16 mask, u16 top)
{
    u16 i = 0, t;
    while (i < n) {
        if ((p[i] & mask) <= top) { i++; continue; }
        n--; t = p[i]; p[i] = p[n]; p[n] = t; t = m[i]; m[i] = m[n]; m[n] = t;
    }
    return i;
}
#endif

static void NEAR measure(Box FAR *b)
{
    u32 s, q, v, best = 0; u16 x, n, *p = bins; u8 a;
    memset(bins, 0, sizeof bins); h_bins(cell + b->from, count + b->from, b->n);
    for (x = n = 0; x < 32; x++) n += bins[x];
    b->var = 0; b->axis = 0; b->mid = 0; b->total = n;
    for (a = 0; a < 3; a++) {
        for (x = 0, s = q = 0; x < 32; x++, p++) if (*p) { s += UMUL(*p, x); q += UMUL(*p, x * x); }
        b->sum[a] = s;
        v = (s << 6) / n; v = (s * v + 32) >> 6; v = q > v ? q - v : 0;
        if (a < 2) v = a ? v * 3 : v + v;               /* the eye sees green best, blue worst */
        if (v > best) { best = v; b->var = v; b->axis = a; b->mid = (u8)(s / n); }
    }
}

static void NEAR cut(u16 most)
{
    u16 i, j, bi; u8 sh; u32 best; Box FAR *b, FAR *c; u16 x;
    for (pal_n = 1; pal_n < most; pal_n++) {
        best = 0; bi = 0;
        for (i = 0, b = box; i < pal_n; i++, b++) if (b->var > best) { best = b->var; bi = i; }
        if (!best) break;
        b = &box[bi]; c = &box[pal_n]; sh = shift[b->axis];
        i = b->from + h_split(cell + b->from, count + b->from, b->n, 31u << sh, (u16)b->mid << sh);     /* up to mid on the left */
        c->from = i; c->n = b->from + b->n - i; b->n = i - b->from;
        if (!c->n || !b->n) { b->n += c->n; b->var = 0; pal_n--; continue; }
        measure(b); measure(c);
        if (!(pal_n & 15)) poll();
    }
    for (i = 0, b = box; i < pal_n; i++, b++) for (j = 0; j < 3; j++) {
        x = (u16)((b->sum[j] * 255 + b->total * 15) / (b->total * 31));
        pal[i][j] = VGA6(x > 255 ? 255 : x);
    }
}

static void NEAR counted(u16 most)
{
    u16 y, c, i, n = 0, sx, off; u16 FAR *q, FAR *all;
    fives();
    all = getmem(0);                    /* counts of all 32768 colours of 5 bits */
    fmemset(all, 0, 32768u); fmemset(all + 16384, 0, 32768u);
    /* about 60000 points are enough, and no count can go over */
    for (sx = 1; UMUL(pic.w, pic.h) / sx > 60000L; sx++) ;
    for (y = 0, off = 0; y < pic.h; y++) {
        if (off < pic.w) h_count(grid_row(&pic, y) + off * 3, all, (pic.w - off + sx - 1) / sx, sx * 3);
        off = (off + (sx >> 1) + 1) % sx;
        if (!(y & 15)) poll();
    }
    cell = getmem(CELLS * 2); count = getmem(CELLS * 2); box = getmem(MAX_COLORS * sizeof(Box));
    for (i = 1; ; i <<= 1) {            /* too many different ones: without the rarest */
        n = 0;
        for (c = 0, q = all; c < 32768u; c++, q++)
            if (*q >= i) { if (n < CELLS) { cell[n] = c; count[n] = *q; } n++; }
        if (n && n <= CELLS) break;
        if (!n) { n = 1; cell[0] = 0; count[0] = 1; break; }
    }
    box[0].from = 0; box[0].n = n; measure(&box[0]);
    cut(most);
}

void make_palette(u16 most)
{
    u16 i;
    if (most > MAX_COLORS) most = MAX_COLORS;
    if (few(most)) {
        mode = 0;
        for (i = 0; i < pal_n && pal[i][0] == pal[i][1] && pal[i][0] == pal[i][2]; i++) ;
        if (i < pal_n || pal_n <= 64) return;
    } else if (!greys(17) || !greys(1)) { mode = 2; counted(most); return; }
    mode = 1; pal_n = 64;
    for (i = 0; i < 64; i++) pal[i][0] = pal[i][1] = pal[i][2] = (u8)(i * 255 / 63);
    for (i = 0; i < 256; i++) ramp[i] = (u8)((i * 63 + 127) / 255);
}

void fixed_palette(const u8 *rgb, u16 n)
{
    mode = 2; pal_n = n; memcpy(pal, rgb, n * 3);
}

/* ---- the nearest colour, for every 5 bit colour: found 128 at a time, when one of them is first asked for ---- */
u8  FAR *near_;                         /* number of the colour + 1 */
static u16 sq2[128], sq3[128], sq1[128];        /* squares, of -64 ... 63 */
static u8  p6[256][3];
static u16 FAR *far_;                   /* least, and 5120 further greatest, distance of 256 colours to 8 + 8 + 4 ranges */
u16 lo[256], best[128]; u8 who[128];
#define P5(v) ((u8)((v) << 1 | (v) >> 4))       /* 5 bits to 6 */

#ifdef HOST
static u16 h_lo(u16 *t, u16 r, u16 g, u16 b, u16 n)
{
    u16 i, m, lim = 0xFFFFu; r /= 2; g /= 2; b /= 2;
    for (i = 0; i < n; i++) { lo[i] = t[r + i] + t[g + i] + t[b + i]; m = t[5120 + r + i] + t[5120 + g + i] + t[5120 + b + i]; if (m < lim) lim = m; }
    return lim;
}
static void h_cand(u16 w, u16 *rg, u16 *b)
{
    u16 i, d;
    for (i = 0; i < 128; i++) { d = rg[i >> 3] + b[i & 7]; if (d < best[i]) { best[i] = d; who[i] = (u8)w; } }
}
#endif

static void NEAR ranges(void)           /* the distances for h_lo */
{
    u16 k, i, d, m; u16 FAR *t = far_; u16 *q; u8 c, a, b, v;
    for (k = 0; k < 20; k++, t += 256) {
        c = k < 8 ? 0 : k < 16 ? 1 : 2; q = c == 0 ? sq2 : c == 1 ? sq3 : sq1; i = c == 2 ? (k - 16) * 8 : (k & 7) * 4;
        a = P5(i); b = P5(i + (c == 2 ? 7 : 3));
        for (i = 0; i < pal_n; i++) {
            v = p6[i][c]; d = v < a ? q[64 + v - a] : v > b ? q[64 + v - b] : 0; m = v - a > b - v ? q[64 + v - a] : q[64 + v - b];
            t[i] = d; t[i + 5120] = m;
        }
    }
}

void find_near(u16 at)
{
    static u16 rg[16], sb[8], dg[4]; static u8 pr[4], pg[4], pb[8];
    u16 i, lim, r, g, b, dr, *q; u8 *p, *w; u8 FAR *o; u8 r5, g5, b5;
    at &= 0x7398;                       /* 4 x 4 x 8 colours */
    r5 = (u8)(at >> 10); g5 = (at >> 5) & 31; b5 = at & 31;
    lim = h_lo(far_, (r5 >> 2) * 512, ((g5 >> 2) + 8) * 512, ((b5 >> 3) + 16) * 512, pal_n);
    memset(best, 255, sizeof best);
    for (r = 0; r < 8; r++) { pb[r] = P5(b5 + r); if (r < 4) { pr[r] = P5(r5 + r); pg[r] = P5(g5 + r); } }
    for (i = 0; i < pal_n; i++) if (lo[i] <= lim) {
        p = p6[i];
        q = &sq3[64 + p[1]]; dg[0] = q[-(int)pg[0]]; dg[1] = q[-(int)pg[1]]; dg[2] = q[-(int)pg[2]]; dg[3] = q[-(int)pg[3]];
        for (r = 0, q = rg; r < 4; r++, q += 4) { dr = sq2[64 + p[0] - pr[r]]; q[0] = dr + dg[0]; q[1] = dr + dg[1]; q[2] = dr + dg[2]; q[3] = dr + dg[3]; }
        for (b = 0, q = &sq1[64 + p[2]]; b < 8; b++) sb[b] = q[-(int)pb[b]];
        h_cand(i + 1, rg, sb);
    }
    w = who;
    for (r = 0; r < 4; r++) for (g = 0; g < 4; g++, w += 8) { o = near_ + at + (r << 10) + (g << 5); fmemcpy(o, w, 8); }
}

/* ---- the rows ---- */
signed char below[(MAX_WIDE + 3) * 3];  /* for the row below: 3 for each point, and one point more at each end */
u8  obuf[MAX_WIDE + 1];
static u8  odd;
u8  limit_[768];                        /* -256 ... 511 to 0 ... 255 */
u8  palr[256], palg[256], palb[256];

#ifdef HOST
static void h_map(u8 *s, u16 w, i16 dir)
{
    i16 right[3] = { 0, 0, 0 }, e, q; signed char prev[3] = { 0, 0, 0 }, *b = below + 3; u8 v[3], *o = obuf, c, n; u16 at; i16 d = 3;
    if (dir < 0) { s += (w - 1) * 3; b = below + w * 3; o += w - 1; d = -3; }
    for (; w; w--, s += d, b += d, o += dir) {
        for (c = 0; c < 3; c++) v[c] = limit_[256 + s[c] + right[c] + b[c]];
        at = hir[v[0]] | hig[v[1]] | lob[v[2]];
        if (!near_[at]) find_near(at);
        *o = n = near_[at] - 1;
        for (c = 0; c < 3; c++) {
            e = v[c] - (c == 0 ? palr : c == 1 ? palg : palb)[n]; q = e >> 2; right[c] = e - 2 * q; b[c - d] = prev[c] + q; prev[c] = (signed char)q; }
    }
    for (c = 0; c < 3; c++) b[c - d] = prev[c];
}
#endif

void map_begin(void)
{
    i16 i;
    if (!mode) return;
    memset(below, 0, sizeof below); odd = 0;
    for (i = 0; i < 768; i++) limit_[i] = i < 256 ? 0 : i < 512 ? (u8)(i - 256) : 255;
    if (mode == 1) return;
    near_ = getmem(32768u); fmemset(near_, 0, 32768u); far_ = getmem(20480);
    for (i = -64; i < 64; i++) { sq1[i + 64] = i * i; sq2[i + 64] = 4 * i * i; sq3[i + 64] = 9 * i * i; }
    for (i = 0; i < (i16)pal_n; i++) {
        palr[i] = pal[i][0]; palg[i] = pal[i][1]; palb[i] = pal[i][2]; p6[i][0] = palr[i] >> 2; p6[i][1] = palg[i] >> 2; p6[i][2] = palb[i] >> 2; }
    fives(); ranges();
}

void map_row(u8 FAR *s, u8 FAR *out, u16 w)
{
    u16 x; u8 r, g, b, n, *o; signed char *u, pq; i16 right, e; i16 d, d3;
    if (!mode) {
        r = s[0]; g = s[1]; b = s[2]; n = hpal[look(r, g, b)] - 1;
        for (x = w; x; x--, s += 3) {
            if (s[0] != r || s[1] != g || s[2] != b) { r = s[0]; g = s[1]; b = s[2]; n = hpal[look(r, g, b)] - 1; }
            *out++ = n;
        }
        return;
    }
    /* every other row from the right */
    if (mode == 2) h_map(s, w, odd ? -1 : 1);
    else {
        d = 1; d3 = 3; u = below + 1; o = obuf; right = 0; pq = 0;
        if (odd) { d = -1; d3 = -3; s += (w - 1) * 3; u = below + w; o += w - 1; }
        for (x = w; x; x--, s += d3, u += d, o += d) {
            r = limit_[256 + *s + right + *u]; *o = n = ramp[r];
            e = (i16)r - pal[n][0]; right = e >> 2; u[-d] = pq + (signed char)right; pq = (signed char)right; right = e - 2 * right;
        }
        u[-d] = pq;
    }
    odd ^= 1;
    fmemcpy(out, obuf, w);
}
