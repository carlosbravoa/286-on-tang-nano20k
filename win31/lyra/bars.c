/* bars.c - how loud each part of the sound is, from the bass to the treble
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A transform of 128 points of 16 bits.  It is done for two sounds at once, one in the real and the other in the
   imaginary part: the sound as it is, for the treble, and an average of every 8 samples, for the bass. */
#include "play.h"

static const i16 sine[97] = {
    0, 1608, 3212, 4808, 6393, 7962, 9512, 11039, 12539, 14010, 15446, 16846,
    18204, 19519, 20787, 22005, 23170, 24279, 25329, 26319, 27245, 28105, 28898, 29621,
    30273, 30852, 31356, 31785, 32137, 32412, 32609, 32728, 32767, 32728, 32609, 32412,
    32137, 31785, 31356, 30852, 30273, 29621, 28898, 28105, 27245, 26319, 25329, 24279,
    23170, 22005, 20787, 19519, 18204, 16846, 15446, 14010, 12539, 11039, 9512, 7962,
    6393, 4808, 3212, 1608, 0, -1608, -3212, -4808, -6393, -7962, -9512, -11039,
    -12539, -14010, -15446, -16846, -18204, -19519, -20787, -22005, -23170, -24279, -25329, -26319,
    -27245, -28105, -28898, -29621, -30273, -30852, -31356, -31785, -32137, -32412, -32609, -32728,
    -32767 };
static const i16 window[64] = {
    5, 44, 123, 241, 398, 593, 827, 1098, 1406, 1749, 2128, 2542,
    2989, 3468, 3978, 4518, 5086, 5682, 6304, 6950, 7618, 8308, 9017, 9744,
    10487, 11244, 12014, 12794, 13583, 14378, 15178, 15981, 16786, 17589, 18389, 19184,
    19973, 20753, 21523, 22280, 23023, 23750, 24459, 25149, 25817, 26463, 27085, 27681,
    28249, 28789, 29299, 29778, 30225, 30639, 31018, 31361, 31669, 31940, 32174, 32369,
    32526, 32644, 32723, 32762 };
static i16 re[128], im[128];

/* from which of the two, and from where to where; at 22050 Hz a step is 172 Hz of the first and 21.5 Hz of the second */
static const u8 band[BARS][3] = { { 1, 2, 3 }, { 1, 3, 4 }, { 1, 4, 6 }, { 1, 6, 9 }, { 1, 9, 13 }, { 1, 13, 19 }, { 1, 19, 28 }, { 1, 28, 40 },
    { 0, 5, 7 }, { 0, 7, 10 }, { 0, 10, 14 }, { 0, 14, 19 }, { 0, 19, 27 }, { 0, 27, 37 }, { 0, 37, 49 }, { 0, 49, 62 } };

static u16 size(i16 a, i16 b)                   /* of a complex number, more or less */
{
    u16 x = a < 0 ? -a : a, y = b < 0 ? -b : b; return x > y ? x + (y >> 1) : y + (x >> 1);
}

void bars_of(u8 FAR *s, u8 *out)                /* BAR_LEN samples; 0 to BAR_TOP for each bar */
{
    u16 i, j, k, half, step; i16 w; u8 b;
    for (i = 0; i < 128; i++) {
        for (j = 0, k = i, b = 0; b < 7; b++) { j = j << 1 | (k & 1); k >>= 1; }
        w = window[i < 64 ? i : 127 - i];
        re[j] = MULH((i16)(((i16)s[448 + i] - 128) << 7), w);
        k = 0; { u8 FAR *p = s + (i << 3); for (b = 0; b < 8; b++) k += *p++; }
        im[j] = MULH((i16)(((i16)k - 1024) << 4), w);
    }
    for (half = 1, step = 64; half < 128; half <<= 1, step >>= 1) for (k = 0; k < half; k++) {      /* halved each time, so that it fits */
        i16 c = sine[k * step + 32], d = -sine[k * step];
        for (i = k; i < 128; i += half << 1) {
            i16 *r = re + i, *m = im + i, x = r[half], y = m[half], tr = MULH(c, x) - MULH(d, y), ti = MULH(c, y) + MULH(d, x), a = r[0] >> 1, e = m[0] >> 1;
            r[0] = a + tr; m[0] = e + ti; r[half] = a - tr; m[half] = e - ti;
        }
    }
    for (b = 0; b < BARS; b++) {
        u16 most = 0, v; const u8 *q = band[b]; i16 h;
        for (i = q[1]; i < q[2]; i++) {
            i16 r1 = re[i], r2 = re[128 - i], m1 = im[i], m2 = im[128 - i];
            v = q[0] ? size((i16)(m1 + m2), (i16)(r2 - r1)) : size((i16)(r1 + r2), (i16)(m1 - m2));
            if (v > most) most = v;
        }
        for (h = 0; most > 3; most >>= 1) h += 2;               /* 3 dB each; the treble has less in all music */
        h += (most > 2) - 4 + (b >> 1); out[b] = (u8)(h < 0 ? 0 : h > BAR_TOP ? BAR_TOP : h);
    }
}
