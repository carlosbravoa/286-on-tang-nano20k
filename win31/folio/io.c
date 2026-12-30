/* io.c - bytes of files, ZIP and XML.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "text.h"
#include "lay.h"
#include "file.h"

jmp_buf bail; u8 lost, kind_read;
void fail(int e) { longjmp(bail, e); }
#define LE_(p) ((u16)((p)[0] | (u16)(p)[1] << 8))

/* ---- in ---- */
#define INBUF 1024
static u8 ibuf[INBUF]; u8 *in_p = ibuf, *in_e = ibuf; static u32 left, whole, given; static u8 packed;
static u8 FAR *win;                             /* the last 32 KB that were unpacked, and room for some more */
static u16 wpos; static u16 unpack(void);
static u16 raw(u8 *to, u16 n) { if (n > left) n = (u16)left; if (n) n = file_read(to, n); left -= n; given += n; if (working((u16)(given >> 8), (u16)(whole >> 8) + 1)) fail(E_STOP); return n; }
int in_more(void)
{
    u16 n; if (packed) { n = unpack(); if (!n) { in_p = in_e = ibuf; return -1; } } else n = raw(ibuf, INBUF);
    in_p = ibuf; in_e = ibuf + n; return n ? (int)*in_p++ : -1;
}
void in_file(void) { packed = 0; file_seek(0); whole = left = file_size; given = 0; in_p = in_e = ibuf; }

