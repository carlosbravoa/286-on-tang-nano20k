/* edit.c - selections, moving, copies, other sizes, other colours, blur
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"
#define X(a,b) mul[(u16)(a) << 8 | (u8)(b)]

static u16 root(u32 v) { u32 r = 0, b = 1ul << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (u16)r; }
static void order2(int *a, int *b) { if (*a > *b) { int t = *a; *a = *b; *b = t; } }

/* ---- the selection ---- */
static void sel_row(int y, int x0, int x1, u8 v)
{
    u16 k; Tile p;
    if (y < 0 || y >= (int)doc.h) return;
    x0 = MAX(x0, 0); x1 = MIN(x1, (int)doc.w);
    for (; x0 < x1; x0 += k) { k = TS - (x0 & 63); if (k > (u16)(x1 - x0)) k = x1 - x0; if ((v || sel[T_AT(x0, y)]) && (p = mask_tile(sel, T_AT(x0, y))) != NULL) fmemset(p + ((y & 63) << 6 | (x0 & 63)), v, k); }
}
void sel_none(void) { mask_clear(sel); sel_on = 0; }
static void sel_all(void) { int y; for (y = 0; y < (int)doc.h; y++) sel_row(y, 0, doc.w, 255); sel_on = 1; }
static u8 sel_begin(u8 how) { if (how == S_NEW) sel_none(); if (how == S_TAKE && !sel_on) sel_all(); return how == S_TAKE ? 0 : 255; }
static void sel_end(void)                       /* nothing selected is as no selection */
{
    u16 t, i; Tile p;
    for (sel_on = 0, t = 0; t < NT; t++) if ((p = sel[t]) != NULL) { for (i = 0; i < TS * TS && !p[i]; i++) ; if (i < TS * TS) sel_on = 1; else { mem_free(p); sel[t] = NULL; } }
}
void sel_rect(int x0, int y0, int x1, int y1, u8 how) { u8 v = sel_begin(how); order2(&x0, &x1); order2(&y0, &y1); for (; y0 <= y1; y0++) sel_row(y0, x0, x1 + 1, v); sel_end(); }
void sel_ellipse(int x0, int y0, int x1, int y1, u8 how)
{
    u8 v = sel_begin(how); int y, w, h; u16 half; order2(&x0, &x1); order2(&y0, &y1); w = x1 - x0 + 1; h = y1 - y0 + 1;
    for (y = MAX(0, y0); y <= y1 && y < (int)doc.h; y++) {
        i32 d = (i32)(y - y0) * 2 + 1 - h; u32 q = (u32)((d < 0 ? -d : d) * 4096 / h);
        half = (u16)((u32)root(16777216ul - q * q) * w >> 12);                          /* the whole width there */
        sel_row(y, x0 + (w - (int)half + 1) / 2, x0 + (w + (int)half + 1) / 2, v);
    }
    sel_end();
}
void sel_lasso(i16 FAR *p, u16 n, u8 how)       /* a polygon: x, y, x, y... */
{
    static int at[128]; u8 v = sel_begin(how); int y, lo = 32767, hi = -32768, m; u16 i, j, k;
    for (i = 0; i < n; i++) { if (p[2 * i + 1] < lo) lo = p[2 * i + 1]; if (p[2 * i + 1] > hi) hi = p[2 * i + 1]; }
    for (y = MAX(lo, 0); y <= hi && y < (int)doc.h; y++) {
        for (k = 0, i = 0, j = n - 1; i < n; j = i++) {
            i16 ay = p[2 * j + 1], by = p[2 * i + 1], ax = p[2 * j], bx = p[2 * i];
            if ((ay <= y) == (by <= y) || k == 128) continue;
            m = ax + (int)(((i32)(2 * (y - ay) + 1) * (bx - ax)) / (2 * (i32)(by - ay)));
            for (j = k++; j && at[j - 1] > m; j--) at[j] = at[j - 1]; at[j] = m;
        }
        for (i = 0; i + 1 < k; i += 2) sel_row(y, at[i], at[i + 1] + 1, v);
    }
    sel_end();
}
void sel_like(u16 x, u16 y, u8 tolerance, u8 how)
{
    u16 t, i; Tile d, s; u8 v = sel_begin(how);
    if (find_like(x, y, tolerance)) for (t = 0; t < NT; t++) if ((d = done[t]) != NULL) {
        if (!v && !sel[t]) continue;
        if ((s = mask_tile(sel, t)) != NULL) for (i = 0; i < TS * TS; i++) if (d[i] == 255) s[i] = v;
    }
    mask_clear(done); sel_end();
}
void sel_invert(void)
{
    u16 t, y, x, w, h; Tile p; if (!sel_on) return;
    for (t = 0; t < NT; t++) {
        x = t % TCOLS * TS; y = t / TCOLS * TS; if (x >= doc.w || y >= doc.h || !(p = mask_tile(sel, t))) continue;
        w = MIN(TS, doc.w - x); h = MIN(TS, doc.h - y); for (y = 0; y < TS; y++) for (x = 0; x < TS; x++, p++) *p = x < w && y < h ? 255 - *p : 0;
    }
    sel_end();
}
u8 sel_box(int *x0, int *y0, int *x1, int *y1)  /* what is selected is between them; everything if nothing is */
{
    u16 t, i; int x, y; Tile p;
    if (!sel_on) { *x0 = *y0 = 0; *x1 = doc.w; *y1 = doc.h; return 0; }
    *x0 = *y0 = 32767; *x1 = *y1 = 0;
    for (t = 0; t < NT; t++) if ((p = sel[t]) != NULL) for (i = 0; i < TS * TS; i++) if (p[i]) {
        x = t % TCOLS * TS + (i & 63); y = t / TCOLS * TS + (i >> 6);
        if (x < *x0) *x0 = x; if (x >= *x1) *x1 = x + 1; if (y < *y0) *y0 = y; if (y >= *y1) *y1 = y + 1;
    }
    return 1;
}

