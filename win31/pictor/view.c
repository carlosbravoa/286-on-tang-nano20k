/* view.c - the picture in the window: enlarged or reduced, and with 216 colours
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"

u8 FAR *dith, FAR *vb[V_BLOCKS]; u16 vw, vh, vstride, vrpb; i16 vx, vy, zoom = 1; static u8 order[8][8]; static u8 wide[1024 * 3 + 32];
#define MAX_VW 1024

int view_init(u8 levels)                        /* what each colour adds to the number, for each of 64 thresholds */
{
    u16 t, v; u8 c, x, y, step = 255 / (levels - 1), k;
    if (!(dith = (u8 FAR *)mem_get(49152u))) return 0;
    for (y = 0; y < 8; y++) for (x = 0; x < 8; x++) { u8 a = x ^ y, b = y; order[y][x] = (u8)((a & 1) << 5 | (b & 1) << 4 | (a & 2) << 2 | (b & 2) << 1 | (a & 4) >> 1 | (b & 4) >> 2); }
    for (t = 0; t < 64; t++) for (c = 0; c < 3; c++) {
        u8 by = c == 0 ? 36 : c == 1 ? 6 : 1;
        for (v = 0; v < 256; v++) { k = (u8)((v + (u16)(step * t + step / 2) / 64) / step); if (k >= levels) k = levels - 1; dith[(t * 3 + c) << 8 | v] = (u8)(k * (5 / (levels - 1)) * by); }
    }
    return 1;
}

int view_size(u16 w, u16 h)
{
    u8 i; for (i = 0; i < V_BLOCKS; i++) if (vb[i]) { mem_free(vb[i]); vb[i] = NULL; }
    if (w > MAX_VW) w = MAX_VW;
    vw = w; vh = h; vstride = (w + 3) & ~3; if (!w || !h) return 1; vrpb = 32000u / vstride; if ((h + vrpb - 1) / vrpb > V_BLOCKS) { vh = 0; return 0; }
    for (i = 0; i < (h + vrpb - 1) / vrpb; i++) if (!(vb[i] = (u8 FAR *)mem_get(vstride * vrpb))) { vw = vh = 0; return 0; }
    return 1;
}
u8 FAR *view_row(u16 y) { return vb[y / vrpb] + (vrpb - 1 - y % vrpb) * vstride; }

static i16 full(u16 n) { return zoom > 0 ? (i16)(n * zoom) : (i16)((n + (u16)-zoom - 1) / (u16)-zoom); }       /* of the picture, in the window */
void view_fix(void)
{
    i16 w = full(doc.w), h = full(doc.h);
    if (w <= (i16)vw) vx = -(((i16)vw - w) >> 1); else { if (vx > w - (i16)vw + 24) vx = w - (i16)vw + 24; if (vx < -24) vx = -24; }
    if (h <= (i16)vh) vy = -(((i16)vh - h) >> 1); else { if (vy > h - (i16)vh + 24) vy = h - (i16)vh + 24; if (vy < -24) vy = -24; }
}

static i16 near_by(i32 v) { return (i16)(v < OUT_LOW ? OUT_LOW : v > OUT_HIGH ? OUT_HIGH : v); }
void to_doc(int x, int y, i16 *dx, i16 *dy)     /* the middle of what is there */
{
    i32 a = (i32)x + vx, b = (i32)y + vy;
    if (zoom > 0) { a = (a * 16 + 8) / zoom; b = (b * 16 + 8) / zoom; } else { a = a * 16 * -zoom + 8; b = b * 16 * -zoom + 8; }
    *dx = near_by(a); *dy = near_by(b);
}
void to_view(int x, int y, int *wx, int *wy) { if (zoom > 0) { *wx = x * zoom - vx; *wy = y * zoom - vy; } else { *wx = x / -zoom - vx; *wy = y / -zoom - vy; } }

static void marks(int y, int x, int n, u8 *o)   /* what is selected of n points of a row of the window; 0 outside of the picture */
{
    int q = y + vy, k; u16 xx, yy; Tile p; u8 v; yy = zoom > 0 ? q / zoom : q * -zoom; if (q < 0 || yy >= doc.h) { memset(o, 0, n); return; }
    for (q = x + vx; n; n -= k, o += k, q += k) {
        if (q < 0) { *o = 0; k = 1; continue; }
        xx = zoom > 0 ? q / zoom : q * -zoom; if (xx >= doc.w) { memset(o, 0, n); return; }
        p = sel[T_AT(xx, yy)]; if (p) p += (yy & 63) << 6 | (xx & 63);
        if (zoom == 1) { k = MIN(n, TS - (int)(xx & 63)); k = MIN(k, (int)(doc.w - xx)); if (p) fmemcpy(o, p, k); else memset(o, 0, k); }
        else { k = zoom > 1 ? MIN(n, zoom - q % zoom) : 1; v = p ? *p : 0; if (k == 1) *o = v; else memset(o, v, k); }
    }
}

