/* area.c - larger things: fill, gradients, ellipses, layers into one
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"

/* ---- what has the same colour, from a point on ----
   like: 255 where the colour is like the first, else how much of a fill there would be beside one, for the soft edges
   of lines.  done: what is filled; 255 only where like is. */
static Map like; Map done; static u8 seed[3], tol, no_room;
static u8 edge0[TS];                            /* for a tile that could not be had */

static u8 FAR *like_at(u16 x, u16 y)            /* all of a tile is made at once */
{
    u16 t = T_AT(x, y), j, x0 = x & ~63, y0 = y & ~63, n = MIN(TS, doc.w - x0), h = MIN(TS, doc.h - y0); Tile p = like[t];
    if (!p) {
        if (!(p = mask_tile(like, t))) { no_room = 1; return edge0; }
        for (j = 0; j < h; j++) { compose(y0 + j, x0, n); h_like(line, p + (j << 6), n, seed, tol); }
    }
    return p + ((y & 63) << 6 | (x & 63));
}
static u8 FAR *done_at(u16 x, u16 y) { Tile p = mask_tile(done, T_AT(x, y)); if (!p) { no_room = 1; return edge0; } return p + ((y & 63) << 6 | (x & 63)); }

static u16 last_like(u16 x, u16 y)              /* of those that are like the first, beside each other */
{
    u16 n, k;
    for (;;) { n = MIN(TS - (x & 63), doc.w - x); k = h_run(like_at(x, y), 255, n); x += k; if (k < n || x == doc.w || no_room) return x - 1; }
}
static u16 first_like(u16 x, u16 y)
{
    u16 n, k;
    for (;;) { n = (x & 63) + 1; k = h_back(like_at(x, y), 255, n); if (k < n || k > x || no_room) return x - k + 1; x -= k; }
}
static void beside(u16 x, u16 y) { u8 v = *like_at(x, y); if (v && v != 255) *done_at(x, y) = v; }

typedef struct { u16 x0, x1, y; } Span;
#define SPANS 5000
int find_like(u16 x, u16 y, u8 tolerance)        /* into done */
{
    static u8 ready; Span FAR *st; u16 n = 0, a, b, i, k, x1; i16 d;
    if (!ready) { if (!mask_make(&like) || !mask_make(&done)) return 0; ready = 1; }
    if (x >= doc.w || y >= doc.h || !(st = (Span FAR *)mem_get(SPANS * sizeof(Span)))) return 0;
    point(x, y, seed); tol = tolerance; no_room = 0; st[n].x0 = st[n].x1 = x; st[n++].y = y;
    while (n && !no_room) {
        n--; x1 = st[n].x1; y = st[n].y;
        for (a = st[n].x0; a <= x1 && !no_room; a = b + 1) {
            b = a; if (*like_at(a, y) != 255) { beside(a, y); continue; }
            b = last_like(a, y); if (*done_at(a, y) == 255) continue;           /* then all of the run is */
            a = first_like(a, y);
            for (i = a; i <= b; i += k) { k = MIN(TS - (i & 63), b - i + 1); fmemset(done_at(i, y), 255, k); }
            if (a) beside(a - 1, y); if (b + 1 < doc.w) beside(b + 1, y);
            for (d = -1; d <= 1; d += 2) if (d > 0 ? y + 1 < doc.h : y > 0) { if (n == SPANS) { no_room = 1; break; } st[n].x0 = a; st[n].x1 = b; st[n++].y = y + d; }
            if (n > 1 && b < x1) {              /* the rest of this one waits below those two */
                if (n == SPANS) { no_room = 1; break; }
                st[n].x0 = b + 1; st[n].x1 = x1; st[n++].y = y; break;
            }
        }
    }
    mem_free(st); mask_clear(like); if (no_room) no_memory = 1;
    return 1;
}

void fill_at(u16 x, u16 y, const u8 *rgb, u8 op, u8 tolerance)
{
    u16 t, i, j; dirty_none(); if (!find_like(x, y, tolerance)) return;
    step_begin();
    for (t = 0; t < NT; t++) if (done[t]) {
        u16 tx = t % TCOLS * TS, ty = t / TCOLS * TS, w = MIN(TS, doc.w - tx), h = MIN(TS, doc.h - ty);
        dirty(tx, ty, tx + w, ty + h);
        for (j = 0; j < h; j++) { fmemcpy(cov, done[t] + (j << 6), w); if (op != 255) for (i = 0; i < w; i++) cov[i] = mul[(u16)op << 8 | cov[i]]; paint_row(CUR_SLOT, ty + j, tx, w, rgb, 0); }
    }
    mask_clear(done); step_end();
}

