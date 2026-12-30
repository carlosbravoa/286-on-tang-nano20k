/* brush.c - brushes: round, hard or soft, along a smooth line
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A stroke keeps how much it covers of each point, the most of all its dabs, and paints over what there was before
   it began: so it has the same strength where it crosses itself.  The airbrush adds its dabs instead. */
#include "paint.h"

#define TIP_ROW (MAX_SIZE + 4)
static u8 FAR *tips; static u8 made[16];        /* the tip, at up to 4 x 4 places inside a point */
static u8 fall[513];                            /* how much it covers, by the square of the distance */
static u8 parts, tw; static u16 tip_bytes;      /* places in a point, width of a tip */
static Map mask; static Brush br; static u8 rgb_[3], erase_, mirror_;
static i16 lx, ly, px, py; static u16 gap, left_; static u8 one_point, points;
int dx0, dy0, dx1, dy1;

void dirty_none(void) { dx0 = dy0 = 32767; dx1 = dy1 = -1; }
void dirty(int x0, int y0, int x1, int y1)
{
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > (int)doc.w) x1 = doc.w; if (y1 > (int)doc.h) y1 = doc.h;
    if (x0 >= x1 || y0 >= y1) return;
    if (x0 < dx0) dx0 = x0; if (y0 < dy0) dy0 = y0; if (x1 > dx1) dx1 = x1; if (y1 > dy1) dy1 = y1;
}

int brush_init(void) { return (tips = (u8 FAR *)mem_get(TIP_ROW * TIP_ROW + 16)) != NULL && mask_make(&mask); }

static u16 root(u32 v) { u32 r = 0, b = 1ul << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (u16)r; }

/* distances in 1/16; the edge is as wide as a point at least */
static u32 far2; static u16 scale;               /* where it ends, squared; that in 512 parts */
static void tip_begin(void)
{
    u16 i, r = (u16)br.size * 8, out = r + 8, in = (u16)(UMUL(r, br.hard) / 255), d; u32 t;
    in = in > 8 ? in - 8 : 0; if (br.hard == 255) in = r - 8;
    far2 = UMUL(out, out); scale = (u16)(far2 >> 9) + 1;
    for (i = 0; i < 512; i++) {
        d = root(UMUL(scale, i) + scale / 2);
        if (d >= out) fall[i] = 0; else if (d <= in) fall[i] = 255; else { t = 1024ul * (out - d) / (out - in); t = (t * t >> 10) * (3072 - 2 * t) >> 10; fall[i] = (u8)(t * 255 >> 10); }
    }
    fall[511] = fall[512] = 0;
    /* the width is even, and the middle is in the middle or up to a point after it */
    parts = br.size <= 12 ? 4 : br.size <= 32 ? 2 : 1; tw = (br.size + (parts > 1 ? 4 : 2)) & ~1;
    tip_bytes = (u16)tw * tw; memset(made, 0, sizeof made); one_point = br.size == 1;
    if (br.flow) for (i = 0; i < 512; i++) fall[i] = (u8)(UMUL(fall[i], br.flow) / 255);
}

static u8 FAR *tip_at(u8 fx, u8 fy)             /* the middle is that many parts after the middle of the tip */
{
    u8 k = fy * parts + fx, x, y; u8 FAR *p = tips + k * tip_bytes, FAR *q = p; i16 c = (i16)tw * 8 - 8, ox, oy; u32 d;
    if (made[k]) return p;
    made[k] = 1; ox = c + (i16)fx * 16 / parts; oy = c + (i16)fy * 16 / parts;
    for (y = 0; y < tw; y++) for (x = 0; x < tw; x++) {
        i16 a = (i16)x * 16 - ox, b = (i16)y * 16 - oy; d = (u32)IMUL(a, a) + (u32)IMUL(b, b); *q++ = d >= far2 ? 0 : fall[(u16)(d / scale)];
    }
    return p;
}

static void dab1(i16 x, i16 y)                  /* the middle, in 1/16 */
{
    int tx, ty, r, x0, x1, y0, y1; u8 fx = 0, fy = 0; u8 FAR *tip; static u8 row[TIP_ROW + 1]; u8 w = tw; u16 t, k, i;
    if (one_point) { tx = x >> 4; ty = y >> 4; w = 1; row[0] = br.flow ? br.flow : 255; tip = NULL; }
    else {                                      /* to the nearest of those places */
        x += 8 / parts; y += 8 / parts; fx = (u8)((x & 15) * parts >> 4); fy = (u8)((y & 15) * parts >> 4);
        tx = (x >> 4) - tw / 2; ty = (y >> 4) - tw / 2; tip = tip_at(fx, fy);
    }
    x0 = MAX(tx, 0); x1 = MIN(tx + (int)w, (int)doc.w); y0 = MAX(ty, 0); y1 = MIN(ty + (int)w, (int)doc.h); if (x0 >= x1 || y0 >= y1) return;
    dirty(x0, y0, x1, y1);
    for (r = y0; r < y1; r++) {
        if (tip) fmemcpy(row, tip + (u16)(r - ty) * w, w);
        for (i = x0; i < (u16)x1; i += k) {
            Tile m; u8 FAR *mp; u8 *tp = row + (i - tx); u16 j;
            k = TS - (i & 63); if (k > (u16)x1 - i) k = (u16)x1 - i;
            t = T_AT(i, r); if (erase_ && !before(CUR_SLOT, t)) continue;
            if (sel_on && !sel[t]) continue;
            if (!(m = mask_tile(mask, t))) continue;
            mp = m + ((r & 63) << 6 | (i & 63));
            if (br.flow) for (j = 0; j < k; j++) { if (tp[j]) { mp[j] = 255 - mul[(u16)(255 - mp[j]) << 8 | (u8)(255 - tp[j])]; cov[j] = mp[j]; } else cov[j] = 0; }
            else if (!h_most(mp, tp, cov, k)) continue;
            if (br.op != 255) for (j = 0; j < k; j++) cov[j] = mul[(u16)br.op << 8 | cov[j]];
            paint_row(CUR_SLOT, r, i, k, rgb_, erase_);
        }
    }
}

