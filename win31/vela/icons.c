/* icons.c - the small icons: made from those of 32 x 32 points by averaging, kept in one bitmap
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   One bitmap for all of them, and one for their masks: the memory of GDI for objects is 64 KB for all programs. */
#ifdef FILES
#include "files/files.h"
#include "fileart.h"
#else
#include "vela.h"
#include "art.h"
#endif
#include <stdlib.h>
#define CLEAR 16

static HBITMAP strip, masks; static HDC mem, mono; static HBITMAP old1, old2, one, one_mask;
static u8 big[1024];                            /* 0-15 as in a DIB, or CLEAR */
static u8 dib[512], other[512];
static struct { BITMAPINFOHEADER h; RGBQUAD c[16]; } bmi;
static u8 level[3][17];                         /* red, green, blue of each colour in 8 steps */

static void header(int side, int bits) { memset(&bmi.h, 0, sizeof bmi.h); bmi.h.biSize = sizeof bmi.h; bmi.h.biWidth = bmi.h.biHeight = side; bmi.h.biPlanes = 1; bmi.h.biBitCount = bits; }
static void colours(void) { int i; for (i = 0; i < 16; i++) { bmi.c[i].rgbRed = pal[i][0]; bmi.c[i].rgbGreen = pal[i][1]; bmi.c[i].rgbBlue = pal[i][2]; bmi.c[i].rgbReserved = 0; } }

static void put(HDC to, HBITMAP by, int slot)   /* SetDIBitsToDevice does not work in memory with the driver of the board */
{
    HDC dc = CreateCompatibleDC(to); HBITMAP old;
    SetDIBits(dc, by, 0, 16, dib, (BITMAPINFO *)&bmi, DIB_RGB_COLORS);
    old = SelectObject(dc, by); BitBlt(to, 0, slot * 16, 16, 16, dc, 0, 0, SRCCOPY); SelectObject(dc, old); DeleteDC(dc);
}

static void store(int slot, u8 *p)              /* 16 x 16 */
{
    int x, y;
    memset(dib, 0, 128);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { u8 v = p[y * 16 + x]; if (v != CLEAR) dib[(15 - y) * 8 + (x >> 1)] |= x & 1 ? v : v << 4; }
    header(16, 4); colours();
    put(mem, one, slot);
    memset(dib, 0, 64);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) if (p[y * 16 + x] == CLEAR) dib[(15 - y) * 4 + (x >> 3)] |= 0x80 >> (x & 7);
    header(16, 1); memset(bmi.c, 0, 4); memset(bmi.c + 1, 255, 4);
    put(mono, one_mask, slot);
}

static void shrink(int slot)
{
    static u8 out[256]; u8 *s = big, *d = out; int x, y;
    for (y = 16; y; y--, s += 32) for (x = 16; x; x--, s += 2) {
        u8 a = s[0], b = s[1], c = s[32], e = s[33]; int n;
        if (a == b && a == c && a == e) { *d++ = a; continue; }
        n = (a != CLEAR) + (b != CLEAR) + (c != CLEAR) + (e != CLEAR);
        if (n < 2) { *d++ = CLEAR; continue; }
        *d++ = nearest[(level[0][a] + level[0][b] + level[0][c] + level[0][e]) / n << 6 | (level[1][a] + level[1][b] + level[1][c] + level[1][e]) / n << 3
                     | (level[2][a] + level[2][b] + level[2][c] + level[2][e]) / n];
    }
    store(slot, out);
}

/* The icon is drawn on white and on black: where both are the same, it covers. */
void icon_from_handle(int slot, HICON icon)
{
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen); HBITMAP b = CreateCompatibleBitmap(screen, 32, 32), old;
    int i, k, x, y, ok = 0; u8 map[16];
    ReleaseDC(NULL, screen);
    if (dc && b) {
        old = SelectObject(dc, b); PatBlt(dc, 0, 0, 32, 32, WHITENESS); DrawIcon(dc, 0, 0, icon); SelectObject(dc, old);
        header(32, 4); ok = GetDIBits(dc, b, 0, 32, dib, (BITMAPINFO *)&bmi, DIB_RGB_COLORS);
        old = SelectObject(dc, b); PatBlt(dc, 0, 0, 32, 32, BLACKNESS); DrawIcon(dc, 0, 0, icon); SelectObject(dc, old);
        header(32, 4); if (ok) ok = GetDIBits(dc, b, 0, 32, other, (BITMAPINFO *)&bmi, DIB_RGB_COLORS);
    }
    if (dc) DeleteDC(dc);
    if (b) DeleteObject(b);
    if (!ok) { icon_from_group(slot, 0, 0, 0, 0); return; }
    for (i = 0; i < 16; i++) {                  /* its colours are perhaps in another order */
        u16 best = 65535u;
        for (k = 0; k < 16; k++) {
            u16 d = abs((int)pal[k][0] - bmi.c[i].rgbRed) + abs((int)pal[k][1] - bmi.c[i].rgbGreen) + abs((int)pal[k][2] - bmi.c[i].rgbBlue);
            if (d < best) { best = d; map[i] = k; }
        }
    }
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
        u8 v = dib[(31 - y) * 16 + (x >> 1)], w = other[(31 - y) * 16 + (x >> 1)];
        if (!(x & 1)) { v >>= 4; w >>= 4; }
        v &= 15; w &= 15; big[y * 32 + x] = v == w ? map[v] : CLEAR;
    }
    shrink(slot);
}

