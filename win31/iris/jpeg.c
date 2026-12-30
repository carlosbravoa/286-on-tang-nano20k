/* jpeg.c - JPEG pictures: baseline and progressive, 8 bits, grey, YCbCr, RGB, CMYK
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A picture that is much larger than the screen is not made at its full size: a block of 8 x 8 points can
   be made as 4 x 4, 2 x 2 or 1 point from its lower frequencies alone, which saves most of the work.
   All sums have 16 bits; products use the upper half of 32 (MULH), as the SIMD code of other decoders does. */
#include "image.h"

typedef struct huff { u8 len[256], val[256], sym[256]; u16 top[17]; i16 end[17]; u8 ok; } Huff;        /* h_block knows the places */
typedef struct {
    u8  id, h, v, tq, td, ta, size;     /* size: points of a block, 1 2 4 8 */
    u16 bw, bh;                         /* blocks, whole MCUs */
    u16 nw, nh;                         /* blocks in a scan of this component alone */
    i16 pred;
    u8  FAR *out; u16 stride;           /* the points of a row of MCUs */
    u8  slots, each; u16 rpc;           /* kept coefficients (slots x slots), bytes of a block, block rows in a chunk */
    u8  FAR * FAR *chunk;
} Comp;

static Huff huff[8];                    /* 0-3 DC, 4-7 AC */
static u16 quant[4][64];                /* as in the file, in zigzag order */
static i16 dq[3 + 1][64];               /* for each component, by position, scaled for its transform */
static Comp comp[4];
static u8  ncomp, hmax, vmax, scale, adobe, progressive, keep;
static u16 width, height, mcux, mcuy, restart_every, eobrun;
u8  marker;                             /* the one that ended the bits, or 0 */
i16 coef[64];
u8  clamp[1024];
i16 cr_r[256], cb_b[256], cr_g[256], cb_g[256];
#define PIECE 128
i16 adds[PIECE * 3];                    /* what the colour adds to red, green, blue: a piece of a row */

const u8 zz[64 + 16] = {
     0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5,12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63,
    63,63,63,63,63,63,63,63,63,63,63,63,63,63,63,63 };

/* ---- bits: bb always has the next 16, nx those after them, of which nb (8 to 15) are there ---- */
u16 bb, nx; u8 nb;

u8 entropy_byte(void)
{
    u8 c;
    if (marker) return 0;
    c = GETC();
    if (c != 0xFF) { if (in_past) marker = 0xD9; return c; }
    do c = GETC(); while (c == 0xFF && !in_past);
    if (!c) return 0xFF;
    marker = c;
    return 0;
}

static void NEAR drop(u8 n)
{
    if (n > 8) { drop(8); n -= 8; }
    if (!n) return;
    bb = (u16)(bb << n) | (nx >> (16 - n)); nx <<= n; nb -= n;
    if (nb < 8) { nx |= (u16)entropy_byte() << (8 - nb); nb += 8; }
}

static void NEAR bits_start(void)
{
    marker = 0;
    bb = entropy_byte(); bb = (u16)(bb << 8) | entropy_byte(); nx = (u16)entropy_byte() << 8; nb = 8;
}

static u8 NEAR symbol(Huff *t)
{
    u8 n = t->len[bb >> 8], l; u16 c;
    if (n) { l = t->val[bb >> 8]; drop(n); return l; }
    for (l = 9; l <= 16; l++) {
        c = bb >> (16 - l);
        if (t->end[l] >= 0 && c <= t->top[l]) break;            /* end < 0: no code so long */
    }
    if (l > 16) { drop(16); return 0; }
    c = (u16)(t->end[l] - 1 - (t->top[l] - c));                 /* counted back from the last code of that length */
    drop(l);
    return t->sym[c & 255];
}

static i16 NEAR value(u8 s)                  /* s more bits: a number with a sign */
{
    i16 v;
    if (!s) return 0;
    v = (i16)(bb >> (16 - s));
    if (!(bb & 0x8000u)) v = (i16)(v - (i16)((1u << s) - 1));
    drop(s);
    return v;
}

