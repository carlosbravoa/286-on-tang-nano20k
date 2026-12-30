/* bmp.c - Windows and OS/2 bitmaps: 1, 4, 8, 16, 24, 32 bits, RLE4 and RLE8
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "image.h"

static u8 pal_[256][3];

static u8 NEAR part(u32 v, u32 mask)                 /* the bits under the mask, as 0-255 */
{
    u32 m = mask;
    if (!m) return 0;
    while (!(m & 1)) { m >>= 1; v >>= 1; }
    v &= m;
    while (m > 255) { m >>= 1; v >>= 1; }
    return (u8)((u16)v * 255u / (u16)m);
}

void read_bmp(void)
{
    u32 at, head, comp = 0, m[3], stride, v; i32 w, h; u16 bits, used = 0, i, x, y, n; u8 a, b, down = 0, k;
    u8 FAR *row, FAR *rgb, FAR *s, FAR *d;
    in_ptr += 10; at = get32le(); head = get32le();
    if (head == 12) { w = get16le(); h = get16le(); get16le(); bits = get16le(); }
    else if (head >= 40 && head < 1000) {
        w = (i32)get32le(); h = (i32)get32le(); get16le(); bits = get16le(); comp = get32le();
        in_skip(12); used = (u16)get32le(); get32le();
    } else { fail(E_FORMAT); return; }
    if (h < 0) { h = -h; down = 1; }
    if (w <= 0 || h <= 0) fail(E_DATA);
    if (w > 21000 || h > 65000L) fail(E_SIZE);
    m[0] = 0x7C00; m[1] = 0x3E0; m[2] = 0x1F;
    if (bits == 32) { m[0] = 0xFF0000L; m[1] = 0xFF00; m[2] = 0xFF; }
    if ((comp == 3 || comp == 6) && head >= 40) { for (i = 0; i < 3; i++) m[i] = get32le(); if (head > 52) in_skip(head - 52); comp = 3; }
    else if (head > 40) in_skip(head - 40);
    if (comp > 3 || (comp == 1 && bits != 8) || (comp == 2 && bits != 4)) fail(E_FORMAT);
    memset(pal_, 0, sizeof pal_);
    if (bits <= 8) {
        if (bits != 1 && bits != 4 && bits != 8) fail(E_FORMAT);
        n = 1u << bits; if (used && used < n) n = used;
        for (i = 0; i < n; i++) { pal_[i][2] = GETC(); pal_[i][1] = GETC(); pal_[i][0] = GETC(); if (head != 12) GETC(); }
    } else if (bits != 16 && bits != 24 && bits != 32) fail(E_FORMAT);
    in_seek(at);
    src_w = (u16)w; src_h = (u16)h; out_flip = !down;
    out_begin(src_w, src_h);
    stride = (((u32)w * bits + 31) >> 5) << 2;
    if (stride > 65000L) fail(E_SIZE);
    row = getmem((u16)stride); rgb = getmem(src_w * 3 + 3);
    for (y = 0; y < src_h; ) {
        n = 1;
        if (comp == 1 || comp == 2) {           /* a byte for each point, then */
            fmemset(row, 0, (u16)stride); k = 0;
            for (x = 0; ; ) {
                a = GETC(); b = GETC();
                if (in_past) { k = 1; break; }
                if (a) { for (i = 0; i < a; i++, x++) if (x < src_w) {
                             u8 q = comp == 1 ? b : i & 1 ? b & 15 : b >> 4;
                             if (bits == 8) row[x] = q; else row[x >> 1] |= x & 1 ? q : q << 4; } }
                else if (!b) break;
                else if (b == 1) { k = 1; break; }
                else if (b == 2) { x += GETC(); n = GETC(); if (n) { n++; k = 2; break; } n = 1; }
                else {
                    u8 q = 0;
                    for (i = 0; i < b; i++, x++) {
                        if (comp == 1 || !(i & 1)) q = GETC();
                        if (x < src_w) { u8 t = comp == 1 ? q : i & 1 ? q & 15 : q >> 4;
                            if (bits == 8) row[x] = t; else row[x >> 1] |= x & 1 ? t : t << 4; }
                    }
                    if ((comp == 1 ? b : (b + 1) >> 1) & 1) GETC();
                }
            }
            if (k == 1) n = src_h - y;
        } else for (i = 0; i < (u16)stride; ) {
            u16 have = (u16)(in_end - in_ptr);
            if (!have) { row[i++] = GETC(); continue; }
            if (have > (u16)stride - i) have = (u16)stride - i;
            fmemcpy(row + i, in_ptr, have); in_ptr += have; i += have;
        }
        if (in_past > 64 && comp != 1 && comp != 2) break;
        s = row; d = rgb;
        if (bits == 24) for (x = src_w; x; x--, d += 3, s += 3) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
        else if (bits == 8) for (x = src_w; x; x--, d += 3) { u8 *p = pal_[*s++]; d[0] = p[0]; d[1] = p[1]; d[2] = p[2]; }
        else if (bits < 8) for (x = src_w, k = 8; x; x--, d += 3) {
            u8 *p; k -= (u8)bits; p = pal_[(*s >> k) & ((1 << bits) - 1)]; if (!k) { k = 8; s++; }
            d[0] = p[0]; d[1] = p[1]; d[2] = p[2];
        } else if (bits == 32 && m[0] == 0xFF0000L && m[1] == 0xFF00 && m[2] == 0xFF)
            for (x = src_w; x; x--, d += 3, s += 4) { d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; }
        else for (x = src_w; x; x--, d += 3) {
            v = s[0] | (u16)s[1] << 8; s += 2;
            if (bits == 32) { v |= (u32)(s[0] | (u16)s[1] << 8) << 16; s += 2; }
            d[0] = part(v, m[0]); d[1] = part(v, m[1]); d[2] = part(v, m[2]);
        }
        for (; n && y < src_h; n--, y++) {      /* rows that were skipped have colour 0 */
            out_row(rgb);
            if (n > 1) for (x = 0, d = rgb; x < src_w; x++, d += 3) { d[0] = pal_[0][0]; d[1] = pal_[0][1]; d[2] = pal_[0][2]; }
        }
    }
    out_end();
}
