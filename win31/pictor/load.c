/* load.c - pictures from files: PNG, JPEG, GIF and BMP with the readers of Iris, and the layers of OpenRaster
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   OpenRaster is a ZIP file: stack.xml says which layers there are, and each is a PNG picture. */
#include "image.h"
#include "paint.h"
#include "file.h"

jmp_buf img_jmp;
u8 in_buf[IN_SIZE], *in_ptr, *in_end; u16 in_past; u32 in_size, in_done;
u16 box_w, box_h, src_w, src_h, out_rows; u8 full_size, orient, out_flip; u8 FAR *row_alpha; Grid pic;
u16 load_w, load_h;                             /* the size of the picture that was read last, in the file */

/* ---- memory while a file is read ---- */
#define HELD 24
static void FAR *held[HELD]; static u8 nheld;
void FAR *trymem(u16 size) { void FAR *p; if (nheld == HELD || memleft() < 150000L || !(p = mem_get(size ? size : 65535u))) return NULL; held[nheld++] = p; return p; }
void FAR *getmem(u16 size) { void FAR *p = trymem(size); if (!p) fail(E_MEMORY); return p; }
u8 held_now(void) { return nheld; }
void give_to(u8 n) { while (nheld > n) mem_free(held[--nheld]); }
void fail(int code) { longjmp(img_jmp, code); }
void poll(void) { if (working((u16)((in_done + (u16)(in_ptr - in_buf)) >> 8), (u16)(in_size >> 8) + 1)) fail(E_STOP); }

/* ---- the bytes: of the file, or of a member of a ZIP file, as it is or packed ---- */
static u32 base; static u8 packed; static u16 unpack(u8 *to, u16 n); static void unpack_begin(void);
int in_fill(void)
{
    u16 n = IN_SIZE; u32 left;
    in_done += (u16)(in_end - in_buf);
    left = in_size > in_done ? in_size - in_done : 0; if (left < n) n = (u16)left;
    if (n) n = packed ? unpack(in_buf, n) : file_read(in_buf, n);
    in_ptr = in_buf; in_end = in_buf + n;
    if (!n) { if (in_past < 60000u) in_past++; return 0; }
    return *in_ptr++;
}
void in_seek(u32 pos)
{
    if (pos > in_size) pos = in_size;
    if (!packed) { file_seek(base + pos); in_done = pos; in_ptr = in_end = in_buf; return; }
    if (pos < in_done) { unpack_begin(); in_done = 0; in_ptr = in_end = in_buf; }
    while (pos > in_done + (u16)(in_end - in_buf)) { in_ptr = in_end; in_fill(); if (in_end == in_buf) return; }
    in_ptr = in_buf + (u16)(pos - in_done);
}
static void in_open(u32 at, u32 size) { base = at; in_size = size; in_done = 0; in_past = 0; in_ptr = in_end = in_buf; packed = 0; file_seek(at); }