/* ---- rows from anywhere ---- */
static u8 take(u8 slot, int x, int y, u16 n)    /* into four, as it was before the step; n <= 64.  0: there is nothing */
{
    u8 *o = four; u16 k; Tile p; u8 any = 0;
    if (y < 0 || y >= TROWS * TS) { memset(four, 0, n * 4); return 0; }
    for (; n; n -= k, x += k, o += k * 4) {
        if (x < 0 || x >= TCOLS * TS) { k = x < 0 && (u16)-x < n ? -x : n; memset(o, 0, k * 4); continue; }
        k = MIN(n, TS - (x & 63)); p = before(slot, T_AT(x, y));
        if (p) { fmemcpy(o, p + ((y & 63) << 8 | (x & 63) << 2), k * 4); any = 1; } else memset(o, 0, k * 4);
    }
    return any;
}
static void by_sel(int x, int y, u16 n)         /* four, as much as is selected there */
{
    u16 i; u8 k, a; Tile p;
    for (i = 0; i < n; i++, x++) {
        p = x < 0 || y < 0 || x >= TCOLS * TS || y >= TROWS * TS ? NULL : sel[T_AT(x, y)]; a = p ? p[(y & 63) << 6 | (x & 63)] : 0;
        if (a != 255) for (k = 0; k < 4; k++) four[i * 4 + k] = X(a, four[i * 4 + k]);
    }
}