void view_draw(int x0, int y0, int x1, int y1)
{
    int y, i, a, b, last = -1; i16 w = full(doc.w), h = full(doc.h); u8 pages[8];
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > (int)vw) x1 = vw; if (y1 > (int)vh) y1 = vh; if (x0 >= x1) return;
    x0 &= ~7;                                   /* the pattern begins there */
    a = MAX(x0, -vx); b = MIN(x1, w - vx);      /* the picture is between a and b */
    if (a & 7 && a < b) { i = a & ~7; if (i < x0) i = x0; } else i = a;
    for (y = y0; y < y1; y++) {
        u8 FAR *o = view_row(y); int py = y + vy, dy, dx0_, n, k; u8 *s, *d;
        if (py < 0 || py >= h || a >= b) { fmemset(o + x0, OUTSIDE, x1 - x0); continue; }
        dy = zoom > 0 ? py / zoom : py * -zoom; if (dy >= (int)doc.h) dy = doc.h - 1;
        k = a & 7;                              /* the first point has this place in the pattern */
        if (dy != last) {
            last = dy;
            if (zoom == 1) compose(dy, a + vx, b - a);
            else if (zoom > 1) {
                dx0_ = (a + vx) / zoom; n = (b - 1 + vx) / zoom - dx0_ + 1; compose(dy, dx0_, n);
                { int j = (a + vx) % zoom, m = b - a; s = line; d = wide; for (; m; m--, d += 3) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; if (++j == zoom) { j = 0; s += 3; } } }
            } else {                            /* the mean of so many beside each other */
                int z = -zoom, m, j; dx0_ = (a + vx) * z; n = MIN((b - a) * z, (int)doc.w - dx0_); compose(dy, dx0_, n);
                for (s = line, d = wide, m = b - a; m; m--, d += 3) { u16 r = 0, g = 0, l = 0; int q = MIN(z, n); if (!q) { d[0] = d[-3]; d[1] = d[-2]; d[2] = d[-1]; continue; }
                    for (j = 0; j < q; j++, s += 3) { r += s[0]; g += s[1]; l += s[2]; } n -= q; d[0] = (u8)(r / q); d[1] = (u8)(g / q); d[2] = (u8)(l / q); }
            }
        }
        for (i = 0; i < 8; i++) pages[i] = order[y & 7][(k + i) & 7] * 3;
        h_dither(zoom == 1 ? line : wide, o + a, b - a, pages);
        if (a > x0) fmemset(o + x0, OUTSIDE, a - x0);
        if (b < x1) fmemset(o + b, OUTSIDE, x1 - b);
        if (zoom >= 8) {                        /* lines between the points */
            if ((py + 1) % zoom == 0) fmemset(o + a, DARKER, b - a); else for (i = a + (zoom - 1 - (a + vx) % zoom); i < b; i += zoom) o[i] = DARKER;
        }
        if (sel_on) {                           /* a line of black and white around what is selected.  line is free: only wide is used again */
            int m = b - a, r; u8 *u = line, *c = line + m + 1, *l = line + 2 * m + 2; marks(y, a - 1, m + 2, c - 1);
            if (h_run((u8 FAR *)c, 0, m) < (u16)m) {
                marks(y - 1, a, m, u); marks(y + 1, a, m, l);
                for (i = 0; i < m; i++) {
                    if (c[i] < 128) { i += h_run((u8 FAR *)(c + i), c[i], m - i) - 1; continue; }
                    if (i && u[i] == 255 && l[i] == 255 && c[i] == 255) { r = h_run((u8 FAR *)(c + i), 255, m + 1 - i) - 1; if (r > 1) { r = MIN(r, (int)h_run((u8 FAR *)(u + i), 255, m - i)); r = MIN(r, (int)h_run((u8 FAR *)(l + i), 255, m - i)); if (c[i - 1] >= 128 && r > 1) { i += r - 1; continue; } } }
                    if (c[i - 1] < 128 || c[i + 1] < 128 || u[i] < 128 || l[i] < 128) o[a + i] = (a + i + y) & 4 ? 215 : 0;
                }
            }
        }
    }
}

void dither_row(u8 *rgb, u8 FAR *out, u16 n, u16 x, u16 y)
{
    u8 pages[8], i; for (i = 0; i < 8; i++) pages[i] = order[y & 7][(x + i) & 7] * 3;
    h_dither(rgb, out, n, pages);
}

void view_shift(int dx, int dy)
{
    int y, n = (int)vw - abs(dx), y0 = dy > 0 ? (int)vh - 1 : 0, step = dy > 0 ? -1 : 1, h = (int)vh - abs(dy);
    if (n <= 0 || h <= 0) return;
    for (y = y0; h; h--, y += step) {
        u8 FAR *to = view_row(y), FAR *from = view_row(y - dy);
        if (dy) fmemcpy(to + MAX(dx, 0), from + MAX(-dx, 0), n); else { fmemcpy(wide, from + MAX(-dx, 0), n); fmemcpy(to + MAX(dx, 0), wide, n); }
    }
}
