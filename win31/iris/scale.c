/* scale.c - the rows of a picture, made smaller and turned as they come
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "image.h"

Grid pic;
u16 box_w = 640, box_h = 480, src_w, src_h, out_rows;
u8  full_size, orient = 1, out_flip;

static u16 in_w, in_h, tw, th;          /* before turning */
static u16 ty, next_y, summed;          /* the row that is being made, where the next begins, rows in it */
static u16 FAR *acc;                    /* sums of the rows in it */
u8  run[MAX_WIDE + 1];                  /* how many points of the source make one */
u16 recip[256];                         /* 65536 / n, a little more */
static u8  FAR *line;                   /* the finished row */
static u8  by_w, by_h;                  /* it becomes narrower, lower */

u8 FAR *grid_row(Grid *g, u16 y)
{
    return g->b[y / g->rpb] + (y % g->rpb) * g->stride;
}

static void NEAR fit(u16 w, u16 h, u16 bw, u16 bh, u16 *rw, u16 *rh)
{
    u32 a;
    if (w <= bw && h <= bh) { *rw = w; *rh = h; return; }
    a = (u32)h * bw / w;                                /* as wide as the box */
    if (a <= bh) { *rw = bw; *rh = a ? (u16)a : 1; }
    else { a = (u32)w * bh / h; *rw = a ? (u16)a : 1; *rh = bh; }
}

void out_target(u16 w, u16 h, u16 *rw, u16 *rh)
{
    u16 bw = box_w, bh = box_h; u32 room;
    if (full_size) bw = bh = MAX_WIDE;
    else if (orient >= 5) { bw = box_h; bh = box_w; }
    fit(w, h, bw, bh, rw, rh);
    /* three bytes a point have to go into memory, and one more a point after that */
    room = memleft();
    room = room > 700000L ? (room - 500000L) / 4 : room / 8;
    while ((u32)*rw * *rh > room && *rw > 32 && *rh > 32) {
        bw = *rw - *rw / 16; bh = *rh - *rh / 16; fit(w, h, bw, bh, rw, rh);
    }
}

void out_begin(u16 w, u16 h)
{
    u16 i, x, e, n, m; u32 p;
    if (!w || !h || w > 21000) fail(E_SIZE);
    in_w = w; in_h = h;
    out_target(w, h, &tw, &th);
    by_w = tw != w; by_h = th != h;
    pic.w = orient >= 5 ? th : tw; pic.h = orient >= 5 ? tw : th;
    pic.stride = pic.w * 3;
    pic.rpb = 65000u / pic.stride;
    pic.blocks = (pic.h + pic.rpb - 1) / pic.rpb;
    if (pic.blocks > MAX_BLOCKS) fail(E_SIZE);
    for (i = 0; i < pic.blocks; i++) {
        n = i == pic.blocks - 1 ? pic.h - i * pic.rpb : pic.rpb;
        pic.b[i] = getmem(n * pic.stride);
        fmemset(pic.b[i], 255, n * pic.stride);
    }
    line = getmem(tw * 3 + 3);
    if (by_w) {
        if (w / tw >= 255) fail(E_SIZE);
        for (x = e = 0; x < tw; x++) { p = (u32)(x + 1) * w; m = (u16)(p / tw); run[x] = (u8)(m - e); e = m; }
    }
    for (i = 1; i < 256; i++) recip[i] = 65535u / i + 1;
    if (by_h) acc = getmem(tw * 6);
    ty = summed = out_rows = 0;
    next_y = (u16)((u32)h / th);
}

/* a finished row goes to its place */
static void NEAR put(u16 y, u8 FAR *s)
{
    u16 x, r; i16 d; u8 FAR *p;
    if (out_flip) y = th - 1 - y;
    switch (orient) {
    case 3: case 4: y = th - 1 - y;
    }
    if (orient < 5) {
        p = grid_row(&pic, y);
        if (orient == 2 || orient == 3)
            for (x = tw, p += (tw - 1) * 3; x; x--, p -= 3, s += 3) { p[0] = s[0]; p[1] = s[1]; p[2] = s[2]; }
        else fmemcpy(p, s, tw * 3);
        return;
    }
    /* the row becomes a column */
    if (orient == 6 || orient == 7) y = th - 1 - y;
    d = orient == 7 || orient == 8 ? -1 : 1;
    r = d < 0 ? tw - 1 : 0;
    for (x = 0; x < tw; x++, r += d, s += 3) {
        p = grid_row(&pic, r) + y * 3; p[0] = s[0]; p[1] = s[1]; p[2] = s[2];
    }
}

#ifdef HOST
static void h_narrow(u8 *s, u8 *d, u16 w)
{
    u8 *r = run; u16 n, a, b, c, i;
    for (; w; w--, d += 3) {
        n = *r++;
        if (n == 1) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; s += 3; continue; }
        a = b = c = n >> 1;
        for (i = n; i; i--, s += 3) { a += s[0]; b += s[1]; c += s[2]; }
        d[0] = (u8)UMULH(a, recip[n]); d[1] = (u8)UMULH(b, recip[n]); d[2] = (u8)UMULH(c, recip[n]);
    }
}
static void h_sum(u8 *s, u16 *a, u16 n, u16 more) { for (; n; n--, a++, s++) *a = more ? *a + *s : *s; }
static void h_mean(u16 *a, u8 *d, u16 n, u16 rows)
{
    u16 f = 65535u / rows + 1;
    for (; n; n--) *d++ = rows == 2 ? (u8)((*a++ + 1) >> 1) : (u8)UMULH(*a++ + (rows >> 1), f);
}
#endif

void out_row(u8 FAR *s)
{
    if (out_rows >= in_h) return;
    out_rows++;
    if (by_w) { h_narrow(s, line, tw); s = line; }
    if (!by_h) put(out_rows - 1, s);
    else {
        if (!summed && out_rows == next_y) put(ty, s);
        else {
            if (summed < 256) { h_sum(s, acc, tw * 3, summed); summed++; }
            if (out_rows == next_y) { h_mean(acc, line, tw * 3, summed); put(ty, line); }
        }
        if (out_rows == next_y) { ty++; summed = 0; next_y = (u16)(UMUL(ty + 1, in_h) / th); }
    }
    if (!(out_rows & 7)) poll();
}

void out_some(u16 y, u16 x, u16 dx, u16 n, u8 FAR *s)
{
    u16 px, py = by_h ? (u16)((u32)y * th / in_h) : y, rx, ry; u8 FAR *p; u32 ax, step;
    if (out_flip) py = th - 1 - py;
    ax = (u32)x * tw; step = (u32)dx * tw;
    for (; n; n--, s += 3, ax += step) {
        px = by_w ? (u16)(ax / in_w) : (u16)(ax / tw);
        rx = px; ry = py;
        switch (orient) {
        case 2: rx = tw - 1 - px; break;
        case 3: rx = tw - 1 - px; ry = th - 1 - py; break;
        case 4: ry = th - 1 - py; break;
        case 5: rx = py; ry = px; break;
        case 6: rx = th - 1 - py; ry = px; break;
        case 7: rx = th - 1 - py; ry = tw - 1 - px; break;
        case 8: rx = py; ry = tw - 1 - px; break;
        }
        p = grid_row(&pic, ry) + rx * 3; p[0] = s[0]; p[1] = s[1]; p[2] = s[2];
    }
}

void out_end(void)
{
}