void move_by(int dx, int dy)                    /* the layer, or what is selected of it; the selection goes with it */
{
    static const u8 none[3]; u8 s = CUR_SLOT, on = sel_on; u16 x, y, n; int x0, y0, x1, y1; Map m;
    step_begin();
    if (!on) { transform_layer(s, T_SHIFT, doc.w, doc.h, -dx, -dy); if (no_memory) step_cancel(); else step_end(); return; }
    sel_box(&x0, &y0, &x1, &y1);
    for (y = y0; y < (u16)y1; y++) for (x = x0; x < (u16)x1; x += n) { n = MIN(TS - (x & 63), x1 - x); memset(cov, 255, n); paint_row(s, y, x, n, none, 1); }
    sel_on = 0;
    for (y = MAX(0, y0 + dy); (int)y < y1 + dy && y < doc.h; y++) for (x = MAX(0, x0 + dx); (int)x < x1 + dx && x < doc.w; x += n) {
        n = MIN(TS - (x & 63), MIN(x1 + dx, (int)doc.w) - x);
        if (take(s, (int)x - dx, (int)y - dy, n)) { by_sel((int)x - dx, (int)y - dy, n); over_row(s, y, x, n); }
    }
    if (no_memory) { step_cancel(); sel_on = 1; return; }
    step_end();
    if (mask_make(&m)) {
        Map old = sel; Tile p, q; sel = m;
        for (y = MAX(0, y0 + dy); (int)y < y1 + dy && y < doc.h; y++) for (x = MAX(0, x0 + dx); (int)x < x1 + dx && x < doc.w; x++) {
            u16 a = x - dx, b = y - dy; q = old[T_AT(a, b)]; if (!q || !q[(b & 63) << 6 | (a & 63)]) continue;
            if ((p = mask_tile(sel, T_AT(x, y))) != NULL) p[(y & 63) << 6 | (x & 63)] = q[(b & 63) << 6 | (a & 63)];
        }
        mask_clear(old); mem_free(old);
    }
    sel_end();
}

/* ---- all the layers, or what is seen, as one: 4 bytes a point into four, n <= 64 ---- */
void flat_row(u16 y, u16 x, u16 n)
{
    static u8 t[TS * 4]; u8 l; Props *p; Tile s;
    if (doc.paper) { u16 i; for (i = 0; i < n; i++) { four[i * 4] = doc.rgb[0]; four[i * 4 + 1] = doc.rgb[1]; four[i * 4 + 2] = doc.rgb[2]; four[i * 4 + 3] = 255; } } else memset(four, 0, n * 4);
    for (l = 0; l < doc.n; l++) {
        p = doc.p + doc.order[l]; if (!p->vis || !p->op || !(s = grid[doc.order[l]][T_AT(x, y)])) continue;
        h_scale(t, s + ((y & 63) << 8 | (x & 63) << 2), n, p->op); blend4((u8 FAR *)four, t, n, p->mode);
    }
}

/* ---- the clipboard of this program ---- */
Map clip; u16 clip_w, clip_h;
int copy_sel(u8 merged)
{
    int x0, y0, x1, y1; u16 x, y, n, i; u8 s = CUR_SLOT, k; Tile p;
    if (!clip && !mask_make(&clip)) return 0;
    for (i = 0; i < NT; i++) { tile_free(clip[i]); clip[i] = NULL; }
    sel_box(&x0, &y0, &x1, &y1); clip_w = x1 - x0; clip_h = y1 - y0;
    for (y = 0; y < clip_h; y++) for (x = 0; x < clip_w; x += n) {
        u16 a = x0 + x, b = y0 + y; n = MIN(TS - (x & 63), clip_w - x);
        if (merged) { n = MIN(n, TS - (a & 63)); flat_row(b, a, n); } else if (!take(s, a, b, n)) continue;
        if (sel_on) by_sel(a, b, n);
        for (i = 0, k = 0; i < n; i++) k |= four[i * 4 + 3]; if (!k) continue;
        if (!(p = clip[T_AT(x, y)])) { if (!(p = clip[T_AT(x, y)] = tile_new())) return 0; fmemset(p, 0, TILE_BYTES); }
        fmemcpy(p + ((y & 63) << 8 | (x & 63) << 2), four, n * 4);
    }
    return 1;
}
int paste_at(int x0, int y0, const char *name)  /* on a layer of its own */
{
    u16 x, y, n, s; int a, b; u8 on = sel_on; Tile p; u16 i, k;
    if (!clip || !clip_w) return 0;
    step_begin(); if (layer_add(name) < 0) { step_cancel(); return 0; }
    sel_on = 0; s = CUR_SLOT;
    for (y = MAX(0, -y0); y < clip_h && (int)y + y0 < (int)doc.h; y++) for (x = MAX(0, -x0); x < clip_w && (int)x + x0 < (int)doc.w; x += n) {
        a = x + x0; b = y + y0; n = MIN(TS - (x & 63), MIN(TS - (a & 63), MIN(clip_w - x, doc.w - a)));
        if (!(p = clip[T_AT(x, y)])) continue;
        fmemcpy(four, p + ((y & 63) << 8 | (x & 63) << 2), n * 4); for (i = 0, k = 0; i < n; i++) k |= four[i * 4 + 3]; if (k) over_row((u8)s, b, a, n);
    }
    sel_on = on; if (no_memory) { step_cancel(); return 0; } step_end(); return 1;
}