static void NEAR read_huff(u16 len)
{
    while (len >= 17) {
        u8 tc = GETC(), n[17], l; u16 code = 0, k = 0, i, j; Huff *t;
        t = &huff[(tc & 3) + (tc & 0x10 ? 4 : 0)];
        for (i = 0, l = 1; l <= 16; l++) i += n[l] = GETC();
        len -= 17;
        if (i > 256 || i > len) fail(E_DATA);
        len -= i;
        for (j = 0; j < i; j++) t->sym[j] = GETC();
        memset(t->len, 0, 256);
        for (l = 1; l <= 16; l++, code <<= 1) {
            t->end[l] = -1;
            if (!n[l]) continue;
            for (i = 0; i < n[l]; i++, code++, k++)
                if (l <= 8) for (j = 0; j < (1u << (8 - l)); j++) {
                    u16 at = ((u16)(code << (8 - l)) + j) & 255; t->len[at] = l; t->val[at] = t->sym[k]; }
            t->top[l] = code - 1; t->end[l] = (i16)k;           /* one past the last symbol */
        }
        t->ok = 1;
    }
    in_skip(len);
}

/* ---- transforms: coef[] in, points out ---- */
#define CLAMP(v,s) clamp[((u16)((v) >> (s))) & 1023]

/* the factor less its whole part, so that nothing overflows in pictures of hard black and white */
#define M1414(x) ((i16)((x) + MULH((i16)((x) << 1), 13573)))
#define M1847(x) ((i16)((x) + MULH((i16)((x) << 1), 27760)))
#define M1082(x) ((i16)((x) + MULH((i16)((x) << 1), 2700)))
#define M2613(x) ((i16)(((x) << 1) + MULH((i16)((x) << 1), 20091)))

#define AAN(a0,a1,a2,a3,a4,a5,a6,a7) \
    t0 = a0 + a4; t1 = a0 - a4; t3 = a2 + a6; t2 = (i16)(M1414(a2 - a6) - t3); \
    e0 = t0 + t3; e3 = t0 - t3; e1 = t1 + t2; e2 = t1 - t2; \
    z3 = a5 + a3; z0 = a5 - a3; z1 = a1 + a7; z2 = a1 - a7; \
    t7 = z1 + z3; t1 = M1414(z1 - z3); \
    z5 = M1847(z0 + z2); t0 = (i16)(M1082(z2) - z5); t2 = (i16)(z5 - M2613(z0)); \
    t6 = t2 - t7; t5 = t1 - t6; t4 = t0 + t5;

static void NEAR idct8(u8 FAR *o, u16 stride)
{
    i16 t0, t1, t2, t3, t4, t5, t6, t7, e0, e1, e2, e3, z0, z1, z2, z3, z5, *c = coef; u8 i;
    for (i = 8; i; i--, c++) {
        if (!(c[8] | c[16] | c[24] | c[32] | c[40] | c[48] | c[56])) {
            t0 = c[0]; c[8] = t0; c[16] = t0; c[24] = t0; c[32] = t0; c[40] = t0; c[48] = t0; c[56] = t0; continue;
        }
        AAN(c[0], c[8], c[16], c[24], c[32], c[40], c[48], c[56])
        c[0] = e0 + t7; c[56] = e0 - t7; c[8] = e1 + t6; c[48] = e1 - t6;
        c[16] = e2 + t5; c[40] = e2 - t5; c[32] = e3 + t4; c[24] = e3 - t4;
    }
    for (i = 8, c = coef; i; i--, c += 8, o += stride) {
        c[0] += 16;                     /* rounds */
        if (!(c[1] | c[2] | c[3] | c[4] | c[5] | c[6] | c[7])) {
            u8 v = CLAMP(c[0], 5);
            o[0] = v; o[1] = v; o[2] = v; o[3] = v; o[4] = v; o[5] = v; o[6] = v; o[7] = v; continue;
        }
        AAN(c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7])
        o[0] = CLAMP(e0 + t7, 5); o[7] = CLAMP(e0 - t7, 5); o[1] = CLAMP(e1 + t6, 5); o[6] = CLAMP(e1 - t6, 5);
        o[2] = CLAMP(e2 + t5, 5); o[5] = CLAMP(e2 - t5, 5); o[4] = CLAMP(e3 + t4, 5); o[3] = CLAMP(e3 - t4, 5);
    }
}

