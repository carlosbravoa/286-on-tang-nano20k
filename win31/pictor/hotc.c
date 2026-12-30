/* hotc.c - what hot.asm does, in C: for the tests on Linux, which compare them (test/test16.py)
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"
#define X(a,b) mul[(u16)(a) << 8 | (b)]

void h_over(u8 *d, u8 *s, u16 n)
{
    for (; n; n--, d += 3, s += 4) { u8 a = 255 - s[3]; if (a == 255) continue; d[0] = X(a, d[0]) + s[0]; d[1] = X(a, d[1]) + s[1]; d[2] = X(a, d[2]) + s[2]; }
}
void h_over4(u8 *d, u8 *s, u16 n)
{
    u8 k; for (; n; n--, d += 4, s += 4) { u8 a = 255 - s[3]; if (a != 255) for (k = 0; k < 4; k++) d[k] = X(a, d[k]) + s[k]; }
}
void h_scale(u8 *d, u8 *s, u16 n, u16 by) { for (n *= 4; n; n--) *d++ = X(by, *s++); }
u16 h_most(u8 *m, u8 *t, u8 *a, u16 n) { u16 k = 0; for (; n; n--, m++, t++, a++) if (*t > *m) { *m = *a = *t; k++; } else *a = 0; return k; }
void h_paint(u8 *d, u8 *w, u8 *act, u16 n, const u8 *c)
{
    u8 k; for (; n; n--, d += 4, w += 4, act++) { u8 a = *act; if (!a) continue; for (k = 0; k < 3; k++) d[k] = X(255 - a, w[k]) + X(a, c[k]); d[3] = X(255 - a, w[3]) + a; }
}
void h_by(u8 *a, u8 *m, u16 n) { for (; n; n--, a++, m++) *a = X(*m, *a); }
void h_mix(u8 *o, u8 *a, u8 *b, u16 n, u16 f) { for (; n; n--, a++, b++) *o++ = X(255 - f, *a) + X(f, *b); }
void h_dither(u8 *s, u8 *o, u16 n, u8 *pg) { u16 i; for (i = 0; i < n; i++, s += 3) { u8 *t = dith + ((u16)pg[i & 7] << 8); o[i] = t[s[0]] + t[256 + s[1]] + t[512 + s[2]]; } }
void h_like(u8 *s, u8 *o, u16 n, const u8 *c, u16 tol)
{
    for (; n; n--, s += 3) { int a = abs(s[0] - c[0]), b = abs(s[1] - c[1]), d = abs(s[2] - c[2]); if (b > a) a = b; if (d > a) a = d; *o++ = a <= tol ? 255 : 255 - a; }
}
u16 h_run(u8 *p, u16 v, u16 n) { u16 k = 0; while (k < n && p[k] == v) k++; return k; }
u16 h_back(u8 *p, u16 v, u16 n) { u16 k = 0; while (k < n && p[-k] == v) k++; return k; }
void h_box(u8 *p, u16 n, u16 step, u16 r, u16 by)       /* beyond the ends it is as at the ends */
{
    static u8 q[128]; u16 i, sum; u8 a, b;
    for (i = 0; i < n; i++) q[i] = p[i * step];
    a = q[0]; b = q[n - 1]; sum = a * (r + 1); for (i = 0; i < r; i++) sum += i < n ? q[i] : b;
    for (i = 0; i < n; i++) { sum += i + r < n ? q[i + r] : b; sum -= i > r ? q[i - r - 1] : a; p[i * step] = (u8)(UMUL(sum + r, by) >> 16); }
}