/* ---- other sizes.  Every tile is made anew from what there was ---- */
static u16 pa[TS + 1]; static u8 pf[TS];         /* for each point of the tile: where it begins in the source, and how far it is to the next */
static void places(u16 x, u16 n, u16 nw)
{
    u16 i; u32 q;
    for (i = 0; i < n; i++) if (nw >= doc.w) { q = ((u32)(2 * (x + i) + 1) * doc.w << 7) / nw; q = q < 128 ? 0 : q - 128; pa[i] = (u16)(q >> 8); pf[i] = (u8)q; } else pa[i] = (u16)((u32)(x + i) * doc.w / nw);
    if (nw < doc.w) pa[n] = (u16)((u32)(x + n) * doc.w / nw);
}
static u8 wide_row(u8 slot, u16 n, u16 nw, int y, u8 *o)        /* row y of the source, as wide as it will be */
{
    static u8 far1[TS * 4]; u16 i, a, b, m, cut = 0, s0, s1, s2, s3; u8 any = 0, first = 1; u8 *p;
    if (nw >= doc.w) {                          /* wider: between two points */
        for (i = 0; i < n; i++, o += 4) {
            a = pa[i]; if (first || a - cut >= 63) { cut = a; first = 0; any |= take(slot, a, y, 64); }
            p = four + (a - cut) * 4; memcpy(o, p, 4); memcpy(far1 + i * 4, a + 1 < doc.w ? p + 4 : p, 4);
        }
        o -= n * 4; if (any) for (i = 0; i < n; i++, o += 4) if (pf[i]) h_mix(o, o, far1 + i * 4, 4, pf[i]);
        return any;
    }
    for (i = 0; i < n; i++, o += 4) {           /* the mean of some: of 256 at most, so that it goes into 16 bits */
        a = pa[i]; b = pa[i + 1]; if (b - a > 256) b = a + 256; m = b - a; s0 = s1 = s2 = s3 = m / 2;
        for (; a < b; a++) { if (first || a - cut >= 64) { cut = a; first = 0; any |= take(slot, a, y, 64); } p = four + (a - cut) * 4; s0 += p[0]; s1 += p[1]; s2 += p[2]; s3 += p[3]; }
        if (m == 1) { o[0] = (u8)s0; o[1] = (u8)s1; o[2] = (u8)s2; o[3] = (u8)s3; } else { o[0] = (u8)(s0 / m); o[1] = (u8)(s1 / m); o[2] = (u8)(s2 / m); o[3] = (u8)(s3 / m); }
    }
    return any;
}

static u8 scaled_tile(u8 slot, u16 tx, u16 ty, u16 nw, u16 nh, Tile p)  /* 0: empty */
{
    static u8 r0[TS * 4], r1[TS * 4]; int y0 = -1, y1 = -1; u16 n = MIN(TS, nw - tx), h = MIN(TS, nh - ty), y, i, a, b, m; u8 any = 0, a0 = 0, a1 = 0; u8 FAR *o; places(tx, n, nw);
    for (y = 0; y < h; y++) {
        o = p + (y << 8);
        if (nh >= doc.h) {
            u32 q = ((u32)(2 * (ty + y) + 1) * doc.h << 7) / nh; u8 f; q = q < 128 ? 0 : q - 128; a = (u16)(q >> 8); f = (u8)q; b = MIN(a + 1, doc.h - 1);
            if ((int)a != y0) { if ((int)a == y1) { memcpy(r0, r1, n * 4); a0 = a1; } else a0 = wide_row(slot, n, nw, a, r0); y0 = a; }
            if ((int)b != y1) { a1 = wide_row(slot, n, nw, b, r1); y1 = b; }
            if (!a0 && !a1) continue; any = 1;
            h_mix(o, r0, r1, n * 4, f);
        } else {
            u16 *s = (u16 *)(void *)line; a = (u16)((u32)(ty + y) * doc.h / nh); b = (u16)((u32)(ty + y + 1) * doc.h / nh); if (b - a > 256) b = a + 256; m = b - a; memset(s, 0, n * 8); a0 = 0;
            for (; a < b; a++) if (wide_row(slot, n, nw, a, r0)) { a0 = 1; for (i = 0; i < n * 4; i++) s[i] += r0[i]; }
            if (a0) { any = 1; for (i = 0; i < n * 4; i++) o[i] = (u8)((s[i] + m / 2) / m); }
        }
    }
    return any;
}