/* ---- shapes ---- */
static void span(int y, int x0, int x1, const u8 *rgb, u8 v)            /* with the same cover */
{
    u16 k; for (; x0 < x1; x0 += k) { k = TS - (x0 & 63); if (k > (u16)(x1 - x0)) k = x1 - x0; memset(cov, v, k); paint_row(CUR_SLOT, y, x0, k, rgb, 0); }
}
static void order2(int *a, int *b) { if (*a > *b) { int t = *a; *a = *b; *b = t; } }

void fill_rect(int x0, int y0, int x1, int y1, const u8 *rgb, u8 op)    /* both corners are in it */
{
    int y; order2(&x0, &x1); order2(&y0, &y1); x1++; y1++; dirty_none(); dirty(x0, y0, x1, y1); step_begin();
    x0 = MAX(x0, 0); x1 = MIN(x1, (int)doc.w); for (y = MAX(y0, 0); y < MIN(y1, (int)doc.h); y++) span(y, x0, x1, rgb, op);
    step_end();
}

static u16 root(u32 v) { u32 r = 0, b = 1ul << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (u16)r; }

void fill_ellipse(int x0, int y0, int x1, int y1, const u8 *rgb, u8 op)
{
    int y, i, w, h, a, b, j; u16 half[8], lo, hi;
    order2(&x0, &x1); order2(&y0, &y1); x1++; y1++; w = x1 - x0; h = y1 - y0; dirty_none(); dirty(x0, y0, x1, y1); step_begin();
    for (y = MAX(y0, 0); y < MIN(y1, (int)doc.h); y++) {
        /* half of the width, in 1/16, at eight heights in the row */
        lo = 65535u; hi = 0;
        for (j = 0; j < 8; j++) {
            i32 v = ((i32)(y - y0) * 16 + 2 * j + 1) - (i32)h * 8; u32 q; v = v < 0 ? -v : v;                  /* distance to the middle in 1/16 */
            q = (u32)(v * 4096 / ((i32)h * 8)); q = 16777216ul - q * q; half[j] = (u16)((u32)root(q) * ((u32)w * 8) >> 12);
            if (half[j] < lo) lo = half[j]; if (half[j] > hi) hi = half[j];
        }
        a = x0 + (int)(((i32)w * 8 - hi) >> 4); b = x0 + (int)(((i32)w * 8 - lo + 15) >> 4);            /* the edge is between a and b */
        for (i = a; i < b; i++) {
            u16 sum = 0; i32 e = (i32)(i - x0) * 16 - (i32)w * 8; int m = x0 + x1 - 1 - i;
            for (j = 0; j < 8; j++) { i32 v = half[j], z = MIN(e + 16, v) - MAX(e, -v); if (z > 0) sum += (u16)z; }
            sum = (sum * 255 + 64) >> 7; if (m < i) break;
            if (i >= 0 && i < (int)doc.w) span(y, i, i + 1, rgb, mul[(u16)op << 8 | (u8)sum]);
            if (m != i && m >= 0 && m < (int)doc.w) span(y, m, m + 1, rgb, mul[(u16)op << 8 | (u8)sum]);
        }
        a = x0 + x1 - b; if (b < 0) b = 0; if (a > (int)doc.w) a = doc.w; if (a > b) span(y, b, a, rgb, op);
    }
    step_end();
}

#define FAR_OFF 1071500000l
static i32 part255(i32 num, u32 len)            /* num / len * 255, 16 bits after the point; never more than FAR_OFF */
{
    u32 n = num < 0 ? -num : num, q = n / len, r = n % len * 255; 
    q = q > 100 ? 25500 : q * 255 + r / len; r = r % len << 8;
    if (q >= 16300) q = FAR_OFF; else { q = q << 8 | r / len; r = r % len << 8; q = q << 8 | r / len; }
    return num < 0 ? -(i32)q : (i32)q;
}