#define C1306(x) ((i16)((x) + MULH((i16)((x) << 1), 10045)))    /* 1.306563 */
#define C0541(x) ((i16)MULH((i16)((x) << 1), 17734))            /* 0.541196 */

static void NEAR idct4(u8 FAR *o, u16 stride)
{
    i16 e0, e1, o0, o1, *c = coef; u8 i;
    for (i = 4; i; i--, c++) {
        e0 = c[0] + c[16]; e1 = c[0] - c[16];
        o0 = (i16)(C1306(c[8]) + C0541(c[24])); o1 = (i16)(C0541(c[8]) - C1306(c[24]));
        c[0] = e0 + o0; c[8] = e1 + o1; c[16] = e1 - o1; c[24] = e0 - o0;
    }
    for (i = 4, c = coef; i; i--, c += 8, o += stride) {
        e0 = c[0] + c[2] + 16; e1 = c[0] - c[2] + 16;
        o0 = (i16)(C1306(c[1]) + C0541(c[3])); o1 = (i16)(C0541(c[1]) - C1306(c[3]));
        o[0] = CLAMP(e0 + o0, 5); o[1] = CLAMP(e1 + o1, 5); o[2] = CLAMP(e1 - o1, 5); o[3] = CLAMP(e0 - o0, 5);
    }
}

static void NEAR transform(Comp *c, u8 FAR *o, u8 last)      /* last: position in zigzag of the last coefficient */
{
    u16 s = c->stride; u8 i, v; i16 a, b;
    if (!last || c->size == 1) {
        v = CLAMP(coef[0] + 16, 5);
        for (i = c->size; i; i--, o += s) fmemset(o, v, c->size);
    } else if (c->size == 8) idct8(o, s);
    else if (c->size == 4) idct4(o, s);
    else {
        a = coef[0] + coef[8] + 16; b = coef[1] + coef[9];
        o[0] = CLAMP(a + b, 5); o[1] = CLAMP(a - b, 5);
        a = coef[0] - coef[8] + 16; b = coef[1] - coef[9]; o += s;
        o[0] = CLAMP(a + b, 5); o[1] = CLAMP(a - b, 5);
    }
}

/* the tables of the file, for the transform of each component: five bits after the point, two of a product stay (DEQ) */
static void NEAR scale_quant(void)
{
    static const u16 aan[8] = { 16384, 22725, 21407, 19266, 16384, 12873, 8867, 4520 };
    u8 c, i, k, r, x; u32 q;
    for (c = 0; c < ncomp; c++) for (i = 0; i < 64; i++) {
        k = zz[i]; r = k >> 3; x = k & 7; q = quant[comp[c].tq & 3][i];
        if (comp[c].size == 8) {
            q = q * (((u32)aan[r] * aan[x] + 8192) >> 14);
            q = (q + 256) >> 9;
        } else q = r < comp[c].size && x < comp[c].size ? q << 5 : 0;
        dq[c][k] = q > 32767 ? 32767 : (i16)q;
    }
}

/* ---- a block of a sequential picture, ready for the transform ---- */
#ifdef HOST
static u8 h_block(Huff *dc, Huff *ac, i16 *q, i16 *pred)
{
    u8 k, rs, last = 0, p; i16 v;
    *pred += value(symbol(dc) & 15);
    coef[0] = DEQ(*pred, q[0]);
    for (k = 1; k < 64; k++) {
        rs = symbol(ac);
        if (!(rs & 15)) { if (rs != 0xF0) break; k += 15; continue; }
        k += rs >> 4;
        v = value(rs & 15); if (k > 63) break;
        p = zz[k]; coef[p] = DEQ(v, q[p]); last = k;
    }
    return last;
}
#endif