/* As Program Manager keeps them: a mask of one bit, and the bits as the display driver had them. */
void icon_from_group(int slot, u8 FAR *hidden, u8 FAR *colour, int planes, int bits)
{
    int x, y;
    if (!(planes == 4 && bits == 1) && !(planes == 1 && (bits == 1 || bits == 8))) { store(slot, (u8 *)art[ART_WINDOW - SLOT_ART]); return; }
    for (y = 0; y < 32; y++) for (x = 0; x < 32; x++) {
        u8 m = 0x80 >> (x & 7), v; u16 at = x >> 3;
        if (hidden[y * 4 + at] & m) { big[y * 32 + x] = CLEAR; continue; }
        if (bits == 8) { v = colour[y * 32 + x]; v = v < 8 ? v : v == 8 ? 7 : v == 9 ? 14 : v == 246 ? 15 : v < 249 ? 8 : v - 240; }
        else if (planes == 1) v = colour[y * 4 + at] & m ? 15 : 0;
        else { u8 FAR *c = colour + y * 16 + at; v = (c[8] & m ? 1 : 0) | (c[4] & m ? 2 : 0) | (c[0] & m ? 4 : 0) | (c[12] & m ? 8 : 0); }
        big[y * 32 + x] = v;
    }
    shrink(slot);
}

void icon_draw(HDC dc, int slot, int x, int y)
{
    COLORREF t = SetTextColor(dc, 0), b = SetBkColor(dc, 0xFFFFFFL);
    BitBlt(dc, x, y, 16, 16, mono, 0, slot * 16, SRCAND); BitBlt(dc, x, y, 16, 16, mem, 0, slot * 16, SRCPAINT);
    SetTextColor(dc, t); SetBkColor(dc, b);
}

void icon_grey(HDC dc, int slot, int x, int y)          /* what cannot be done now: only its shape, on light grey */
{
    COLORREF t = SetTextColor(dc, RGB(128, 128, 128)), b = SetBkColor(dc, RGB(192, 192, 192));
    BitBlt(dc, x, y, 16, 16, mono, 0, slot * 16, SRCCOPY); SetTextColor(dc, t); SetBkColor(dc, b);
}

BOOL icons_open(void)
{
    HDC screen = GetDC(NULL); int i, k;
    mem = CreateCompatibleDC(screen); mono = CreateCompatibleDC(screen);
    strip = CreateCompatibleBitmap(screen, 16, 16 * NSLOT); masks = CreateBitmap(16, 16 * NSLOT, 1, 1, NULL);
    one = CreateCompatibleBitmap(screen, 16, 16); one_mask = CreateBitmap(16, 16, 1, 1, NULL);
    ReleaseDC(NULL, screen);
    if (!mem || !mono || !strip || !masks || !one || !one_mask) return FALSE;
    old1 = SelectObject(mem, strip); old2 = SelectObject(mono, masks);
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) level[k][i] = pal[i][k] >> 5;
    for (i = 0; i < sizeof art / sizeof art[0]; i++) store(SLOT_ART + i, (u8 *)art[i]);
    return TRUE;
}
void icons_close(void)
{
    if (old1) SelectObject(mem, old1);
    if (old2) SelectObject(mono, old2);
    if (mem) DeleteDC(mem);
    if (mono) DeleteDC(mono);
    if (strip) DeleteObject(strip);
    if (masks) DeleteObject(masks);
    if (one) DeleteObject(one);
    if (one_mask) DeleteObject(one_mask);
}
