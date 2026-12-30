/* gif.c - GIF pictures: the first image of the file
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "image.h"

static u8 pal_[256][3];
static u16 blk;                                 /* bytes left in this block; 0xFFFF: no more */
static u16 iw, ih, ix, iy, sw, sh, gx, gy; static u8 lace, pass;
static u8 FAR *row, FAR *rgb;
#ifdef WITH_ALPHA
static u8 FAR *cover; static i16 clear_;                /* what is transparent has no cover */
#endif

static u8 NEAR gbyte(void)
{
    if (blk == 0xFFFFu) return 0;
    if (!blk) { blk = GETC(); if (!blk || in_past) { blk = 0xFFFFu; return 0; } }
    blk--;
    return GETC();
}

static void NEAR colors(u16 n)
{
    u16 i;
    for (i = 0; i < n; i++) { pal_[i][0] = GETC(); pal_[i][1] = GETC(); pal_[i][2] = GETC(); }
}

static void NEAR blank(u16 n)                        /* rows of the screen that the image does not cover */
{
#ifdef WITH_ALPHA
    fmemset(cover, 0, sw); row_alpha = cover;
#endif
    for (; n; n--) { fmemset(rgb, 255, sw * 3); out_row(rgb); }
}

static u8 finished;
static void NEAR line_done(void)
{
    static const u8 start[4] = { 0, 4, 2, 1 }, step[4] = { 8, 8, 4, 2 };
    u8 FAR *s = row, FAR *d; u16 x, n; u8 *p;
    n = iw; if (gx >= sw) n = 0; else if (n > sw - gx) n = sw - gx;
#ifdef WITH_ALPHA
    fmemset(cover, 0, sw); row_alpha = cover; for (x = 0; x < n; x++) if ((i16)row[x] != clear_) cover[(lace ? 0 : gx) + x] = 255;
#endif
    if (!lace) {
        if (n != sw) fmemset(rgb, 255, sw * 3);
        for (d = rgb + gx * 3, x = n; x; x--, d += 3) { p = pal_[*s++]; d[0] = p[0]; d[1] = p[1]; d[2] = p[2]; }
        if (gy + iy < sh) out_row(rgb);
        if (++iy == ih) finished = 1;
    } else {
        for (d = rgb, x = n; x; x--, d += 3) { p = pal_[*s++]; d[0] = p[0]; d[1] = p[1]; d[2] = p[2]; }
        if (gy + iy < sh && n) out_some(gy + iy, gx, 1, n, rgb);
        iy += step[pass];
        while (iy >= ih) { if (++pass == 4) { finished = 1; break; } iy = start[pass]; }
        if (!(iy & 7)) poll();
    }
    ix = 0;
}

void read_gif(void)
{
    u8 f, k, size, bits; u16 n, code, clear, next, old, c, avail, sp, i; u32 acc; i16 trans = -1;
    u16 FAR *pre; u8 FAR *suf, FAR *stack; u8 first;
    in_ptr += 6;
    sw = get16le(); sh = get16le(); f = GETC(); GETC(); GETC();
    memset(pal_, 0, sizeof pal_);
    if (f & 0x80) colors(2u << (f & 7));
    for (;;) {
        k = GETC();
        if (in_past || k == 0x3B) fail(E_DATA);
        if (k == 0x21) {
            k = GETC(); n = GETC();
            if (k == 0xF9 && n >= 4) { k = GETC(); get16le(); c = GETC(); if (k & 1) trans = c; n -= 4; }
            while (n && !in_past) { in_skip(n); n = GETC(); }
        } else if (k == 0x2C) break;
    }
    gx = get16le(); gy = get16le(); iw = get16le(); ih = get16le(); f = GETC();
    if (!iw || !ih) fail(E_DATA);
    if (!sw || !sh || gx >= sw || gy >= sh) { sw = iw; sh = ih; gx = gy = 0; }
    if (f & 0x80) colors(2u << (f & 7));
    if (trans >= 0) pal_[trans][0] = pal_[trans][1] = pal_[trans][2] = 255;
    lace = f & 0x40;
    size = GETC(); if (size < 1 || size > 11) fail(E_DATA);
    src_w = sw; src_h = sh;
    out_begin(sw, sh);
    if (iw > 65000u) fail(E_SIZE);
    row = getmem(iw + 1); rgb = getmem(sw * 3 + 3);
#ifdef WITH_ALPHA
    cover = getmem(sw + 1); clear_ = trans;
#endif
    pre = getmem(8192); suf = getmem(4096); stack = getmem(4097);
    ix = iy = 0; pass = 0; finished = 0; blk = 0;
    if (!lace) blank(gy);
    clear = 1u << size; avail = clear + 2; bits = size + 1; old = 0xFFFFu; first = 0;
    for (i = 0; i < clear; i++) suf[i] = (u8)i;
    acc = 0; k = 0; sp = 0;
    while (!finished) {
        while (k < bits) { acc |= (u32)gbyte() << k; k += 8; }
        if (blk == 0xFFFFu) break;
        code = (u16)acc & ((1u << bits) - 1); acc >>= bits; k -= bits;
        if (code == clear) { bits = size + 1; avail = clear + 2; old = 0xFFFFu; continue; }
        if (code == clear + 1) break;
        if (old == 0xFFFFu) { if (code > clear) break; first = (u8)code; old = code; stack[sp++] = first; }
        else {
            next = code;
            if (code > avail) break;
            if (code == avail) { stack[sp++] = first; code = old; }
            while (code > clear) { if (sp >= 4096) fail(E_DATA); stack[sp++] = suf[code]; code = pre[code]; }
            first = (u8)code; stack[sp++] = first;
            if (avail < 4096) {
                pre[avail] = old; suf[avail] = first; avail++;
                if (avail == (1u << bits) && bits < 12) bits++;
            }
            old = next;
        }
        while (sp && !finished) { row[ix++] = stack[--sp]; if (ix == iw) line_done(); }
        sp = 0;
    }
    if (!lace && out_rows < sh) blank(sh - out_rows);
    out_end();
}