static void NEAR restart(void)
{
    u8 i;
    if (!marker) { u8 a = 0, b; do { b = a; a = GETC(); } while (!in_past && !(b == 0xFF && a && a != 0xFF)); marker = a; }
    if (marker >= 0xD0 && marker <= 0xD7) bits_start();
    for (i = 0; i < ncomp; i++) comp[i].pred = 0;
    eobrun = 0;
}

/* ---- rows of points from a row of MCUs ---- */
static u8 FAR *rgb, FAR *wide[4];

#ifdef HOST
static void h_chroma(u8 *cb, u8 *cr, u16 n)
{
    i16 *a = adds;
    for (; n; n--, a += 3) { a[0] = cr_r[*cr]; a[1] = (cb_g[*cb] + cr_g[*cr++]) >> 6; a[2] = cb_b[*cb++]; }
}
static void h_ycc(u8 *y, u8 *d, u16 n, u16 two)
{
    i16 *a = adds; u8 k;
    for (; n; n--, a += 3) for (k = two ? 2 : 1; k; k--, d += 3, y++) {
        d[0] = clamp[(*y + a[0]) & 1023]; d[1] = clamp[(*y + a[1]) & 1023]; d[2] = clamp[(*y + a[2]) & 1023]; }
}
#endif

static u8 FAR * NEAR comp_line(Comp *c, u16 y)          /* row y as it is */
{
    return c->out + (y / ((vmax * scale) / (c->v * c->size))) * c->stride;
}

static u8 FAR * NEAR comp_row(Comp *c, u8 n, u16 y)   /* row y, as wide as the picture */
{
    u8 fx = (hmax * scale) / (c->h * c->size), fy = (vmax * scale) / (c->v * c->size), i; u16 x; u8 FAR *s, FAR *d, v;
    s = c->out + (y / fy) * c->stride;
    if (fx <= 1) return s;
    d = wide[n];
    if (fx == 2) for (x = (width + 1) >> 1; x; x--, d += 2) { v = *s++; d[0] = v; d[1] = v; }
    else for (x = 0; x < width; s++) for (i = fx; i && x < width; i--, x++) *d++ = *s;
    return wide[n];
}

static void NEAR rows_out(u16 my)
{
    u16 y, n = vmax * scale, x; u8 FAR *a, FAR *b, FAR *c, FAR *k, FAR *d; u16 l; u8 cb, two;
    if ((u32)my * n + n > height) n = height - my * n;
    for (y = 0; y < n; y++) {
        a = comp_row(&comp[0], 0, y); d = rgb;
        if (ncomp == 1) for (x = width; x; x--, d += 3) { cb = *a++; d[0] = cb; d[1] = cb; d[2] = cb; }
        else {
            if ((ncomp == 3 && adobe != 1) || adobe == 3) {
                two = hmax * scale == 2 * comp[1].h * comp[1].size && comp[1].h * comp[1].size == comp[2].h * comp[2].size;
                if (two) { b = comp_line(&comp[1], y); c = comp_line(&comp[2], y); }
                else { b = comp_row(&comp[1], 1, y); c = comp_row(&comp[2], 2, y); }
                for (x = two ? (width + 1) >> 1 : width; x; x -= l) {
                    l = x > PIECE ? PIECE : x; h_chroma(b, c, l); h_ycc(a, d, l, two);
                    b += l; c += l; if (two) l <<= 1; a += l; d += l * 3; if (two) l >>= 1;
                }
            } else {
                b = comp_row(&comp[1], 1, y); c = comp_row(&comp[2], 2, y);
                if (ncomp == 3) for (x = width; x; x--, d += 3) { d[0] = *a++; d[1] = *b++; d[2] = *c++; }
            }
            if (ncomp == 4) {           /* the four colours of print, as Photoshop writes them: 255 is no ink */
                k = comp_row(&comp[3], 3, y);
                if (adobe != 3) for (x = width, d = rgb; x; x--, d += 3) { d[0] = *a++; d[1] = *b++; d[2] = *c++; }
                for (x = width, d = rgb; x; x--, d += 3) {
                    l = *k++;
                    d[0] = (u8)(((u16)d[0] * l + 128) >> 8); d[1] = (u8)(((u16)d[1] * l + 128) >> 8); d[2] = (u8)(((u16)d[2] * l + 128) >> 8);
                }
            }
        }
        out_row(rgb);
    }
}

