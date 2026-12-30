/* wav.c - WAV: any rate, 8 to 32 bits, IMA ADPCM; read while it plays
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "play.h"

static u32 at, size, pos;                       /* the sound in the file, and how much of it has been read */
static u16 kind, chans, bits, block, per;       /* per: samples in a block of ADPCM */
static u32 step, phase, rate;                   /* samples of the file for one of ours, 16 bits after the point */
#define MONO 4096
static i16 FAR *mono; static u16 have, next;    /* samples that are ready */
static i16 last, rest;

static const i16 ima[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
    190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
    3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };

static void adpcm(u8 *b)                        /* a block: the channels take turns of four bytes */
{
    static const i8 turn[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
    u16 c, i, k, d, s; i16 ix; i32 v, x; i16 FAR *to; u8 *p;
    for (c = 0; c < chans; c++) {
        p = b + c * 4; v = (i16)LE16(p); ix = p[2] > 88 ? 88 : p[2]; to = mono; p = b + (chans + c) * 4;
#define PUT if (c) *to = (i16)((*to >> 1) + (v >> 1)); else *to = (i16)v; to++;
        PUT
        for (i = 1; i < per; i += 8, p += chans * 4)
            for (k = 0; k < 8; k++) {
                d = k & 1 ? p[k >> 1] >> 4 : p[k >> 1] & 15; s = (u16)ima[ix];
                x = s >> 3; if (d & 1) x += s >> 2; if (d & 2) x += s >> 1; if (d & 4) x += s;
                v = d & 8 ? v - x : v + x; if (v > 32767) v = 32767; if (v < -32768) v = -32768;
                ix += turn[d & 7]; if (ix < 0) ix = 0; if (ix > 88) ix = 88;
                PUT
            }
    }
}

static int more(void)
{
    u16 n, i, w, f; u8 *p = in_buf; i16 FAR *to = mono;
    next = have = 0;
    if (pos >= size) return 0;
    if (kind == 17) {
        n = in_read(at + pos, in_buf, block); if (n < block) return 0;
        adpcm(in_buf); pos += block; have = per; return 1;
    }
    w = bits >> 3; f = w * chans; n = IN_BUF / f; if (n > MONO) n = MONO;
    if ((u32)n * f > size - pos) n = (u16)((size - pos) / f);
    n = in_read(at + pos, in_buf, n * f) / f; if (!n) { pos = size; return 0; }
    pos += n * f;
    if (w == 1) { if (chans == 1) for (i = 0; i < n; i++) *to++ = (i16)((p[i] ^ 0x80) << 8); else for (i = 0; i < n; i++, p += f) *to++ = (i16)((p[0] + p[1] - 256) << 7); }
    else {
        p += w - 2;                             /* the two bytes that count most */
        if (chans == 1) for (i = 0; i < n; i++, p += f) *to++ = (i16)LE16(p);
        else for (i = 0; i < n; i++, p += f) *to++ = (i16)(((i16)LE16(p) >> 1) + ((i16)LE16(p + w) >> 1));
    }
    have = n; return 1;
}

static u16 wav_fill(u8 FAR *out, u16 n)
{
    u16 i, k; i32 v, sum;
    for (i = 0; i < n; i++) {
        phase += step; k = (u16)(phase >> 16); phase &= 0xFFFF;
        if (k) {                                /* the mean of the samples that have gone by */
            u16 j;
            for (sum = 0, j = 0; j < k; j++) { if (next == have && !more()) { if (!j) return i; break; } sum += mono[next++]; }
            last = (i16)(j == 1 ? sum : j == 2 ? sum >> 1 : sum / (i16)j);
        }
        v = (i32)last + rest; if (v > 32767) v = 32767;
        rest = (i16)(v & 255); out[i] = (u8)((v >> 8) + 128);
    }
    return n;
}

static void wav_seek(u32 ms)
{
    u32 s = ms / 1000 * rate + ms % 1000 * rate / 1000;         /* samples */
    pos = kind == 17 ? s / per * block : s * (chans * (bits >> 3));
    if (pos > size) pos = size;
    have = next = 0; phase = 0; rest = 0;
}

int wav_open(void)
{
    u8 *b = in_buf; u32 p = 12, n; u8 form = 0; char *w; u32 hz;
    at = 0;
    while (p + 8 <= in_size && !at) {
        in_read(p, b, 48); n = LE32(b + 4);
        if (!memcmp(b, "fmt ", 4)) {
            kind = LE16(b + 8); chans = LE16(b + 10); rate = LE32(b + 12); block = LE16(b + 20); bits = LE16(b + 22); per = LE16(b + 26); form = 1;
            if (kind == 0xFFFE) kind = LE16(b + 32);
        } else if (!memcmp(b, "data", 4)) { at = p + 8; size = n; }
        p += 8 + n + (n & 1); if (n > in_size) break;
    }
    if (!form || !at || !chans || chans > 2 || rate < 1000 || rate > 100000ul) return E_FORMAT;
    if (size > in_size - at) size = in_size - at;
    if (kind == 1) { if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return E_FORMAT; }
    else if (kind == 17) { if (bits != 4 || block > IN_BUF || block <= 4 * chans || per > MONO || per != (block - 4 * chans) * 2 / chans + 1) return E_FORMAT; }
    else return E_FORMAT;
    if (!(mono = (i16 FAR *)getmem(MONO * 2L))) return E_MEMORY;
    song.rate = rate > (u32)want_rate + 900 ? want_rate : rate < 8000 ? 11025 : (u16)rate;     /* the card goes a little above 22050 */
    step = (rate << 13) / song.rate << 3 | ((rate << 13) % song.rate << 3) / song.rate; song.kind = K_WAVE;
    song.ms = kind == 17 ? size / block * per / (rate / 100) * 10 : size / (chans * (bits >> 3)) / rate * 1000 + size / (chans * (bits >> 3)) % rate * 1000 / rate;
    w = song.what; strcpy(w, kind == 17 ? "WAV, ADPCM, " : bits == 8 ? "WAV, 8 bits, " : bits == 16 ? "WAV, 16 bits, " : bits == 24 ? "WAV, 24 bits, " : "WAV, 32 bits, ");
    w += strlen(w); hz = rate; { char t[8]; u8 i = 0; do t[i++] = (char)('0' + hz % 10); while ((hz /= 10) != 0); while (i) *w++ = t[--i]; }
    strcpy(w, chans == 2 ? " Hz stereo" : " Hz mono");
    pcm_fill = wav_fill; pcm_seek = wav_seek; wav_seek(0); last = 0;
    return OK;
}