/* ---- inflate, for packed members: small and simple.  PNG has a faster one, for its own ---- */
typedef struct { u16 count[16], symbol[288]; } Tree;
static Tree ztree[2]; static u8 FAR *zwin; static u16 zpos, zgiven, zcopy, zfrom, zstored; static u8 zin[512]; static u16 zat, zhave, zhold; static u8 zn_, zlast, zstate; static u32 zoff, zleft;
static u8 zbyte(void)
{
    if (zat == zhave) { file_seek(zoff); zhave = zleft < sizeof zin ? (u16)zleft : sizeof zin; if (!zhave) fail(E_DATA); zhave = file_read(zin, zhave); if (!zhave) fail(E_DATA); zoff += zhave; zleft -= zhave; zat = 0; }
    return zin[zat++];
}
static u16 zget(u8 n) { u16 v = 0, k; for (k = 0; k < n; k++) { if (!zn_) { zhold = zbyte(); zn_ = 8; } v |= (zhold & 1) << k; zhold >>= 1; zn_--; } return v; }
static void ztable(Tree *t, u8 *len, u16 n)
{
    u16 off[16], i; memset(t->count, 0, sizeof t->count); for (i = 0; i < n; i++) t->count[len[i]]++; t->count[0] = 0;
    off[1] = 0; for (i = 1; i < 15; i++) off[i + 1] = off[i] + t->count[i]; for (i = 0; i < n; i++) if (len[i]) t->symbol[off[len[i]]++] = i;
}
static u16 zsym(Tree *t)
{
    i16 code = 0, first = 0, index = 0, l, n;
    for (l = 1; l < 16; l++) { code |= zget(1); n = t->count[l]; if (code - n < first) return t->symbol[index + (code - first)]; index += n; first = (first + n) << 1; code <<= 1; }
    fail(E_DATA); return 0;
}
static u32 zstart, zlength;
static void unpack_begin(void) { zoff = zstart; zleft = zlength; zat = zhave = 0; zn_ = 0; zstate = 0; zlast = 0; zpos = zgiven = zcopy = zstored = 0; }
static void zblock(void)                        /* the start of a block */
{
    static const u8 order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 }; static u8 len[320]; u16 k, i, n, nl, nd, s;
    if (zlast) { zstate = 3; return; }
    zlast = (u8)zget(1); k = zget(2);
    if (k == 0) { zn_ = 0; zstored = zbyte(); zstored |= (u16)zbyte() << 8; zbyte(); zbyte(); zstate = 1; return; }
    if (k == 3) fail(E_DATA);
    if (k == 1) { for (i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; ztable(ztree, len, 288); for (i = 0; i < 30; i++) len[i] = 5; ztable(ztree + 1, len, 30); }
    else {
        nl = zget(5) + 257; nd = zget(5) + 1; n = zget(4) + 4; if (nl > 286 || nd > 30) fail(E_DATA);
        memset(len, 0, 19); for (i = 0; i < n; i++) len[order[i]] = (u8)zget(3); ztable(ztree, len, 19);
        for (i = 0; i < nl + nd; ) {
            s = zsym(ztree); if (s < 16) { len[i++] = (u8)s; continue; }
            k = 0; if (s == 16) { if (!i) fail(E_DATA); k = len[i - 1]; n = 3 + zget(2); } else if (s == 17) n = 3 + zget(3); else n = 11 + zget(7);
            if (i + n > nl + nd) fail(E_DATA); while (n--) len[i++] = (u8)k;
        }
        ztable(ztree + 1, len + nl, nd); ztable(ztree, len, nl);
    }
    zstate = 2;
}
static u16 unpack(u8 *to, u16 want)
{
    u16 got = 0, s; u8 v;
    while (got < want) {
        if (zcopy) { v = zwin[zfrom]; zfrom = (zfrom + 1) & 0x7FFF; zcopy--; }
        else if (zstate == 0) { zblock(); continue; }
        else if (zstate == 3) break;
        else if (zstate == 1) { if (!zstored) { zstate = 0; continue; } zstored--; v = zbyte(); }
        else {
            s = zsym(ztree); if (s == 256) { zstate = 0; continue; }
            if (s < 256) v = (u8)s;
            else { s -= 257; if (s > 28) fail(E_DATA); zcopy = lbase[s] + zget(lext[s]); s = zsym(ztree + 1); if (s > 29) fail(E_DATA); zfrom = (zpos - dbase[s] - zget((u8)(s > 3 ? (s >> 1) - 1 : 0))) & 0x7FFF; continue; }
        }
        zwin[zpos] = v; zpos = (zpos + 1) & 0x7FFF; to[got++] = v;
    }
    return got;
}