/* ---- a picture that comes in one scan ---- */
static void NEAR one_scan(void)
{
    u16 mx, my, left = restart_every; u8 i, h, v, last; Comp *c; u8 FAR *o;
    bits_start();
    for (i = 0; i < ncomp; i++) comp[i].pred = 0;
    memset(coef, 0, sizeof coef);
    for (my = 0; my < mcuy; my++) {
        for (mx = 0; mx < mcux; mx++) {
            if (restart_every && !left) { restart(); left = restart_every; }
            left--;
            for (i = 0, c = comp; i < ncomp; i++, c++)
                for (v = 0; v < c->v; v++) {
                    o = c->out + (u16)(v * c->size) * c->stride + mx * (c->h * c->size);
                    for (h = 0; h < c->h; h++, o += c->size) {
                        last = h_block(&huff[c->td], &huff[4 + c->ta], dq[i], &c->pred);
                        transform(c, o, last);
                        if (last) memset(coef, 0, sizeof coef); else coef[0] = 0;
                    }
                }
        }
        rows_out(my);
        if (in_past > 64) return;
    }
}

/* ---- pictures in several scans: the coefficients are kept.
        If the blocks are made small, only those that are needed, and a bit for each of the others that is not 0:
        a later scan is written differently for these. ---- */
static u8 FAR *bits_of; static i16 FAR *kept; static u8 slots;

static void NEAR at_block(Comp *c, u16 x, u16 y)
{
    u8 FAR *p = c->chunk[y / c->rpc] + (y % c->rpc) * (c->bw * c->each) + x * c->each;
    slots = c->slots;
    if (slots == 8) kept = (i16 FAR *)p; else { bits_of = p; kept = (i16 FAR *)(p + 8); }
}

#define SLOT(p) (((p) >> 3) * slots + ((p) & 7))
#define INSIDE(p) ((((p) >> 3) < slots) && (((p) & 7) < slots))

static u8 NEAR nonzero(u8 p)
{
    if (slots == 8) return kept[p] != 0;
    return bits_of[p >> 3] & (1 << (p & 7));
}
static void NEAR store(u8 p, i16 v)
{
    if (slots == 8) { kept[p] = v; return; }
    bits_of[p >> 3] |= 1 << (p & 7);
    if (INSIDE(p)) kept[SLOT(p)] = v;
}
static void NEAR refine(u8 p, i16 one)       /* the next bit of one that is not 0 */
{
    i16 FAR *k; u8 b = bb >> 15;
    drop(1);
    if (!b || !INSIDE(p)) return;
    k = &kept[SLOT(p)];
    if (!(*k & one)) *k += *k >= 0 ? one : -one;
}

static u8 ss, se, ah, al;

static void NEAR scan_block(Comp *c)
{
    Huff *t = &huff[4 + c->ta]; u8 k, rs, s, r, p; i16 v, one = (i16)(1 << al);
    if (!progressive) {
        c->pred += value(symbol(&huff[c->td]) & 15); store(0, c->pred);
        for (k = 1; k < 64; k++) {
            rs = symbol(t);
            if (!(rs & 15)) { if (rs != 0xF0) break; k += 15; continue; }
            k += rs >> 4; store(zz[k], value(rs & 15));
        }
        return;
    }
    if (!ss) {
        if (!ah) { c->pred += value(symbol(&huff[c->td]) & 15); store(0, (i16)(c->pred << al)); }
        else { if (bb & 0x8000u) kept[0] |= one; drop(1); }
        return;
    }
    if (!ah) {
        if (eobrun) { eobrun--; return; }
        for (k = ss; k <= se; k++) {
            rs = symbol(t); s = rs & 15; r = rs >> 4;
            if (!s) {
                if (r == 15) { k += 15; continue; }
                eobrun = (u16)((1u << r) - 1); if (r) { eobrun += bb >> (16 - r); drop(r); }
                break;
            }
            k += r; store(zz[k], (i16)(value(s) << al));
        }
        return;
    }
    k = ss;
    if (!eobrun) for (; k <= se; k++) {
        rs = symbol(t); s = rs & 15; r = rs >> 4; v = 0;
        if (s) { v = bb & 0x8000u ? one : -one; drop(1); }
        else if (r != 15) {
            eobrun = (u16)(1u << r); if (r) { eobrun += bb >> (16 - r); drop(r); }
            break;
        }
        for (; k <= se; k++) {
            p = zz[k];
            if (nonzero(p)) refine(p, one);
            else { if (!r) { if (s) store(p, v); break; } r--; }
        }
    }
    if (eobrun) {
        for (; k <= se; k++) { p = zz[k]; if (nonzero(p)) refine(p, one); }
        eobrun--;
    }
}