void transform_layer(u8 s, u8 kind, u16 nw, u16 nh, int ox, int oy)     /* inside a step */
{
    u16 t, tx, ty, n, h, y, i, w = doc.w, dh = doc.h; Tile p; u8 any;
    for (t = 0; t < NT; t++) {
        tx = t % TCOLS * TS; ty = t / TCOLS * TS;
        if (tx >= nw || ty >= nh) { if (grid[s][t]) replace(s, t, NULL); continue; }
        if (!(t & 7) && working(t, NT)) { no_memory = 2; return; }
        if (!(p = tile_new())) return;
        fmemset(p, 0, TILE_BYTES); n = MIN(TS, nw - tx); h = MIN(TS, nh - ty); any = 0;
        if (kind == T_SCALE) any = scaled_tile(s, tx, ty, nw, nh, p);
        else for (y = 0; y < h; y++) {
            u32 FAR *o = (u32 FAR *)(p + (y << 8)), *q = (u32 *)four; u16 yy = ty + y;
            switch (kind) {
            case T_SHIFT: if (take(s, (int)tx + ox, (int)yy + oy, n)) { fmemcpy(o, four, n * 4); any = 1; } break;
            case T_FLIP_V: if (take(s, tx, dh - 1 - yy, n)) { fmemcpy(o, four, n * 4); any = 1; } break;
            case T_FLIP_H: case T_HALF: if (take(s, w - tx - n, kind == T_HALF ? dh - 1 - yy : yy, n)) { for (i = 0; i < n; i++) o[i] = q[n - 1 - i]; any = 1; } break;
            case T_RIGHT: case T_LEFT:
                for (i = 0; i < n; i++) {
                    u16 a = kind == T_RIGHT ? yy : w - 1 - yy, b = kind == T_RIGHT ? dh - 1 - (tx + i) : tx + i; Tile g = before(s, T_AT(a, b));
                    if (g) { o[i] = *(u32 FAR *)(g + ((b & 63) << 8 | (a & 63) << 2)); any = 1; }
                }
            }
        }
        if (any || grid[s][t]) { if (!any) { tile_free(p); p = NULL; } replace(s, t, p); } else tile_free(p);
        if (no_memory) return;
    }
}

int transform(u8 kind, u16 nw, u16 nh, int ox, int oy)  /* the whole picture */
{
    u8 i;
    if (!nw || !nh || nw > MAX_W || nh > MAX_H) return 0;
    step_begin();
    for (i = 0; i < doc.n && !no_memory; i++) transform_layer(doc.order[i], kind, nw, nh, ox, oy);
    if (no_memory) { step_cancel(); return 0; }
    doc.w = nw; doc.h = nh; sel_none(); step_end(); return 1;
}

/* ---- other colours, for the layer or what is selected of it ---- */
static u8 clamp_to(i16 v, u8 most) { return v < 0 ? 0 : v > (i16)most ? most : (u8)v; }
static void store(u8 slot, u16 t, u16 y, u8 *now)       /* a row of a tile: as much of it as is selected */
{
    Tile d, m = sel_on ? sel[t] : NULL; u16 i; u8 k, a; u8 FAR *o;
    if (sel_on && !m) return;
    if (!(d = touch(slot, t))) return;
    o = d + (y << 8); if (!sel_on) { fmemcpy(o, now, TS * 4); return; }
    m += y << 6; for (i = 0; i < TS; i++, o += 4, now += 4) if ((a = m[i]) != 0) for (k = 0; k < 4; k++) o[k] = a == 255 ? now[k] : X(255 - a, o[k]) + X(a, now[k]);
}

