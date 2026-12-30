/* save.c - writes PNG, BMP, and OpenRaster with all the layers
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "image.h"
#include "paint.h"
#include "file.h"

/* ---- bytes to the file ---- */
#define OUT 2048
#define obuf in_buf                             /* near memory is scarce: nothing is read meanwhile */
static u16 on; static u32 opos, ocrc; static u32 FAR *crc_table;
#define HASH 4096
#define PUT 9                           /* in longer repetitions not each place is put into the table */
#ifdef HOST
u32 h_crc(u32 c, u8 *p, u16 n, u32 *t) { while (n--) c = t[(u8)c ^ *p++] ^ c >> 8; return c; }
void h_adler(u16 *a, u8 *p, u16 n) { u32 x = a[0], y = a[1]; while (n--) { x = (x + *p++) % 65521u; y = (y + x) % 65521u; } a[0] = x; a[1] = y; }
#define KEY(i) ((u16)((b[i] ^ (u16)b[(u16)((i) + 1)] << 4 ^ (u16)b[(u16)((i) + 2)] << 7) + b[i]) & (HASH - 1))
u16 h_find(u8 *b, u16 *head, u16 *prev, u16 at, u16 lim, u16 back, u16 *from)
{
    u16 h = KEY(at), c = head[h], best = 0, d, q, n, tries; prev[at & 0x7FFF] = c; head[h] = at;
    for (tries = 6; tries; tries--) {
        d = at - c; if (!d || d > back) break;
        if (b[(u16)(c + best)] == b[(u16)(at + best)]) { for (n = 0; n < lim && b[(u16)(c + n)] == b[(u16)(at + n)]; n++) ; if (n > best) { best = n; *from = d; if (n >= 64 || n == lim) break; } }
        q = prev[c & 0x7FFF]; if ((u16)(at - q) <= d) break; c = q;
    }
    return best;
}
void h_put(u8 *b, u16 *head, u16 *prev, u16 at, u16 n) { u16 h; for (; n; n--, at++) { h = KEY(at); prev[at & 0x7FFF] = head[h]; head[h] = at; } }
void h_sub(u8 *o, u8 *c, u16 n, u16 bpp) { for (; n; n--, c++) *o++ = c[0] - c[-(int)bpp]; }
void h_up(u8 *o, u8 *c, u8 *u, u16 n) { for (; n; n--) *o++ = *c++ - *u++; }
#else
u32  __far __cdecl h_crc(u32 c, u8 *p, u16 n, u32 FAR *t);
void __far __cdecl h_adler(u16 *a, u8 FAR *p, u16 n);
/* the last 64 KB of the file go around in b.  head and prev say where the same three bytes were before */
u16  __far __cdecl h_find(u8 FAR *b, u16 FAR *head, u16 FAR *prev, u16 at, u16 lim, u16 back, u16 *from);  /* the longest repetition of some; and at is put there too */
void __far __cdecl h_put(u8 FAR *b, u16 FAR *head, u16 FAR *prev, u16 at, u16 n);
void __far __cdecl h_sub(u8 FAR *o, u8 FAR *c, u16 n, u16 bpp);         /* less what is to the left */
void __far __cdecl h_up(u8 FAR *o, u8 FAR *c, u8 FAR *u, u16 n);        /* less what is above */
#endif
static void flush(void) { if (on) { ocrc = h_crc(ocrc, obuf, on, crc_table); if (file_write(obuf, on) != on) fail(E_OPEN); opos += on; on = 0; } }
static void put(const void *p, u16 n)
{
    const u8 *s = (const u8 *)p; u16 k;
    for (; n; n -= k, s += k) { k = MIN(n, OUT - on); memcpy(obuf + on, s, k); on += k; if (on == OUT) flush(); }
}
static u8 *le(u8 *p, u32 v, u8 n) { while (n--) { *p++ = (u8)v; v >>= 8; } return p; }
static u8 *be(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; return p + 4; }
static void crc_begin(void) { u16 i, k; u32 c; crc_table = (u32 FAR *)getmem(1024); for (i = 0; i < 256; i++) { for (c = i, k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320ul ^ c >> 1 : c >> 1; crc_table[i] = c; } }

/* ---- the chunks of a PNG file ---- */
#define PIECE 4000
#define chunk_ (in_buf + OUT)                   /* 12 bytes more than PIECE; the data begins at 8 */
static u16 cn;
static void chunk(const char *name) { be(chunk_, cn); memcpy(chunk_ + 4, name, 4); be(chunk_ + 8 + cn, ~h_crc(0xFFFFFFFFul, chunk_ + 4, cn + 4, crc_table)); put(chunk_, cn + 12); cn = 0; }
static void zbyte(u8 v) { chunk_[8 + cn++] = v; if (cn == PIECE) chunk("IDAT"); }

/* ---- deflate: the last 32 KB in 64 KB that go around, which 16 bits do by themselves ---- */
#define SYMS 12000
#define HOLD 32000u                             /* how far back */
static u8 FAR *zb_; static u16 FAR *head, FAR *prev_, FAR *sl, FAR *sd; static u16 at, end_, syms; static u32 seen; static u16 adler[2];
static u16 bits; static u8 nbits, miss, skip;
/* near memory is scarce: these are in line, which nobody else needs while a file is written */
typedef struct { u16 lf[286], df[30], lc[286], dc[30], sym[286], w[286]; u8 ll[286 + 30], dl[30], len_code[256], seq[320], ext[320]; } Tables;
#define T_ ((Tables *)(void *)line)
#define lf (T_->lf)
#define df (T_->df)
#define ll (T_->ll)
#define dl (T_->dl)
#define lc (T_->lc)
#define dc (T_->dc)
#define len_code (T_->len_code)                 /* of length - 3 */

static void zbits_(u16 v, u8 n)
{
    static const u8 by[8] = { 1, 2, 4, 8, 16, 32, 64, 128 }; u32 p = UMUL(v, by[nbits]); u16 lo = (u16)p | bits, hi = (u16)(p >> 16);
    for (n += nbits; n >= 8; n -= 8) { zbyte((u8)lo); lo = lo >> 8 | hi << 8; hi >>= 8; }
    bits = lo; nbits = n;
}
static u8 dist_code(u16 d) { u8 k = 0; u16 v = d - 1; if (d <= 4) return (u8)v; while (v >= 4) { v >>= 1; k++; } return (u8)(2 * k + v); }     /* two highest bits, and how many follow */

static void lengths(u16 *freq, u16 n, u8 *len, u8 most) /* the best code with at most so many bits */
{
    u16 *sym = T_->sym, *w = T_->w; i16 i, j, g; u16 m = 0, count[33], root, leaf, next, avail, used, depth; u32 total;
    memset(len, 0, n);
    for (i = 0; i < (i16)n; i++) if (freq[i]) { sym[m] = i; w[m++] = freq[i]; }
    if (m < 2) { for (i = 0; m < 2 && i < 2; i++) if (!freq[i]) { sym[m] = i; w[m++] = 1; } len[sym[0]] = len[sym[1]] = 1; return; }       /* a code of one is not one */
    for (g = m / 2; g; g /= 2) for (i = g; i < (i16)m; i++) { u16 a = w[i], b = sym[i]; for (j = i - g; j >= 0 && w[j] > a; j -= g) { w[j + g] = w[j]; sym[j + g] = sym[j]; } w[j + g] = a; sym[j + g] = b; }
    w[0] += w[1]; root = 0; leaf = 2;           /* Moffat and Katajainen: in place */
    for (next = 1; next < m - 1; next++) {
        if (leaf >= m || w[root] < w[leaf]) { w[next] = w[root]; w[root++] = next; } else w[next] = w[leaf++];
        if (leaf >= m || (root < next && w[root] < w[leaf])) { w[next] += w[root]; w[root++] = next; } else w[next] += w[leaf++];
    }
    w[m - 2] = 0; for (i = (i16)m - 3; i >= 0; i--) w[i] = w[w[i]] + 1;
    memset(count, 0, sizeof count); avail = 1; used = depth = 0; i = (i16)m - 2; 
    while (avail) { while (i >= 0 && w[i] == depth) { used++; i--; } count[depth < 32 ? depth : 32] += avail - used; avail = 2 * used; depth++; used = 0; }
    for (i = most + 1; i <= 32; i++) { count[most] += count[i]; count[i] = 0; }
    for (total = 0, i = most; i; i--) total += (u32)count[i] << (most - i);
    while (total > 1ul << most) { count[most]--; for (i = most - 1; i; i--) if (count[i]) { count[i]--; count[i + 1] += 2; break; } total--; }
    for (i = 1, j = m; i <= most; i++) for (g = count[i]; g; g--) len[sym[--j]] = (u8)i;
}
static void codes(u8 *len, u16 n, u16 *code)
{
    u16 count[16], next[16], i, c, v; u8 k;
    memset(count, 0, sizeof count); for (i = 0; i < n; i++) count[len[i]]++; count[0] = 0;
    for (c = 0, i = 1; i < 16; i++) { c = (c + count[i - 1]) << 1; next[i] = c; }
    for (i = 0; i < n; i++) if (len[i]) { c = next[len[i]]++; for (v = 0, k = len[i]; k; k--) { v = v << 1 | (c & 1); c >>= 1; } code[i] = v; }
}
static void block(u8 last)
{
    static const u8 order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
    u8 *seq = T_->seq, *ext = T_->ext; static u8 cl[19]; static u16 cf[19], cc[19]; u16 nl, nd, i, j, n, k, v, d; u8 c;
    lf[256] = 1; lengths(lf, 286, ll, 15); lengths(df, 30, dl, 15); codes(ll, 286, lc); codes(dl, 30, dc);
    for (nl = 286; nl > 257 && !ll[nl - 1]; nl--) ; for (nd = 30; nd > 1 && !dl[nd - 1]; nd--) ;
    memcpy(ll + nl, dl, nd); memset(cf, 0, sizeof cf);
    for (n = 0, i = 0; i < nl + nd; i += j) {   /* the lengths, with repetitions */
        v = ll[i]; for (j = 1; i + j < nl + nd && ll[i + j] == v; j++) ;
        if (!v && j >= 3) { if (j > 138) j = 138; seq[n] = j < 11 ? 17 : 18; ext[n] = (u8)(j - (j < 11 ? 3 : 11)); }
        else if (v && j >= 4) { if (j > 7) j = 7; seq[n] = (u8)v; cf[v]++; n++; seq[n] = 16; ext[n] = (u8)(j - 4); }
        else { j = 1; seq[n] = (u8)v; }
        cf[seq[n]]++; n++;
    }
    lengths(cf, 19, cl, 7); codes(cl, 19, cc); for (k = 19; k > 4 && !cl[order[k - 1]]; k--) ;
    zbits_(last, 1); zbits_(2, 2); zbits_(nl - 257, 5); zbits_(nd - 1, 5); zbits_(k - 4, 4); for (i = 0; i < k; i++) zbits_(cl[order[i]], 3);
    for (i = 0; i < n; i++) { c = seq[i]; zbits_(cc[c], cl[c]); if (c > 15) zbits_(ext[i], c == 16 ? 2 : c == 17 ? 3 : 7); }
    for (i = 0; i < syms; i++) {
        v = sl[i]; if (!(d = sd[i])) { zbits_(lc[v], ll[v]); continue; }
        c = len_code[v - 3]; zbits_(lc[257 + c], ll[257 + c]); if (lext[c]) zbits_(v - lbase[c], lext[c]);
        c = dist_code(d); zbits_(dc[c], dl[c]); if (c > 3) { d -= dbase[c]; k = (c >> 1) - 1; if (k > 8) { zbits_(d & 255, 8); d >>= 8; k -= 8; } zbits_(d, (u8)k); }
    }
    zbits_(lc[256], ll[256]); syms = 0; memset(lf, 0, sizeof lf); memset(df, 0, sizeof df);
}
static void z_begin(void)
{
    u16 i, k;
    zb_ = getmem(65535u); head = (u16 FAR *)getmem(HASH * 2); prev_ = (u16 FAR *)getmem(65535u); sl = (u16 FAR *)getmem(SYMS * 2); sd = (u16 FAR *)getmem(SYMS * 2);
    fmemset(head, 0, HASH * 2); at = end_ = syms = 0; seen = 0; adler[0] = 1; adler[1] = 0; memset(lf, 0, sizeof lf); memset(df, 0, sizeof df); bits = 0; nbits = miss = skip = 0;
    for (i = 0; i < 29; i++) for (k = lbase[i]; k < (i == 28 ? 259 : lbase[i + 1]); k++) len_code[k - 3] = (u8)i; len_code[255] = 28;
    zbyte(0x78); zbyte(0x9C);
}
static void z_run(u8 finish)
{
    u16 left, k, best, from, n;
    while ((left = end_ - at) != 0 && (finish || left > 300)) {
        best = from = 0;
        if (skip) skip--;
        else if (left >= 3) {
            best = h_find(zb_, head, prev_, at, MIN(258, left), seen < HOLD ? (u16)seen : HOLD, &from);
            if (best > 3 || (best == 3 && from < 4096)) miss = 0; else { best = 0; if (miss < 255) miss++; skip = miss >> 5; }    /* where nothing repeats itself it looks less often */
        }
        if (best) { sl[syms] = best; sd[syms++] = from; lf[257 + len_code[best - 3]]++; df[dist_code(from)]++; k = best; if (k < PUT && left > 3) { n = MIN(k - 1, left - 3); h_put(zb_, head, prev_, at + 1, n); } }
        else { k = 1; sl[syms] = zb_[at]; sd[syms++] = 0; lf[zb_[at]]++; }
        seen += k; at += k;
        if (syms == SYMS) block(0);
    }
}
static void z_feed(u8 FAR *p, u16 n)
{
    u16 k; h_adler(adler, p, n);
    while (n) { k = 65535u - end_; if (k < n) k++; k = MIN(k, n); fmemcpy(zb_ + end_, p, k); end_ += k; p += k; n -= k; }
    z_run(0);
}
static void z_end(void) { u8 b[4]; z_run(1); block(1); if (nbits) zbits_(0, 8 - nbits); be(b, (u32)adler[1] << 16 | adler[0]); zbyte(b[0]); zbyte(b[1]); zbyte(b[2]); zbyte(b[3]); if (cn) chunk("IDAT"); }

/* ---- PNG ---- */
enum { FLAT, LAYER, PAPER, SMALL };
static u8 from; static u8 fslot, step_; static u16 fx, fy; static u8 FAR *now_, FAR *old_, FAR *flt; static u16 done_, whole;  /* rows, for who is waiting */

static void fetch(u16 y, u16 w, u8 bpp, u8 FAR *o)      /* a row, with the colours not multiplied */
{
    u16 x, n, i, sx; u8 a, *p; Tile t;
    for (x = 0; x < w; x += n) {
        n = MIN(TS, w - x);
        switch (from) {
        case PAPER: for (i = 0, p = four; i < n; i++, p += 4) { p[0] = doc.rgb[0]; p[1] = doc.rgb[1]; p[2] = doc.rgb[2]; p[3] = 255; } break;
        case SMALL: { static u8 keep[TS * 4]; u16 b = 0, have = 0; for (i = 0; i < n; i++) { sx = (x + i) * step_; if (!have || sx - b >= have) { b = sx; have = TS - (sx & 63); if (have > doc.w - sx) have = doc.w - sx; flat_row(y * step_, sx, have); } memcpy(keep + i * 4, four + (sx - b) * 4, 4); } memcpy(four, keep, n * 4); break; }
        case FLAT: flat_row(y, x, n); break;
        default: t = grid[fslot][T_AT(fx + x, fy + y)]; if (t) fmemcpy(four, t + (((fy + y) & 63) << 8 | ((fx + x) & 63) << 2), n * 4); else memset(four, 0, n * 4);
        }
        for (i = 0, p = four; i < n; i++, p += 4, o += bpp) {
            a = p[3]; if (a == 255) { o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; } else if (a) { o[0] = (u8)((p[0] * 255u + a / 2) / a); o[1] = (u8)((p[1] * 255u + a / 2) / a); o[2] = (u8)((p[2] * 255u + a / 2) / a); } else o[0] = o[1] = o[2] = 0;
            if (bpp == 4) o[3] = a;
        }
    }
}
static u16 size8(u8 v) { return v < 128 ? v : 256 - v; }

static void png(u16 w, u16 h, u8 bpp)
{
    static const u8 sign[8] = { 137, 80, 78, 71, 13, 10, 26, 10 }; u16 y, i, n = w * bpp; u8 k; u16 s1, s2; u8 FAR *c, FAR *u;
    put(sign, 8); be(chunk_ + 8, w); be(chunk_ + 12, h); chunk_[16] = 8; chunk_[17] = bpp == 3 ? 2 : 6; chunk_[18] = chunk_[19] = chunk_[20] = 0; cn = 13; chunk("IHDR");
    { u8 nh = held_now(); z_begin(); now_ = getmem(n + 8); old_ = getmem(n + 8); flt = getmem(n + 1); fmemset(now_, 0, n + 8); fmemset(old_, 0, n + 8);
    for (y = 0; y < h; y++) {
        if (!(done_++ & 7) && working(done_, whole)) fail(E_STOP);
        fetch(y, w, bpp, now_ + 4); c = now_ + 4; u = old_ + 4;                 /* what is to the left of the first is 0 */
        c -= bpp; u -= bpp; for (k = 0; k < bpp; k++) c[k] = u[k] = 0; c += bpp; u += bpp;
        s1 = s2 = 0; for (i = (y & 3) * bpp + (y & 1); i < n; i += bpp * 11 + 1) { u8 v = c[i]; s1 += size8(v - c[(i16)(i - bpp)]); s2 += size8(v - u[i]); }        /* which of the two seems to leave less */
        if (!s1 || s1 < s2) { flt[0] = 1; h_sub(flt + 1, c, n, bpp); } else { flt[0] = 2; h_up(flt + 1, c, u, n); }
        z_feed(flt, n + 1); c = now_; now_ = old_; old_ = c;
    }
    z_end(); chunk("IEND"); give_to(nh); }
}
static u8 see_through(void) { u16 x, y, n, i; if (doc.paper) return 0; for (y = 0; y < doc.h; y++) for (x = 0; x < doc.w; x += n) { n = MIN(TS, doc.w - x); flat_row(y, x, n); for (i = 0; i < n; i++) if (four[i * 4 + 3] != 255) return 1; } return 0; }

/* ---- BMP: 24 bits, over white ---- */
static void bmp(void)
{
    u8 b[54], *p; u16 st = (doc.w * 3 + 3) & ~3, y, x, n, i; memset(b, 0, sizeof b); b[0] = 'B'; b[1] = 'M'; le(b + 2, 54 + (u32)st * doc.h, 4); b[10] = 54; b[14] = 40; le(b + 18, doc.w, 4); le(b + 22, doc.h, 4); b[26] = 1; b[28] = 24; le(b + 34, (u32)st * doc.h, 4); put(b, 54);
    for (y = doc.h; y--; ) {
        if (!(y & 7) && working(doc.h - y, doc.h)) fail(E_STOP);
        for (x = 0; x < doc.w; x += n) { n = MIN(TS, doc.w - x); flat_row(y, x, n); for (i = 0, p = four; i < n; i++, p += 4) { u8 a = 255 - p[3], q[3]; q[0] = p[2] + a; q[1] = p[1] + a; q[2] = p[0] + a; put(q, 3); } }
        put("\0\0\0", st - doc.w * 3);
    }
}

/* ---- OpenRaster: a ZIP file whose members are not packed (the pictures are) ---- */
typedef struct { char name[32]; u32 at, size, crc; } Entry;
static Entry entry[LAYERS + 6]; static u8 entries;
static void header(Entry *e, u8 central)
{
    static u8 b[46]; u8 *p = b; u16 n = (u16)strlen(e->name);
    p = le(p, central ? 0x02014B50ul : 0x04034B50ul, 4); if (central) p = le(p, 20, 2);
    p = le(p, 10, 2); p = le(p, 0, 4); p = le(p, 0, 2); p = le(p, 33, 2); p = le(p, e->crc, 4); p = le(p, e->size, 4); p = le(p, e->size, 4); p = le(p, n, 2); p = le(p, 0, 2);
    if (central) { p = le(p, 0, 2); p = le(p, 0, 2); p = le(p, 0, 2); p = le(p, 0, 4); p = le(p, e->at, 4); }
    put(b, (u16)(p - b)); put(e->name, n);
}
static Entry *member(const char *name) { Entry *e = entry + entries++; strcpy(e->name, name); e->at = opos + on; e->size = e->crc = 0; header(e, 0); flush(); ocrc = 0xFFFFFFFFul; return e; }
static void member_end(Entry *e)
{
    static u8 b[12]; u8 *p; u32 end;
    flush(); end = opos; e->crc = ~ocrc; e->size = end - e->at - 30 - strlen(e->name); p = le(b, e->crc, 4); p = le(p, e->size, 4); le(p, e->size, 4);
    file_seek(e->at + 14); if (file_write(b, 12) != 12) fail(E_OPEN); file_seek(end);
}
static void text(const char *s) { put(s, (u16)strlen(s)); }
static void name_of(const char *s)              /* for XML, in UTF-8 */
{
    for (; *s; s++) { u8 c = (u8)*s, b[2]; if (c == '&') text("&amp;"); else if (c == '<') text("&lt;"); else if (c == '>') text("&gt;"); else if (c == '"') text("&quot;"); else if (c < 32) text(" "); else if (c < 128) put(s, 1); else { b[0] = 0xC0 | c >> 6; b[1] = 0x80 | (c & 63); put(b, 2); } }
}
static char *num(u32 v) { static char b[12]; char *p = b + 11; *p = 0; do { *--p = (char)('0' + v % 10); v /= 10; } while (v); return p; }
static void hex2(u8 v) { static const char d[] = "0123456789abcdef"; char b[2]; b[0] = d[v >> 4]; b[1] = d[v & 15]; put(b, 2); }

static void ora(void)
{
    static u16 box[LAYERS][4]; static char name[32]; Entry *e; u16 t, x, y; u8 i, s; u8 b[22], *p; u32 at_, size_; Props *q; static const char *mode[MODES] = { "svg:src-over", "svg:multiply", "svg:screen" };
    entries = 0; whole = doc.h + (doc.paper ? doc.h : 0) + 256;
    for (i = 0; i < doc.n; i++) {               /* only the part of each layer where there is something */
        u16 x0 = 65535u, y0 = 65535u, x1 = 0, y1 = 0; s = doc.order[i];
        for (t = 0; t < NT; t++) if (grid[s][t]) { x = t % TCOLS * TS; y = t / TCOLS * TS; x0 = MIN(x0, x); y0 = MIN(y0, y); x1 = MAX(x1, x + TS); y1 = MAX(y1, y + TS); }
        if (!x1) { x0 = y0 = 0; x1 = y1 = 1; } x1 = MIN(x1, doc.w); y1 = MIN(y1, doc.h); box[i][0] = x0; box[i][1] = y0; box[i][2] = x1 - x0; box[i][3] = y1 - y0; whole += y1 - y0;
    }
    e = member("mimetype"); text("image/openraster"); member_end(e);
    e = member("stack.xml"); text("<?xml version='1.0' encoding='UTF-8'?>\n<image version=\"0.0.3\" w=\""); text(num(doc.w)); text("\" h=\""); text(num(doc.h)); text("\"");
#define PAPER_IS() { text(" pictor:paper=\"#"); hex2(doc.rgb[0]); hex2(doc.rgb[1]); hex2(doc.rgb[2]); text("\""); }
    text(" xmlns:pictor=\"https://github.com/carlosbravoa/286-on-tang-nano20k\""); if (doc.paper) PAPER_IS() text(">\n <stack>\n");
    for (i = doc.n; i--; ) {
        q = doc.p + doc.order[i]; text("  <layer name=\""); name_of(q->name); text("\" src=\"data/layer"); text(num(i)); text(".png\" x=\""); text(num(box[i][0])); text("\" y=\""); text(num(box[i][1]));
        text("\" opacity=\""); if (q->op == 255) text("1.0"); else { u16 v = (u16)((q->op * 1000ul + 127) / 255); text("0."); if (v < 100) text("0"); if (v < 10) text("0"); text(num(v)); }
        text(q->vis ? "\" visibility=\"visible\" composite-op=\"" : "\" visibility=\"hidden\" composite-op=\""); text(mode[q->mode]); text("\"/>\n");
    }
    if (doc.paper) { text("  <layer name=\"Paper\" src=\"data/paper.png\" x=\"0\" y=\"0\" opacity=\"1.0\" visibility=\"visible\""); PAPER_IS() text("/>\n"); }
    text(" </stack>\n</image>\n"); member_end(e);
    for (i = 0; i < doc.n; i++) { from = LAYER; fslot = doc.order[i]; fx = box[i][0]; fy = box[i][1]; strcpy(name, "data/layer"); strcat(name, num(i)); strcat(name, ".png"); e = member(name); png(box[i][2], box[i][3], 4); member_end(e); }
    if (doc.paper) { from = PAPER; e = member("data/paper.png"); png(doc.w, doc.h, 3); member_end(e); }
    from = FLAT; e = member("mergedimage.png"); png(doc.w, doc.h, 4); member_end(e);
    from = SMALL; step_ = (u8)((MAX(doc.w, doc.h) + 255) / 256); e = member("Thumbnails/thumbnail.png"); png(MAX(1, doc.w / step_), MAX(1, doc.h / step_), 4); member_end(e);
    at_ = opos + on; for (i = 0; i < entries; i++) header(entry + i, 1); size_ = opos + on - at_;
    memset(b, 0, 22); p = le(b, 0x06054B50ul, 4); p += 4; p = le(p, entries, 2); p = le(p, entries, 2); p = le(p, size_, 4); le(p, at_, 4); put(b, 22);
}

int save_as(u8 kind)
{
    volatile int e; step_end(); done_ = 0; whole = doc.h; on = 0; opos = 0; cn = 0; give_to(0);
    if ((e = setjmp(img_jmp)) == 0) { crc_begin(); if (kind == AS_BMP) bmp(); else if (kind == AS_ORA) ora(); else { from = FLAT; png(doc.w, doc.h, see_through() ? 4 : 3); } flush(); }
    give_to(0); return e;
}