static void NEAR scan(u8 n, u8 *which)
{
    u16 x, y, left = restart_every; u8 i, h, v; Comp *c;
    bits_start(); eobrun = 0;
    for (i = 0; i < ncomp; i++) comp[i].pred = 0;
    if (n == 1) {
        c = &comp[which[0]];
        for (y = 0; y < c->nh; y++) {
            for (x = 0; x < c->nw; x++) {
                if (restart_every && !left) { restart(); left = restart_every; }
                left--;
                at_block(c, x, y); scan_block(c);
            }
            if (!(y & 1)) poll();
            if (in_past > 64) return;
        }
        return;
    }
    for (y = 0; y < mcuy; y++) {
        for (x = 0; x < mcux; x++) {
            if (restart_every && !left) { restart(); left = restart_every; }
            left--;
            for (i = 0; i < n; i++) {
                c = &comp[which[i]];
                for (v = 0; v < c->v; v++) for (h = 0; h < c->h; h++) { at_block(c, x * c->h + h, y * c->v + v); scan_block(c); }
            }
        }
        poll();
        if (in_past > 64) return;
    }
}

static void NEAR kept_out(void)
{
    u16 my, x; u8 i, v, r, k, any; Comp *c; u8 FAR *o; i16 *d, *q; i16 FAR *s;
    for (my = 0; my < mcuy; my++) {
        for (i = 0, c = comp; i < ncomp; i++, c++) for (v = 0; v < c->v; v++) {
            o = c->out + (u16)(v * c->size) * c->stride;
            for (x = 0; x < c->bw; x++, o += c->size) {
                at_block(c, x, my * c->v + v);
                s = kept; any = 0;
                for (r = 0; r < slots; r++) for (k = 0, d = coef + r * 8, q = dq[i] + r * 8; k < slots; k++, s++, d++, q++) {
                    if (*s && (r | k)) any = 1;
                    *d = *s ? DEQ(*s, *q) : 0;
                }
                transform(c, o, any);
            }
        }
        rows_out(my);
    }
}

/* ---- the head of the file ---- */
static u32 NEAR kept_size(void)              /* bytes for the coefficients at this scale */
{
    u32 n = 0; u8 i, s;
    for (i = 0; i < ncomp; i++) {
        s = comp[i].size;
        n += (u32)comp[i].bw * comp[i].bh * (s == 8 ? 128 : 8 + 2 * s * s);
    }
    return n;
}

static void NEAR set_scale(u8 n)
{
    u8 i, s; Comp *c;
    scale = n;
    for (i = 0, c = comp; i < ncomp; i++, c++) {
        s = n;                          /* colours with fewer points: made larger at once if the picture is made tiny */
        while (n < 4 && s < 8 && c->h * s * 2 <= hmax * n && c->v * s * 2 <= vmax * n) s <<= 1;
        c->size = s;
    }
}