void adjust(u8 kind, const u8 *table, const i16 *m)     /* A_TABLE: 256 for each of red, green and blue; A_MATRIX: 9 parts in 256 */
{
    u16 t, y, i, s = CUR_SLOT; u8 k, a; u8 *p;
    step_begin();
    for (t = 0; t < NT && !no_memory; t++) if (grid[s][t] && (!sel_on || sel[t])) {
        if (working(t, NT)) { no_memory = 2; break; }
        for (y = 0; y < TS; y++) {
            fmemcpy(four, grid[s][t] + (y << 8), TS * 4);
            for (i = 0, p = four; i < TS; i++, p += 4) if ((a = p[3]) != 0) {
                if (kind == A_TABLE) for (k = 0; k < 3; k++) { if (a == 255) p[k] = table[k << 8 | p[k]]; else p[k] = X(a, table[k << 8 | (u8)((u16)p[k] * 255u / a)]); }
                else { u8 r = p[0], g = p[1], b = p[2]; for (k = 0; k < 3; k++) p[k] = clamp_to((i16)((IMUL(m[k * 3], r) + IMUL(m[k * 3 + 1], g) + IMUL(m[k * 3 + 2], b) + 128) >> 8), a); }
            }
            store((u8)s, t, y, four);
        }
    }
    if (no_memory) step_cancel(); else step_end();
}

/* ---- blur: the mean of 2r + 1 points, along and down, twice.  Tile by tile, with enough around it ---- */
int blur(u8 r, u8 sharpen)                      /* sharpen: away from the blurred instead */
{
    u16 t, y, i, k, s = CUR_SLOT, m = 2 * r, w = TS + 2 * m, st = w * 4; u8 FAR *b, pass; u16 by = 65535u / (2 * r + 1) + 1; int tx, ty, near_; Tile p;
    if (r < 1 || r > 8 || !(b = (u8 FAR *)mem_get(96u * 96 * 4))) return 0;
    step_begin();
    for (t = 0; t < NT && !no_memory; t++) {
        tx = t % TCOLS * TS; ty = t / TCOLS * TS; if (tx >= (int)doc.w || ty >= (int)doc.h || (sel_on && !sel[t])) continue;
        if (working(t, NT)) { no_memory = 2; break; }
        for (near_ = 0, y = 0; y < w; y++) {    /* the edge of the picture goes on outside it */
            int yy = ty - (int)m + (int)y; yy = yy < 0 ? 0 : yy >= (int)doc.h ? doc.h - 1 : yy;
            for (i = 0; i < w; i += k) { k = MIN(TS, w - i); near_ |= take((u8)s, tx - (int)m + (int)i, yy, k); fmemcpy(b + y * st + i * 4, four, k * 4); }
            for (i = 0; i < w; i++) { int xx = tx - (int)m + (int)i; if (xx < 0) *(u32 FAR *)(b + y * st + i * 4) = *(u32 FAR *)(b + y * st + m * 4); else if (xx >= (int)doc.w) *(u32 FAR *)(b + y * st + i * 4) = *(u32 FAR *)(b + y * st + (doc.w - 1 - tx + m) * 4); }
        }
        if (!near_) continue;
        for (pass = 0; pass < 2; pass++) {
            for (y = 0; y < w; y++) for (k = 0; k < 4; k++) h_box(b + y * st + k, w, 4, r, by);
            for (i = 0; i < st; i++) h_box(b + i, w, st, r, by);
        }
        p = before((u8)s, t);
        for (y = 0; y < TS; y++) {
            fmemcpy(four, b + (y + m) * st + m * 4, TS * 4);
            if (sharpen) { if (!p) break; for (i = 0; i < TS * 4; i += 4) { u8 a = p[(y << 8) + i + 3]; for (k = 0; k < 3; k++) { i16 o = p[(y << 8) + i + k]; four[i + k] = clamp_to(o + (o - (i16)four[i + k]), a); } four[i + 3] = a; } }
            if (tx + TS > (int)doc.w) memset(four + (doc.w - tx) * 4, 0, (TS - (doc.w - tx)) * 4); if (ty + (int)y >= (int)doc.h) memset(four, 0, TS * 4);
            store((u8)s, t, y, four);
        }
    }
    mem_free(b); if (no_memory) { step_cancel(); return 0; } step_end(); return 1;
}