/* ---- inflate ---- */
static const u16 lbase[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const u8  lext[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const u16 dbase[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
#define FAST 8
typedef struct { u16 fast[1 << FAST], count[16], sym[288]; } Tree;      /* fast: what the next 8 bits mean, * 16 + how many of them */
typedef struct { Tree lit, dist; u8 len[320], in[512]; } Unpack;
static Unpack FAR *z; static u16 zat, zhave, zb; static u8 zn, zstate, zlast; static u16 zrun;
static u8 zbyte(void) { static u8 b[512]; if (zat == zhave) { zhave = raw(b, 512); fmemcpy(z->in, b, zhave); zat = 0; if (!zhave) fail(E_DATA); } return z->in[zat++]; }
static u16 zbits(u8 n) { u16 v; if (n > 8) { v = zbits(8); return v | zbits(n - 8) << 8; } if (zn < n) { zb |= (u16)zbyte() << zn; zn += 8; } v = zb & ((1u << n) - 1); zb >>= n; zn -= n; return v; }
static void tree(Tree FAR *t, u8 FAR *len, u16 n)
{
    u16 off[16], next[16], i, l, r, k, code; for (l = 0; l < 16; l++) t->count[l] = 0; fmemset(t->fast, 0, sizeof t->fast); for (i = 0; i < n; i++) t->count[len[i]]++; t->count[0] = 0;
    off[1] = next[1] = 0; for (l = 1; l < 15; l++) { off[l + 1] = off[l] + t->count[l]; next[l + 1] = (next[l] + t->count[l]) << 1; }
    for (i = 0; i < n; i++) if ((l = len[i]) != 0) { t->sym[off[l]++] = i; code = next[l]++; if (l > FAST) continue; for (r = 0, k = l; k; k--) { r = r << 1 | (code & 1); code >>= 1; } for (; r < 1u << FAST; r += 1u << l) t->fast[r] = i << 4 | l; }
}
static u16 symbol(Tree FAR *t)
{
    u16 v, l; i16 code = 0, first = 0, index = 0, n; if (zn < 8) { if (zat < zhave || left) { zb |= (u16)zbyte() << zn; zn += 8; } }
    v = t->fast[zb & 255]; l = v & 15; if (l && l <= zn) { zb >>= l; zn -= (u8)l; return v >> 4; }
    for (l = 1; l < 16; l++) { code |= zbits(1); n = t->count[l]; if (code - n < first) return t->sym[index + (code - first)]; index += n; first = (first + n) << 1; code <<= 1; } fail(E_DATA); return 0;
}
static void block(void)
{
    static const u8 order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 }; u16 k, i, n, nl, nd, s; u8 FAR *len = z->len;
    if (zlast) { zstate = 3; return; } zlast = (u8)zbits(1); k = zbits(2);
    if (k == 0) { zb = 0; zn = 0; zrun = zbyte(); zrun |= (u16)zbyte() << 8; zbyte(); zbyte(); zstate = 1; return; }
    if (k == 3) fail(E_DATA);
    if (k == 1) { for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; tree(&z->lit, len, 288); for (i = 0; i < 30; i++) len[i] = 5; tree(&z->dist, len, 30); }
    else {
        nl = zbits(5) + 257; nd = zbits(5) + 1; n = zbits(4) + 4; if (nl > 286 || nd > 30) fail(E_DATA); fmemset(len, 0, 19); for (i = 0; i < n; i++) len[order[i]] = (u8)zbits(3); tree(&z->lit, len, 19);
        for (i = 0; i < nl + nd; ) {
            s = symbol(&z->lit); if (s < 16) { len[i++] = (u8)s; continue; } k = 0; if (s == 16) { if (!i) fail(E_DATA); k = len[i - 1]; n = 3 + zbits(2); } else if (s == 17) n = 3 + zbits(3); else n = 11 + zbits(7);
            if (i + n > nl + nd) fail(E_DATA); while (n--) len[i++] = (u8)k;
        }
        tree(&z->dist, len + nl, nd); tree(&z->lit, len, nl);
    }
    zstate = 2;
}
static u16 unpack(void)                         /* some more into ibuf */
{
    u16 s, n = 0, from; u8 FAR *w_ = win;
    while (n < INBUF - 258) {
        if (zstate == 0) { block(); continue; } if (zstate == 3) break;
        if (zstate == 1) { if (!zrun) { zstate = 0; continue; } zrun--; w_[wpos] = ibuf[n++] = zbyte(); wpos = (wpos + 1) & 0x7FFF; continue; }
        s = symbol(&z->lit); if (s < 256) { w_[wpos] = ibuf[n++] = (u8)s; wpos = (wpos + 1) & 0x7FFF; continue; }
        if (s == 256) { zstate = 0; continue; } s -= 257; if (s > 28) fail(E_DATA); zrun = lbase[s] + zbits(lext[s]); s = symbol(&z->dist); if (s > 29) fail(E_DATA); from = (wpos - dbase[s] - (s > 3 ? zbits((u8)((s >> 1) - 1)) : 0)) & 0x7FFF;
        for (; zrun; zrun--) { w_[wpos] = ibuf[n++] = w_[from]; wpos = (wpos + 1) & 0x7FFF; from = (from + 1) & 0x7FFF; }
    }
    return n;
}

/* ---- ZIP, reading ---- */
static u32 dir_at; static u16 dir_n;
static u16 g16(void) { u16 a = (u16)GETC(); return a & 255 | (u16)GETC() << 8; } static u32 g32(void) { u32 a = g16(); return a | (u32)g16() << 16; }
static void seek(u32 at) { packed = 0; if (at > file_size) at = file_size; file_seek(at); left = file_size - at; in_p = in_e = ibuf; }
u8 zip_open(void)
{
    u32 at; u16 i, n; in_file(); if (GETC() != 'P' || GETC() != 'K') return 0; if (file_size < 22) return 0;
    if (!win) win = (u8 FAR *)mem_big(32768u); if (!z) z = (Unpack FAR *)mem_big(sizeof(Unpack)); if (!win || !z) fail(E_MEMORY);
    for (at = file_size - 22; ; at -= 900) {    /* the directory is at the end, behind a comment perhaps */
        seek(at); n = file_read(ibuf, INBUF); for (i = n; i-- > 0; ) if (i + 22 <= n && ibuf[i] == 'P' && ibuf[i + 1] == 'K' && ibuf[i + 2] == 5 && ibuf[i + 3] == 6) { dir_n = LE_(ibuf + i + 10); dir_at = LE_(ibuf + i + 16) | (u32)LE_(ibuf + i + 18) << 16; return 1; }
        if (at < 900 || file_size - at > 66000ul) return 0;
    }
}
u8 zip_member(const char *name)
{
    u16 k, i, n, x, c, len = (u16)strlen(name), how; u32 size, at; u8 same; seek(dir_at);
    for (k = 0; k < dir_n; k++) {
        if (g32() != 0x02014B50ul) return 0; for (i = 0; i < 3; i++) g16(); how = g16(); g32(); g32(); size = g32(); g32(); n = g16(); x = g16(); c = g16(); g32(); g32(); at = g32();
        same = n == len; for (i = 0; i < n; i++) { int ch = GETC(); if (i < len && lower[(u8)ch] != lower[(u8)name[i]]) same = 0; } for (i = x + c; i; i--) if (GETC() < 0) return 0;
        if (!same) continue;
        seek(at); if (g32() != 0x04034B50ul) fail(E_DATA); for (i = 0; i < 11; i++) g16(); n = g16(); x = g16(); seek(at + 30 + n + x); if (size < left) left = size; whole = left; given = 0;
        if (how == 8) { packed = 1; zat = zhave = 0; zb = 0; zn = zstate = zlast = 0; wpos = 0; } else if (how) fail(E_FORMAT); return 1;
    }
    return 0;
}

/* ---- out ---- */
#define OUTBUF 1024
static u8 obuf[OUTBUF]; static u16 on; static u32 opos; static u8 packing;
static u32 FAR *crcs; static u32 crc, plain_n; static u16 ad[2];
static void raw_out(const u8 *p, u16 n) { if (n && !file_write(p, n)) fail(E_OPEN); opos += n; }
/* deflate, with the codes that need no table: what is written here is mostly the same words again and again */
#define PWIN 24576u
#define PHASH 4096
typedef struct { u8 b[PWIN + 300]; u16 head[PHASH]; } Pack;
static Pack FAR *k_; static u16 pn, pdone; static u16 pb; static u8 pbn;
static u8 lcode[256], pout[512]; static u16 pon;
static void pbyte(u8 v) { pout[pon++] = v; if (pon == sizeof pout) { raw_out(pout, pon); pon = 0; } }
static void pbits(u16 v, u8 n) { u32 x = (u32)v << pbn | pb; for (n += pbn; n >= 8; n -= 8) { pbyte((u8)x); x >>= 8; } pb = (u16)x; pbn = n; }
#ifdef HOST
static void h_crc(u32 *c, const u8 *p, u16 n, const u32 *t) { u32 v = *c; while (n--) v = t[(u8)((u8)v ^ *p++)] ^ v >> 8; *c = v; }
static void h_adler(u16 *a, const u8 *p, u16 n) { u32 x = a[0], y = a[1]; while (n--) { x = (x + *p++) % 65521u; y = (y + x) % 65521u; } a[0] = (u16)x; a[1] = (u16)y; }
static u16 h_same(const u8 *a, const u8 *b, u16 n) { u16 k = 0; while (k < n && a[k] == b[k]) k++; return k; }
static void h_note(const u8 *b, u16 m, u16 end, u16 *head) { for (; m + 2 < end; m += 3) head[(b[m] ^ b[m + 1] << 4 ^ b[m + 2] << 7) + b[m] & 4095] = m + 1; }
#else                                           /* hot.asm */
void __far __cdecl h_crc(u32 *c, const u8 *p, u16 n, const u32 FAR *t); void __far __cdecl h_adler(u16 *a, const u8 *p, u16 n); u16 __far __cdecl h_same(const u8 FAR *a, const u8 FAR *b, u16 n); void __far __cdecl h_note(const u8 FAR *b, u16 m, u16 end, u16 FAR *head);
#endif
static u16 turned(u16 v, u8 n) { u16 r = 0; while (n--) { r = r << 1 | (v & 1); v >>= 1; } return r; }
static u16 lit_c[288]; static u8 lit_n[288], dis_c[30];
static void pack_init(void)
{
    u16 i, k; for (i = 0; i < 288; i++) { if (i < 144) { lit_n[i] = 8; k = 0x30 + i; } else if (i < 256) { lit_n[i] = 9; k = 0x190 + i - 144; } else if (i < 280) { lit_n[i] = 7; k = i - 256; } else { lit_n[i] = 8; k = 0xC0 + i - 280; } lit_c[i] = turned(k, lit_n[i]); }
    for (i = 0; i < 30; i++) dis_c[i] = (u8)turned(i, 5); for (i = 0; i < 29; i++) for (k = lbase[i]; k < (i == 28 ? 259u : lbase[i + 1]); k++) lcode[k - 3] = (u8)i; lcode[255] = 28;
}
static u8 dist_code(u16 d) { u8 k = 0; u16 v = d - 1; if (d <= 4) return (u8)v; while (v >= 4) { v >>= 1; k++; } return (u8)(2 * k + v); }
static void pack_some(u8 all)
{
    u16 i = pdone, h, c, n, m, end = pn; u8 FAR *b = k_->b; u8 q;
    while (i < end && (all || end - i > 270)) {
        n = 0; if (end - i >= 3) { h = (b[i] ^ (u16)b[i + 1] << 4 ^ (u16)b[i + 2] << 7) + b[i] & (PHASH - 1); c = k_->head[h]; k_->head[h] = i + 1; if (c--) { m = MIN(258, end - i); if (b[c] == b[i]) n = h_same(b + c, b + i, m); } if (n < 3 || (n == 3 && i - c > 2000)) n = 0; }
        if (!n) { pbits(lit_c[b[i]], lit_n[b[i]]); i++; continue; }
        q = lcode[n - 3]; pbits(lit_c[257 + q], lit_n[257 + q]); if (lext[q]) pbits(n - lbase[q], lext[q]); c = i - c; q = dist_code(c); pbits(dis_c[q], 5); if (q > 3) { u8 e = (q >> 1) - 1; c -= dbase[q]; if (e > 8) { pbits(c & 255, 8); c >>= 8; e -= 8; } pbits(c, e); }
        h_note(b, i + 1, MIN(i + n, end), k_->head); i += n;
    }
    pdone = i;
}
static void pack_in(const u8 *p, u16 n)
{
    u16 k, i; plain_n += n; if (packing == 1) h_crc(&crc, p, n, crcs); else h_adler(ad, p, n);      /* a ZIP has the one, a PDF the other */
    while (n) {
        if (pn == PWIN) { pack_some(0); k = pdone > 12000 ? pdone - 12000 : 0; fmemmove(k_->b, k_->b + k, pn - k); pn -= k; pdone -= k; for (i = 0; i < PHASH; i++) k_->head[i] = k_->head[i] > k ? k_->head[i] - k : 0; }
        k = MIN(n, PWIN - pn); fmemcpy(k_->b + pn, p, k); pn += k; p += k; n -= k;
    }
}
void out_flush(void) { if (on) { if (packing) pack_in(obuf, on); else raw_out(obuf, on); on = 0; } }
void out_file(void)
{
    u16 i, k; u32 c; if (!k_) k_ = (Pack FAR *)mem_big(sizeof(Pack)); if (!crcs) { if (!(crcs = (u32 FAR *)mem_big(1024))) fail(E_MEMORY); for (i = 0; i < 256; i++) { for (c = i, k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320ul ^ c >> 1 : c >> 1; crcs[i] = c; } }
    if (!k_) fail(E_MEMORY); pack_init(); on = pon = 0; opos = 0; packing = 0;
}
void put(const void FAR *p, u16 n) { const u8 FAR *s = (const u8 FAR *)p; u16 k; for (; n; n -= k, s += k) { k = MIN(n, OUTBUF - on); fmemcpy(obuf + on, s, k); on += k; if (on == OUTBUF) out_flush(); } }
void puts_(const char *s) { put(s, (u16)strlen(s)); }
void putch_(u8 c) { obuf[on++] = c; if (on == OUTBUF) out_flush(); }
void putn(i32 v) { char b[14], *p = b + 13; u32 u = v < 0 ? (u32)-v : (u32)v; *p = 0; do { *--p = (char)('0' + (u16)(u % 10)); u /= 10; } while (u); if (v < 0) *--p = '-'; puts_(p); }
void out_patch(u32 at, u32 v) { u32 end; u8 i; char b[10]; out_flush(); end = opos; file_back(at); for (i = 10; i--; v /= 10) b[i] = (char)('0' + (u16)(v % 10)); put(b, 10); out_flush(); file_back(end); opos = end; }
u32 out_at(void) { return opos + on; }
void pack_begin(u8 zlib) { out_flush(); packing = 1; pn = pdone = 0; pb = 0; pbn = 0; fmemset(k_->head, 0, sizeof k_->head); crc = 0xFFFFFFFFul; plain_n = 0; ad[0] = 1; ad[1] = 0; if (zlib) { pbyte(0x78); pbyte(0x9C); } packing = zlib ? 2 : 1; pbits(1, 1); pbits(1, 2); }
void pack_end(void) { u8 z_ = packing; out_flush(); pack_some(1); pbits(lit_c[256], lit_n[256]); if (pbn) pbits(0, 8 - pbn); if (z_ == 2) { pbyte((u8)(ad[1] >> 8)); pbyte((u8)ad[1]); pbyte((u8)(ad[0] >> 8)); pbyte((u8)ad[0]); } packing = 0; raw_out(pout, pon); pon = 0; }

/* ---- ZIP, writing ---- */
typedef struct { char name[30]; u32 at, crc, size, plain; } Member;
static Member mem[12]; static u8 nmem;
static void le(u32 v, u8 n) { while (n--) { putch_((u8)v); v >>= 8; } }
static void head(Member *m, u8 central)
{
    u16 n = (u16)strlen(m->name); le(central ? 0x02014B50ul : 0x04034B50ul, 4); if (central) le(20, 2); le(20, 2); le(0, 2); le(8, 2); le(0, 2); le(33, 2); le(m->crc, 4); le(m->size, 4); le(m->plain, 4); le(n, 2); le(0, 2);
    if (central) { le(0, 2); le(0, 2); le(0, 2); le(0, 4); le(m->at, 4); } put(m->name, n);
}
static void member_end(void)
{
    Member *m = mem + nmem - 1; u32 end; if (!nmem) return; pack_end(); end = opos; m->crc = ~crc; m->plain = plain_n; m->size = end - m->at - 30 - strlen(m->name); file_back(m->at); head(m, 0); out_flush(); file_back(end); opos = end;
}
void zip_begin(void) { nmem = 0; }
void zip_add(const char *name) { Member *m; member_end(); if (working(nmem, 9)) fail(E_STOP); m = mem + nmem++; strcpy(m->name, name); m->at = opos; m->crc = m->size = m->plain = 0; head(m, 0); pack_begin(0); }
void zip_end(void) { u32 at; u8 i; member_end(); at = opos; for (i = 0; i < nmem; i++) head(mem + i, 1); { u32 n = out_at() - at; le(0x06054B50ul, 4); le(0, 4); le(nmem, 2); le(nmem, 2); le(n, 4); le(at, 4); le(0, 2); } out_flush(); }

void head_tab(char *s)                          /* a tab in what goes above or below: to the centre, then to the right */
{
    u16 n = (u16)strlen(s), i, c = 0, r = 0; for (i = 0; i < n; i++) if (s[i] == '&' && s[i + 1]) { i++; if (s[i] == 'c') c = i; if (s[i] == 'r') r = i; }
    if (r || n > 78) return; if (c && c == n - 1) s[c] = 'r'; else strcat(s, c ? "&r" : "&c");
}

/* ---- XML ---- */
char x_name[40]; static char attrs[700]; u8 x_text[256]; u16 x_n; static u8 closing; static int ahead;
u8 ansi_of(u32 u)
{
    u8 i; if (u < 128 || (u >= 160 && u < 256)) return (u8)u; for (i = 0; i < 32; i++) if (high[i] == u) return 128 + i;
    if (u >= 0x2000 && u <= 0x200A) return ' '; if (u == 0x2010 || u == 0x2011 || u == 0x2212) return '-'; if (u == 0x2015) return 151; if (u == 0x2032) return '\''; if (u == 0x2033) return '"'; if (u == 0x202F) return 160; if (u == 0x2028) return NEWLINE;
    if (u >= 0xF020 && u <= 0xF0FF) return u == 0xF0B7 ? 149 : (u8)u; if (u == 0x25CF || u == 0x25AA || u == 0x25A0 || u == 0x2219) return 149; if (u == 0x2192) return '>'; if (u == 0x2190) return '<'; if (u >= 0x2500 && u < 0x2580) return u < 0x2502 || u == 0x2550 ? '-' : u < 0x2504 || u == 0x2551 ? '|' : '+';
    if ((u >= 0x200B && u <= 0x200F) || (u >= 0x300 && u < 0x370) || u == 0xFEFF || (u >= 0xFE00 && u <= 0xFE0F)) return 0; return '?';
}
static u32 utf(int c)                           /* the rest of a character that began with c */
{
    u32 u; u8 n; if (c < 0xC0) return c < 128 ? c : 0xFFFD; if (c < 0xE0) { u = c & 31; n = 1; } else if (c < 0xF0) { u = c & 15; n = 2; } else { u = c & 7; n = 3; }
    while (n--) { c = GETC(); if (c < 0) return 0xFFFD; if ((c & 0xC0) != 0x80) { in_p--; return 0xFFFD; } u = u << 6 | (c & 63); } return u;
}
static u32 entity(void)
{
    char b[12]; u8 n = 0; int c; while ((c = GETC()) >= 0 && c != ';' && n < 11) b[n++] = (char)c; b[n] = 0; if (b[0] == '#') { u32 v = 0; char *p = b + 1; if (*p == 'x') { for (p++; *p; p++) v = v << 4 | (*p <= '9' ? *p - '0' : (*p | 32) - 'a' + 10); } else for (; *p; p++) v = v * 10 + (*p - '0'); return v; }
    if (!strcmp(b, "amp")) return '&'; if (!strcmp(b, "lt")) return '<'; if (!strcmp(b, "gt")) return '>'; if (!strcmp(b, "quot")) return '"'; if (!strcmp(b, "apos")) return '\''; return 0;
}
u8 x_begin(void) { closing = 0; ahead = GETC(); while (ahead >= 0 && ahead != '<') ahead = GETC(); return ahead == '<'; }
u8 x_next(void)
{
    int c = ahead; u16 n; u8 q = 0; if (closing) { closing = 0; return X_CLOSE; }
again:
    if (c < 0) return X_END;
    if (c != '<') {
        for (n = 0; c >= 0 && c != '<'; c = GETC()) { u32 u = c == '&' ? entity() : c < 128 ? (u32)c : utf(c); u8 a; if (c == 13) continue; a = ansi_of(u); if (a == '?' && u != '?') lost |= L_SIGNS; if (a) { x_text[n++] = a; if (n == sizeof x_text) { c = GETC(); break; } } }
        ahead = c; x_n = n; if (!n) goto again; return X_TEXT;
    }
    c = GETC();
    if (c == '?' || c == '!') { if (c == '!') { c = GETC(); if (c == '-') { u8 d = 0; GETC(); while ((c = GETC()) >= 0) { if (c == '-') d++; else if (c == '>' && d >= 2) break; else d = 0; } c = GETC(); goto again; } } while (c >= 0 && c != '>') c = GETC(); c = GETC(); goto again; }
    if (c == '/') { n = 0; while ((c = GETC()) >= 0 && c != '>') if (n < sizeof x_name - 1 && c > 32) x_name[n++] = (char)c; x_name[n] = 0; ahead = GETC(); return X_CLOSE; }
    for (n = 0; c > 32 && c != '>' && c != '/'; c = GETC()) if (n < sizeof x_name - 1) x_name[n++] = (char)c; x_name[n] = 0;
    for (n = 0; c >= 0; c = GETC()) {           /* what is between quotes ends with a 0 */
        if (q) { if (c == q) { q = 0; c = 1; } else if (c == '&') { c = ansi_of(entity()); if (!c) continue; } else if (c >= 128) { c = ansi_of(utf(c)); if (!c) continue; } } else if (c == '>') break; else if (c == '/') { closing = 1; continue; } else if (c == '"' || c == '\'') { q = (u8)c; continue; } else if (c <= 32) continue;
        if (n < sizeof attrs - 2) attrs[n++] = (char)c;
    }
    attrs[n] = 0; ahead = GETC(); return X_OPEN;
}
char *x_attr(const char *name)                  /* name=value1name=value1... */
{
    static char v[80]; char *p = attrs; u16 n = (u16)strlen(name), k; while (*p) { if (!strncmp(p, name, n) && p[n] == '=') { p += n + 1; for (k = 0; *p && *p != 1; p++) if (k < sizeof v - 1) v[k++] = *p; v[k] = 0; return v; } while (*p && *p != 1) p++; if (*p) p++; } return NULL;
}
void x_skip(void) { u16 deep = 1; u8 k; while (deep) { k = x_next(); if (k == X_END) return; if (k == X_OPEN) deep++; else if (k == X_CLOSE) deep--; } }
void x_put(const u8 FAR *s, u16 n)
{
    for (; n; n--, s++) { u8 c = *s; if (c == '&') puts_("&amp;"); else if (c == '<') puts_("&lt;"); else if (c == '>') puts_("&gt;"); else if (c == '"') puts_("&quot;"); else if (c < 128) { if (c >= 32) putch_(c); }
        else utf_put(c); }
}
void utf_put(u8 c)
{
    u16 u; if (c < 128) { putch_(c); return; } u = c < 160 ? high[c - 128] : c; if (u < 0x800) { putch_((u8)(0xC0 | u >> 6)); putch_((u8)(0x80 | (u & 63))); } else { putch_((u8)(0xE0 | u >> 12)); putch_((u8)(0x80 | (u >> 6 & 63))); putch_((u8)(0x80 | (u & 63))); }
}
/* ---- text ---- */
static u8 kind_t;                               /* 0 Windows, 1 two bytes each, 2 UTF-8 */
u8 txt_begin(void)
{
    int c, d; u8 bad = 0; u32 seen; kind_t = 0; in_file(); c = GETC(); d = GETC(); if (c == 0xFF && d == 0xFE) return kind_t = 1; if (c == 0xEF && d == 0xBB) { GETC(); return kind_t = 2; }
    in_file(); for (seen = 0; seen < 60000ul && (c = GETC()) >= 0; seen++) { if (c >= 0xC2 && c < 0xF5) { u8 k = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; while (k--) { d = GETC(); if (d < 0) break; if ((d & 0xC0) != 0x80) { bad = 1; break; } } } else if (c >= 128) bad = 1; if (bad) break; } in_file(); return kind_t = bad ? 0 : 2;
}
int txt_get(void)                               /* the next character as Windows has it: 9, 10, 13 or from 32 on; -1: the end */
{
    int c, d; u32 u; for (;;) {
        c = GETC(); if (c >= 32 && c < 128) { if (kind_t != 1) return c; } else if (c < 0) return -1; u = (u32)c; if (kind_t == 1) { d = GETC(); if (d < 0) return -1; u |= (u32)(u16)d << 8; } else if (kind_t == 2 && c >= 0xC0) { u8 k = c < 0xE0 ? 1 : c < 0xF0 ? 2 : 3; u = c & (63 >> k); while (k--) { d = GETC(); if (d < 0) break; if ((d & 0xC0) != 0x80) { in_p--; u = (u32)c; break; } u = u << 6 | (d & 63); } }
        if (u != (u32)c || kind_t == 1) { c = ansi_of(u); if ((c == '?' && u != '?') || (u >= 0x2190 && u < 0x2580 && c != 149)) lost |= L_SIGNS; if (!c) continue; }
        if (c >= 32 || c == 9 || c == 10 || c == 13) return c; if (c == 12 || c == NEWLINE) return 32; if (c == 26) return -1;
    }
}
i32 to_num(const char *s) { u8 neg = 0; i32 v = 0; if (*s == '-') { neg = 1; s++; } while (*s >= '0' && *s <= '9' && v < 100000000l) v = v * 10 + (*s++ - '0'); return neg ? -v : v; }
u32 hex_colour(const char *s) { u32 v = 0; u8 k; for (k = 0; k < 6 && s[k]; k++) { u8 c = (u8)s[k]; v = v << 4 | (c <= '9' ? c - '0' : ((c | 32) - 'a' + 10) & 15); } return (v & 0xFF) << 16 | (v & 0xFF00) | v >> 16; }