static void NEAR frame(void)
{
    u8 i, n; u16 w, h, tw, th; Comp *c; u16 full_w, full_h;
    if (GETC() != 8) fail(E_FORMAT);
    full_h = get16be(); full_w = get16be(); ncomp = GETC();
    if (!full_w || !full_h || (ncomp != 1 && ncomp != 3 && ncomp != 4)) fail(E_FORMAT);
    hmax = vmax = 1;
    for (i = 0; i < ncomp; i++) {
        c = &comp[i]; c->id = GETC(); n = GETC(); c->h = n >> 4; c->v = n & 15; c->tq = GETC();
        if (ncomp == 1) c->h = c->v = 1;
        if (!c->h || !c->v || c->h > 4 || c->v > 4) fail(E_DATA);
        if (c->h > hmax) hmax = c->h;
        if (c->v > vmax) vmax = c->v;
    }
    for (i = 0; i < ncomp; i++) if (hmax % comp[i].h || vmax % comp[i].v) fail(E_FORMAT);
    mcux = (full_w + hmax * 8 - 1) / (hmax * 8); mcuy = (full_h + vmax * 8 - 1) / (vmax * 8);
    if (full_w > 65535u - 64 || full_h > 65535u - 64) fail(E_SIZE);
    for (i = 0; i < ncomp; i++) {
        c = &comp[i]; c->bw = mcux * c->h; c->bh = mcuy * c->v;
        c->nw = (u16)(((u32)full_w * c->h + hmax * 8 - 1) / (hmax * 8)); c->nh = (u16)(((u32)full_h * c->v + vmax * 8 - 1) / (vmax * 8));
    }
    if (orient >= 5) { src_w = full_h; src_h = full_w; } else { src_w = full_w; src_h = full_h; }
    /* the smallest size that is not smaller than what is wanted */
    for (n = 1; n < 8; n <<= 1) {
        w = (u16)(((u32)full_w * n + 7) >> 3); h = (u16)(((u32)full_h * n + 7) >> 3);
        out_target(full_w, full_h, &tw, &th);
        if (w >= tw && h >= th) break;
    }
    for (;; n >>= 1) {                  /* a row of MCUs has to fit in 64 KB */
        set_scale(n);
        if ((u32)mcux * hmax * n * vmax * n < 65000L && mcux * hmax < 21000u / n) break;
        if (n == 1) fail(E_SIZE);
    }
}

static void NEAR prepare(void)               /* with the first scan: is it the only one? */
{
    u8 i; u16 k, n; Comp *c; u32 row;
    if (keep) while (kept_size() > (memleft() > 600000L ? memleft() - 600000L : memleft() / 3)) {
        if (scale == 1) fail(E_MEMORY);
        set_scale(scale >> 1);
    }
    if (orient >= 5) { width = src_h; height = src_w; } else { width = src_w; height = src_h; }
    width = (u16)(((u32)width * scale + 7) >> 3); height = (u16)(((u32)height * scale + 7) >> 3);
    out_begin(width, height);
    for (i = 0; i < ncomp; i++) {
        c = &comp[i];
        c->stride = c->bw * c->size;
        c->out = getmem(c->stride * (c->v * c->size)); wide[i] = getmem(width + 8);
        if (!keep) continue;
        c->slots = c->size; c->each = c->size == 8 ? 128 : 8 + 2 * c->size * c->size;
        row = (u32)c->bw * c->each;
        if (row > 65000L) fail(E_SIZE);
        c->rpc = (u16)(65000L / row); if (c->rpc > c->bh) c->rpc = c->bh;
        n = (c->bh + c->rpc - 1) / c->rpc;
        c->chunk = getmem(n * sizeof *c->chunk);
        for (k = 0; k < n; k++) { c->chunk[k] = getmem((u16)row * c->rpc); fmemset(c->chunk[k], 0, (u16)row * c->rpc); }
    }
    rgb = getmem(width * 3 + 24);
}

static void NEAR tables(void)
{
    i16 i, v;
    for (i = 0; i < 1024; i++) { v = i < 512 ? i : i - 1024; v += 128; clamp[i] = v < 0 ? 0 : v > 255 ? 255 : (u8)v; }
    for (i = 0; i < 256; i++) {         /* the 128 of clamp[] is taken off here */
        v = i - 128;
        cr_r[i] = (i16)(((i32)v * 22970 + 8192) >> 14) - 128; cb_b[i] = (i16)(((i32)v * 29032 + 8192) >> 14) - 128;
        cr_g[i] = (i16)(((i32)v * -11700 + 128) >> 8); cb_g[i] = (i16)(((i32)v * -5638 + 128) >> 8) + 32 - 128 * 64;
    }
}