void gradient(int x0, int y0, int x1, int y1, u8 kind, const u8 *from, const u8 *to, u8 op)
{
    static u8 table[256][4]; u16 i, x, y, k, j, noise = 1, reach, fine; i32 dx = x1 - x0, dy = y1 - y0, dt, up; u32 len = (u32)(dx * dx + dy * dy); u8 c;
    if (!len) return;
    for (i = 0; i < 256; i++) {                 /* the colours, multiplied by their cover */
        u8 a = to ? op : mul[(u16)op << 8 | (255 - i)];
        for (c = 0; c < 3; c++) table[i][c] = mul[(u16)a << 8 | (to ? (u8)(from[c] + (i16)(IMUL((i16)to[c] - from[c], i) / 255)) : from[c])];
        table[i][3] = a;
    }
    reach = root(len << 4); fine = reach >= 64 ? (u16)(255ul * 64 * 256 / reach) : 0;            /* the radius in 1/4 of a point */
    dt = part255(dx, len);
    dirty_none(); dirty(0, 0, doc.w, doc.h); step_begin();
    for (y = 0; y < doc.h; y++) {
        up = ((i32)y - y0) * (kind == G_LINEAR ? dy : (i32)y - y0);
        for (x = 0; x < doc.w; x += k) {
            u8 *o = four; i32 ex = (i32)x - x0;
            k = MIN(TS, doc.w - x);
            if (sel_on && !sel[T_AT(x, y)]) continue;
            if (kind == G_LINEAR) {
                i32 t = part255(ex * dx + up, len), z;
                for (j = 0; j < k; j++, o += 4, t += dt) {
                    noise = noise & 1 ? noise >> 1 ^ 0xB400 : noise >> 1;               /* a little noise, so that no steps are seen */
                    z = t + noise; i = z < 0 ? 0 : z >= 256l << 16 ? 255 : (u16)(z >> 16);
                    *(u16 *)o = *(u16 *)table[i]; *(u16 *)(o + 2) = *(u16 *)(table[i] + 2);
                }
            } else {
                u32 r2 = (u32)(ex * ex + up) << 4, z, low, high; u16 rr = root(r2);
                low = UMUL(rr, rr); high = low + 2 * (u32)rr + 1;                       /* rr is the root while r2 is between them */
                for (j = 0; j < k; j++, o += 4) {
                    while (low > r2) { high = low; rr--; low -= 2 * (u32)rr + 1; }
                    while (high <= r2) { low = high; rr++; high += 2 * (u32)rr + 1; }
                    noise = noise & 1 ? noise >> 1 ^ 0xB400 : noise >> 1;
                    z = ((fine ? UMUL(rr, fine) >> 8 : (UMUL(rr, 255) << 6) / reach) + (noise >> 10)) >> 6; i = z > 255 ? 255 : (u16)z;
                    *(u16 *)o = *(u16 *)table[i]; *(u16 *)(o + 2) = *(u16 *)(table[i] + 2);
                    r2 += (u32)(2 * ex + 1) << 4; ex++;
                }
            }
            over_row(CUR_SLOT, y, x, k);
        }
    }
    step_end();
}

/* ---- layers ---- */
void blend4(u8 FAR *d, u8 *s, u16 n, u8 mode)
{
    u8 k, sa, da, v; u16 w;
    if (mode == M_NORMAL) { h_over4(d, s, n); return; }
    for (; n; n--, d += 4, s += 4) {            /* where there is nothing below it is as it is */
        if (!(sa = s[3])) continue;
        da = d[3]; d[3] = da + mul[(u16)(255 - da) << 8 | sa];
        for (k = 0; k < 3; k++) {
            v = mul[(u16)s[k] << 8 | d[k]]; w = mode == M_SCREEN ? (u16)d[k] + s[k] - v : (u16)v + mul[(u16)(255 - sa) << 8 | d[k]] + mul[(u16)(255 - da) << 8 | s[k]];
            d[k] = (u8)MIN(w, d[3]);
        }
    }
}

void merge_down(void)
{
    u8 a = CUR_SLOT, b, k, was; u16 t, y; Props *p = doc.p + a, *q; Tile s, d;
    if (!doc.cur) return;
    b = doc.order[doc.cur - 1]; q = doc.p + b; step_begin(); was = sel_on; sel_on = 0;
    for (t = 0; t < NT; t++) {
        s = p->vis ? grid[a][t] : NULL;
        if (!s && (q->op == 255 || !grid[b][t])) continue;
        if (!(d = touch(b, t))) break;
        for (y = 0; y < TS; y++, d += TS * 4) {
            if (q->op != 255) { h_scale(four, d, TS, q->op); fmemcpy(d, four, TS * 4); }
            if (s) { h_scale(four, s + (y << 8), TS, p->op); blend4(d, four, TS, p->mode); }
        }
    }
    q->op = 255; k = doc.cur; layer_remove(k); doc.cur = k - 1; sel_on = was;
    if (no_memory) step_cancel(); else step_end();
}

void clear_layer(void)
{
    u16 t, y; static const u8 none[3]; step_begin();
    for (t = 0; t < NT; t++) if (grid[CUR_SLOT][t]) {
        if (!sel_on) replace(CUR_SLOT, t, NULL);
        else if (sel[t]) for (y = 0; y < TS; y++) { memset(cov, 255, TS); paint_row(CUR_SLOT, t / TCOLS * TS + y, t % TCOLS * TS, TS, none, 1); }
    }
    step_end();
}