static void dab(i16 x, i16 y)
{
    i16 mx = (i16)(doc.w * 16 - x), my = (i16)(doc.h * 16 - y);
    if (one_point) { mx--; my--; }
    dab1(x, y); if (mirror_ & 1) dab1(mx, y); if (mirror_ & 2) dab1(x, my); if (mirror_ == 3) dab1(mx, my);
}

void stroke_begin(const Brush *b, const u8 *rgb, u8 erase, u8 mirror, i16 x, i16 y)
{
    step_begin(); br = *b; if (!br.size) br.size = 1; memcpy(rgb_, rgb, 3); erase_ = erase; mirror_ = mirror; mask_clear(mask); tip_begin();
    gap = one_point ? 16 : MAX(8, (u16)br.size * 2); if (br.flow) gap = MAX(16, (u16)br.size * 4);
    if (br.hard < 128 && !br.flow && br.size > 8) gap = (u16)br.size * 2;
    lx = px = x; ly = py = y; left_ = gap; points = 1; dab(x, y);
}

void stroke_line(i16 x, i16 y)                  /* dabs at equal distances, also from one piece to the next */
{
    i32 dx = (i32)x - lx, dy = (i32)y - ly; u32 len; u16 n; i16 ox = lx, oy = ly;
    if (one_point) {                            /* without gaps or corners */
        i16 a = (i16)(x >> 4) - (lx >> 4), b = (i16)(y >> 4) - (ly >> 4), i, m = MAX(abs(a), abs(b));
        for (i = 1; i <= m; i++) dab((i16)(((ox >> 4) + (IMUL(a, i) * 2 + (a < 0 ? -m : m)) / (2 * m)) * 16 + 8), (i16)(((oy >> 4) + (IMUL(b, i) * 2 + (b < 0 ? -m : m)) / (2 * m)) * 16 + 8));
        lx = x; ly = y; return;
    }
    len = root((u32)(dx * dx) + (u32)(dy * dy)); if (!len) return;
    for (n = left_; n <= len; n += gap) { dab((i16)(ox + dx * n / (i32)len), (i16)(oy + dy * n / (i32)len)); if (n > 65535u - gap) break; }
    left_ = (u16)(n - len); lx = x; ly = y;
}

void stroke_to(i16 x, i16 y)                    /* a curve from the middle of the last two points to the middle of the next two */
{
    i16 sx = lx, sy = ly, ex, ey; u8 i, n; u16 d;
    if (one_point || points < 2) { if (points < 2) points++; ex = (i16)(((i32)px + x) >> 1); ey = (i16)(((i32)py + y) >> 1); if (one_point) { ex = x; ey = y; } stroke_line(ex, ey); px = x; py = y; return; }
    ex = (i16)(((i32)px + x) >> 1); ey = (i16)(((i32)py + y) >> 1); d = (u16)(abs(ex - sx) + abs(ey - sy));
    n = d < 64 ? 1 : d < 1600 ? (u8)(d / 80 + 2) : 24;
    for (i = 1; i <= n; i++) {                  /* (1-t)^2 s + 2t(1-t) p + t^2 e */
        i32 a = (i32)(n - i) * (n - i), b = 2l * i * (n - i), c = (i32)i * i, q = (i32)n * n;
        stroke_line((i16)((a * sx + b * px + c * ex) / q), (i16)((a * sy + b * py + c * ey) / q));
    }
    px = x; py = y;
}

void stroke_more(void) { if (br.flow) dab(lx, ly); }
void stroke_end(void) { if (points > 1 && !one_point) stroke_line(px, py); mask_clear(mask); step_end(); }

static i16 sine(u8 i)                           /* of a turn in 256 parts, times 16384 */
{
    static const i16 q[17] = { 0, 1606, 3196, 4756, 6270, 7723, 9102, 10394, 11585, 12665, 13623, 14449, 15137, 15679, 16069, 16305, 16384 };
    u8 a = i & 127, k; i16 v; if (a > 64) a = 128 - a; k = a >> 2; v = k == 16 ? q[16] : q[k] + (i16)(IMUL(q[k + 1] - q[k], a & 3) >> 2); return i & 128 ? -v : v;
}
void outline(u8 round, int x0, int y0, int x1, int y1, const Brush *b, const u8 *rgb)
{
    i16 cx = (i16)(((i32)x0 + x1 + 1) * 8), cy = (i16)(((i32)y0 + y1 + 1) * 8), rx = abs(x1 - x0) * 8, ry = abs(y1 - y0) * 8; u16 i;
#define ROUND_X(i) ((i16)(cx + (i16)(IMUL(rx, sine((u8)((i) + 64))) >> 14)))
#define ROUND_Y(i) ((i16)(cy + (i16)(IMUL(ry, sine((u8)(i))) >> 14)))
    if (round) { stroke_begin(b, rgb, 0, 0, ROUND_X(0), ROUND_Y(0)); for (i = 2; i <= 256; i += 2) stroke_line(ROUND_X(i), ROUND_Y(i)); }
    else { stroke_begin(b, rgb, 0, 0, cx - rx, cy - ry); stroke_line(cx + rx, cy - ry); stroke_line(cx + rx, cy + ry); stroke_line(cx - rx, cy + ry); stroke_line(cx - rx, cy - ry); }
    px = lx; py = ly; stroke_end();
}