/* ---- the rows go into a layer: 4 bytes a point, made smaller if the picture is too large, and turned ---- */
static u8 how; static u8 slot; static int px, py;       /* a new picture, or a layer of this one with its corner there */
enum { NEW_ONE, A_LAYER, IN_PLACE };
static u16 in_w, in_h, tw, th, ty, next_y, summed; static u8 FAR *rgba; static u32 FAR *acc; static u8 by_w, by_h;

void out_target(u16 w, u16 h, u16 *rw, u16 *rh)
{
    u32 room; u16 bw = box_w, bh = box_h, a, b;
    if (orient >= 5) { bw = box_h; bh = box_w; }
    a = w; b = h;
    if (a > bw) { b = (u16)((u32)h * bw / w); a = bw; } if (b > bh) { a = (u16)((u32)w * bh / h); b = bh; }
    room = memleft(); room = room > 1200000L ? (room - 500000L) / 4 : room / 7;
    if (how != IN_PLACE) while ((u32)a * b > room && a > 32 && b > 32) { a -= a / 16; b = (u16)((u32)h * a / w); }
    *rw = a ? a : 1; *rh = b ? b : 1;
}
void out_begin(u16 w, u16 h)
{
    if (!w || !h) fail(E_SIZE);
    in_w = w; in_h = h; out_target(w, h, &tw, &th); by_w = tw != w; by_h = th != h; row_alpha = NULL; load_w = src_w; load_h = src_h;
    if (how == NEW_ONE) { if (!doc_new(orient >= 5 ? th : tw, orient >= 5 ? tw : th, 0, 255, 255, 255)) fail(E_MEMORY); step_begin(); slot = CUR_SLOT; px = py = 0; }
    else if (how == A_LAYER) { px = ((int)doc.w - (int)(orient >= 5 ? th : tw)) / 2; py = ((int)doc.h - (int)(orient >= 5 ? tw : th)) / 2; }
    rgba = getmem(tw * 4); if (by_h || by_w) acc = getmem(tw * 16);
    ty = summed = out_rows = 0; next_y = (u16)((u32)h / th);
}
static void set_point(int x, int y, u8 FAR *s)
{
    Tile t;
    switch (orient) {
    case 2: x = tw - 1 - x; break;
    case 3: x = tw - 1 - x; y = th - 1 - y; break;
    case 4: y = th - 1 - y; break;
    case 5: { int k = x; x = y; y = k; break; }
    case 6: { int k = x; x = th - 1 - y; y = k; break; }
    case 7: { int k = x; x = th - 1 - y; y = tw - 1 - k; break; }
    case 8: { int k = x; x = y; y = tw - 1 - k; break; }
    }
    x += px; y += py; if (x < 0 || y < 0 || x >= (int)doc.w || y >= (int)doc.h) return;
    if ((t = touch(slot, T_AT(x, y))) == NULL) fail(E_MEMORY);
    t += (y & 63) << 8 | (x & 63) << 2; *(u16 FAR *)t = *(u16 FAR *)s; *(u16 FAR *)(t + 2) = *(u16 FAR *)(s + 2);
}
static void put(u16 y, u8 FAR *s)
{
    int x = px, yy = (int)y + py, k, e = px + (int)tw; Tile t; u16 i; u8 any;
    if (orient > 1) { for (i = 0; i < tw; i++) if (s[i * 4 + 3]) set_point(i, y, s + i * 4); return; }
    if (yy < 0 || yy >= (int)doc.h) return;
    if (x < 0) { s += -x * 4; x = 0; } if (e > (int)doc.w) e = doc.w;
    for (; x < e; x += k, s += k * 4) {
        k = MIN(TS - (x & 63), e - x);
        if (!grid[slot][T_AT(x, yy)]) { for (any = 0, i = 0; i < (u16)k && !any; i++) any = s[i * 4 + 3]; if (!any) continue; }
        if ((t = touch(slot, T_AT(x, yy))) == NULL) fail(E_MEMORY);
        fmemcpy(t + ((yy & 63) << 8 | (x & 63) << 2), s, k * 4);
    }
}
static void four_of(u8 FAR *s, u8 FAR *a, u8 FAR *d, u16 n)     /* 3 bytes and the cover: 4 multiplied */
{
    u8 c;
    if (!a) { for (; n; n--, s += 3, d += 4) { *(u16 FAR *)d = *(u16 FAR *)s; d[2] = s[2]; d[3] = 255; } return; }
    for (; n; n--, s += 3, d += 4) { c = *a++; d[3] = c; if (c == 255) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; } else { u8 FAR *m = mul + ((u16)c << 8); d[0] = m[s[0]]; d[1] = m[s[1]]; d[2] = m[s[2]]; } }
}
void out_row(u8 FAR *s)
{
    u16 x, i, a, b, m, y; u32 FAR *q; static u8 one[4];
    if (out_rows >= in_h) return;
    y = out_rows++; if (out_flip) y = in_h - 1 - y;
    if (!(out_rows & 7)) poll();
    if (!by_w && !by_h) { four_of(s, row_alpha, rgba, tw); put(y, rgba); return; }
    if (!summed) fmemset(acc, 0, tw * 16);
    for (x = 0, a = 0, q = acc; x < tw; x++, a = b, q += 4) {
        u16 r = 0, g = 0, l = 0, v = 0; b = (u16)(UMUL(x + 1, in_w) / tw); m = b - a; if (m > 255) fail(E_SIZE);
        for (i = a; i < b; i++) { four_of(s + (u32)i * 3, row_alpha ? row_alpha + i : NULL, (u8 FAR *)one, 1); r += one[0]; g += one[1]; l += one[2]; v += one[3]; }
        if (m == 1) { q[0] += r; q[1] += g; q[2] += l; q[3] += v; } else { q[0] += r / m; q[1] += g / m; q[2] += l / m; q[3] += v / m; }
    }
    summed++;
    if (out_rows == next_y) {
        for (q = acc, i = 0; i < tw * 4; i++) rgba[i] = (u8)((q[i] + summed / 2) / summed);
        put(out_flip ? th - 1 - ty : ty, rgba); ty++; summed = 0; next_y = (u16)(UMUL(ty + 1, in_h) / th);
    }
}
void out_some(u16 y, u16 x, u16 dx, u16 n, u8 FAR *s)   /* of interlaced pictures */
{
    static u8 one[4]; u16 ry = by_h ? (u16)(UMUL(y, th) / in_h) : y, i;
    for (i = 0; i < n; i++, x += dx, s += 3) { four_of(s, row_alpha ? row_alpha + i : NULL, (u8 FAR *)one, 1); set_point(by_w ? (u16)(UMUL(x, tw) / in_w) : x, ry, (u8 FAR *)one); }
}
void out_end(void) { }