static void NEAR exif(u16 len)               /* only which way up it is */
{
    u8 b[8], le; u16 n, tag, v; u32 at;
#define X16() (le ? get16le() : get16be())
#define X32() (le ? get32le() : get32be())
    u32 end = in_done + (u16)(in_ptr - in_buf) + len;
    if (len > 24) {
        for (n = 0; n < 6; n++) b[n] = GETC();
        if (!memcmp(b, "Exif\0\0", 6)) {
            le = GETC() == 'I'; GETC(); X16(); at = X32();
            if (at >= 8 && at < len - 16u) {
                in_skip(at - 8);
                for (n = X16(); n && in_done + (u16)(in_ptr - in_buf) + 12 <= end; n--) {
                    tag = X16(); X16(); X32(); v = X16(); X16();
                    if (tag == 0x112) { if (v >= 1 && v <= 8) orient = (u8)v; break; }
                }
            }
        }
    }
    in_seek(end);
}

static u8 NEAR next_marker(void)
{
    u8 c;
    if (marker) { c = marker; marker = 0; return c; }
    do { while (GETC() != 0xFF) if (in_past) return 0xD9; do c = GETC(); while (c == 0xFF && !in_past); } while (!c);
    return in_past ? 0xD9 : c;
}

void read_jpeg(void)
{
    u8 m, i, j, n, which[4], have = 0, begun = 0; u16 len;
    marker = 0; restart_every = 0; adobe = 0; ncomp = 0; progressive = 0; keep = 0;
    for (i = 0; i < 8; i++) huff[i].ok = 0;
    memset(quant, 0, sizeof quant);
    tables();
    in_ptr += 2;
    for (;;) {
        m = next_marker();
        if (m == 0xD9) break;
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD8)) continue;
        len = get16be(); if (len < 2) fail(E_DATA);
        len -= 2;
        switch (m) {
        case 0xC4: read_huff(len); break;
        case 0xDB:
            while (len >= 65) {
                n = GETC(); len--;
                for (i = 0; i < 64; i++) quant[n & 3][i] = n >> 4 ? get16be() : GETC();
                len -= n >> 4 ? 128 : 64;
            }
            in_skip(len); break;
        case 0xC0: case 0xC1: case 0xC2:
            if (have) fail(E_DATA);
            progressive = m == 0xC2; frame(); have = 1; break;
        case 0xC3: case 0xC5: case 0xC6: case 0xC7: case 0xC9: case 0xCA: case 0xCB: case 0xCD: case 0xCE: case 0xCF:
            fail(E_FORMAT);
        case 0xDD: restart_every = get16be(); in_skip(len - 2); break;
        case 0xE1: if (!have) exif(len); else in_skip(len); break;
        case 0xEE:
            if (len >= 12) { for (i = 0; i < 11; i++) which[i & 3] = GETC(); adobe = 1 + GETC(); len -= 12; }
            in_skip(len); break;
        case 0xDA:
            if (!have) fail(E_DATA);
            n = GETC(); if (!n || n > ncomp) fail(E_DATA);
            for (i = 0; i < n; i++) {
                m = GETC(); for (j = 0; j < ncomp && comp[j].id != m; j++) ;
                if (j == ncomp) fail(E_DATA);
                which[i] = j; m = GETC(); comp[j].td = (m >> 4) & 3; comp[j].ta = m & 3;
            }
            ss = GETC(); se = GETC(); m = GETC(); ah = m >> 4; al = m & 15;
            if (progressive ? ss > 63 || se > 63 || ss > se || al > 13 || (ss && n > 1) : 0) fail(E_DATA);
            if (!begun) { keep = progressive || n < ncomp; prepare(); scale_quant(); begun = 1; }
            if (!keep) { one_scan(); out_end(); return; }
            scan(n, which);
            if (in_past) marker = 0xD9;
            break;
        default: in_skip(len);
        }
    }
    if (!begun) fail(E_DATA);
    if (keep) kept_out();
    out_end();
}