static u8 magic(const char *s, u8 n) { return !memcmp(in_buf, s, n); }
#define read_one() { row_alpha = NULL; read_picture(); }

/* ---- OpenRaster ---- */
typedef struct { u32 at, size, packed_; u8 method; } Member;
static u32 dir_at; static u16 dir_n;
static u8 zip_find(const char *name, Member *m)         /* in the directory at the end of the file */
{
    u16 n, i, ln, lx, lc, len = (u16)strlen(name); u8 same; u32 local;
    in_open(0, file_size); in_seek(dir_at);
    for (n = dir_n; n; n--) {
        if (get32le() != 0x02014B50L || in_past) fail(E_DATA);
        in_skip(6); m->method = (u8)get16le(); in_skip(8); m->packed_ = get32le(); m->size = get32le(); ln = get16le(); lx = get16le(); lc = get16le(); in_skip(8); local = get32le();
        for (same = ln == len, i = 0; i < ln; i++) { u8 c = GETC(); if (same && c != (u8)name[i]) same = 0; }
        if (same) { in_seek(local); if (get32le() != 0x04034B50L) fail(E_DATA); in_skip(22); ln = get16le(); lx = get16le(); m->at = local + 30 + ln + lx; return 1; }
        in_skip((u32)lx + lc);
    }
    return 0;
}
static void zip_open(Member *m)
{
    if (m->method && m->method != 8) fail(E_FORMAT);
    in_open(m->at, m->size); if (m->method) { packed = 1; zstart = m->at; zlength = m->packed_; unpack_begin(); }
}
static u8 zip_directory(void)
{
    u32 at = file_size > 66000L ? file_size - 66000L : 0; u32 found = 0; u32 v = 0; 
    in_open(0, file_size); in_seek(at);
    while (!in_past) { v = v >> 8 | (u32)GETC() << 24; if (v == 0x06054B50L) found = in_done + (u16)(in_ptr - in_buf); }
    if (!found) return 0;
    in_past = 0; in_seek(found); in_skip(6); dir_n = get16le(); in_skip(4); dir_at = get32le(); return 1;
}
static char *xattr(char *s, char *end, const char *name, char *out, u16 room)   /* the value of an attribute of a tag */
{
    u16 n = (u16)strlen(name), k = 0; char q;
    out[0] = 0;
    for (; s + n + 2 < end; s++) if ((s[-1] == ' ' || s[-1] == '\n' || s[-1] == '\t' || s[-1] == '\r') && !memcmp(s, name, n) && s[n] == '=' && (s[n + 1] == '"' || s[n + 1] == '\'')) {
        for (q = s[n + 1], s += n + 2; s < end && *s != q; s++) {
            u8 c = (u8)*s;
            if (c == '&') { c = !memcmp(s, "&lt;", 4) ? '<' : !memcmp(s, "&gt;", 4) ? '>' : !memcmp(s, "&quot;", 6) ? '"' : !memcmp(s, "&apos;", 6) ? '\'' : '&'; while (s < end && *s != ';' && *s != q) s++; if (*s == q) break; }
            else if (c >= 0xC0) { c = c == 0xC2 ? (u8)s[1] : c == 0xC3 ? (u8)s[1] + 64 : '?'; while (s + 1 < end && ((u8)s[1] & 0xC0) == 0x80) s++; }
            if (k + 1 < room) out[k++] = (char)c;
        }
        out[k] = 0; return out;
    }
    return NULL;
}
static int number(char *s) { int v = atoi(s); return v < -8000 ? -8000 : v > 8000 ? 8000 : v; }
static u8 opacity(char *s)                      /* 0.75 -> 191 */
{
    u32 v = 0, d = 1; if (!*s) return 255;
    if (*s >= '1') return 255;
    while (*s && *s != '.') s++; if (*s) for (s++; *s >= '0' && *s <= '9' && d < 100000L; s++) { v = v * 10 + (*s - '0'); d *= 10; }
    return (u8)((v * 255 + d / 2) / d);
}
#define XML 24000u
#define xml ((char *)line)                      /* the tag that is looked at */
#define TAG 4200
static void read_ora(void)
{
    static Member m; static char v[80], src[80]; char FAR *all; u16 n, i, k, at; char *e, q; u32 w, h; Props *p;
    if (!zip_directory() || !zip_find("stack.xml", &m)) fail(E_FORMAT);
    zwin = getmem(32768u); fmemset(zwin, 0, 32768u);
    zip_open(&m); all = getmem(XML + 1); for (n = 0; n < XML && n < m.size; n++) all[n] = GETC(); all[n] = 0;
    for (i = 0; i < n; ) {                      /* the tags, one after the other.  The first layer is the highest */
        if (all[i] != '<') { i++; continue; }
        for (q = 0, k = 0; i + k < n && (q || all[i + k] != '>') && k < TAG - 1; k++) { char c = xml[k] = all[i + k]; if (q) { if (c == q) q = 0; } else if (c == '"' || c == '\'') q = c; }
        xml[k] = 0; e = xml + k; i += k; at = 1;
        if (!memcmp(xml, "<image", 6)) {
            w = xattr(xml + at, e, "w", v, sizeof v) ? number(v) : 0; h = xattr(xml + at, e, "h", v, sizeof v) ? number(v) : 0;
            if (!w || !h || w > MAX_W || h > MAX_H) fail(E_SIZE);
            if (!doc_new((u16)w, (u16)h, 0, 255, 255, 255)) fail(E_MEMORY); step_begin(); load_w = (u16)w; load_h = (u16)h; doc.n = 0;
            if (xattr(xml + at, e, "pictor:paper", v, sizeof v) && v[0] == '#' && strlen(v) == 7) { u32 c = strtoul(v + 1, NULL, 16); doc.paper = 1; doc.rgb[0] = (u8)(c >> 16); doc.rgb[1] = (u8)(c >> 8); doc.rgb[2] = (u8)c; }
        } else if (!memcmp(xml, "<layer", 6) && doc.w) {
            u8 nh = nheld; if (!load_w) fail(E_DATA);
            if (xattr(xml + at, e, "pictor:paper", v, sizeof v) && doc.paper) continue;
            if (!xattr(xml + at, e, "src", src, sizeof src) || doc.n == LAYERS || !zip_find(src, &m)) continue;
            for (k = doc.n; k; k--) doc.order[k] = doc.order[k - 1];                /* under those that there are */
            doc.cur = 0; for (slot = 0; doc.p[slot].used && doc.n; slot++) ; 
            doc.order[0] = slot; doc.n++; p = doc.p + slot; memset(p, 0, sizeof *p); p->used = 1; p->vis = 1;
            if (!grid[slot] && !mask_make(&grid[slot])) fail(E_MEMORY);
            xattr(xml + at, e, "name", v, sizeof v); v[sizeof p->name - 1] = 0; strcpy(p->name, *v ? v : "Layer");
            xattr(xml + at, e, "opacity", v, sizeof v); p->op = opacity(v);
            xattr(xml + at, e, "visibility", v, sizeof v); if (!strcmp(v, "hidden")) p->vis = 0;
            xattr(xml + at, e, "composite-op", v, sizeof v); p->mode = !strcmp(v, "svg:multiply") ? M_MULTIPLY : !strcmp(v, "svg:screen") ? M_SCREEN : M_NORMAL;
            xattr(xml + at, e, "x", v, sizeof v); px = number(v); xattr(xml + at, e, "y", v, sizeof v); py = number(v);
            zip_open(&m); how = IN_PLACE; box_w = box_h = 21000; read_one(); give_to(nh);
        }
    }
    if (!load_w) fail(E_DATA);
    if (!doc.n) { layer_first(); }
    doc.cur = doc.n - 1;
}

/* ---- the whole of it.  The file is open; 0, or what went wrong ---- */
static int guarded(u8 as)
{
    volatile int e; 
    nheld = 0; load_w = load_h = 0; no_memory = 0; slot = 0; full_size = 1;
    if ((e = setjmp(img_jmp)) == 0) {
        in_open(0, file_size); how = as;
        if (as == A_LAYER) {
            step_begin(); if (layer_add("Picture") < 0) fail(E_MEMORY);
            slot = CUR_SLOT; box_w = doc.w; box_h = doc.h; read_one();
        } else {
            box_w = MAX_W; box_h = MAX_H; in_fill(); in_seek(0);
            if (magic("PK", 2)) { read_ora(); } else read_one();
        }
    }
    give_to(0); return e;
}
int load_new(void)                              /* what was there is gone once the size of the new one is known */
{
    int e; e = guarded(NEW_ONE);
    if (load_w) { if (!doc.n) layer_first(); forget_steps(); }
    if (e == E_MEMORY) no_memory = 0;
    return e;
}
int load_layer(void) { int e = guarded(A_LAYER); if (e) step_cancel(); else step_end(); return e; }
