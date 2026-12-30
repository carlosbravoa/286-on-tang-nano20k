/* lay.c - widths from the TrueType files, lines and pages.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "text.h"
#include "lay.h"

Page page; Line FAR *lines; Start FAR *pages; u16 npages; u8 paged;
const u16 high[32] = { 0x20AC, 0x81, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0x8D, 0x17D, 0x8F,
    0x90, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0x9D, 0x17E, 0x178 };

/* ---- fonts ---- */
static Face faces[FONTS][4];
#define BE(p) ((u16)((u16)(p)[0] << 8 | (p)[1]))
static u16 scaled(u16 v, u16 em) { return em == 2048 ? v : (u16)((UMUL(v, 2048) + em / 2) / em); }
static u8 from_file(u8 font, u8 style, Face *f)         /* head, hhea, OS/2, cmap, hmtx */
{
    static u8 b[60]; u16 em, wide, segs, n, c, u, k, g, e, s, d, o, i; u32 at = 0, len; u8 FAR *m, FAR *h; u8 sym = 0; i16 lead;
    if (font_table(font, style, "head", 0, b, 54) < 54) return 0; em = BE(b + 18); if (!em) return 0;
    if (font_table(font, style, "hhea", 0, b, 36) < 36) return 0; wide = BE(b + 34); if (!wide) return 0;
    f->asc = scaled(BE(b + 4), em); f->desc = scaled((u16)-BE(b + 6), em); lead = (i16)scaled(BE(b + 8), em); s = f->asc + f->desc + lead;
    if (font_table(font, style, "OS/2", 74, b, 4) == 4) { f->asc = scaled(BE(b), em); f->desc = scaled(BE(b + 2), em); lead = (i16)(s - f->asc - f->desc); } f->gap = lead > 0 ? lead : 0;
    if (font_table(font, style, "cmap", 0, b, 60) < 12) return 0; n = BE(b + 2);
    for (i = 0; i < n && i < 7; i++) { u8 *q = b + 4 + i * 8; if (BE(q) == 3 && BE(q + 2) < 2) { at = (u32)BE(q + 4) << 16 | BE(q + 6); sym = !BE(q + 2); if (!sym) break; } }
    if (!at || font_table(font, style, "cmap", at, b, 14) < 14 || BE(b) != 4) return 0;
    len = BE(b + 2); if (len > 40000u) len = 40000u; if (!(m = (u8 FAR *)take((u16)len))) return 0; if (!(h = (u8 FAR *)take(4096))) { give(m); return 0; }
    font_table(font, style, "cmap", at, m, (u16)len); segs = BE(m + 6) / 2; font_table(font, style, "hmtx", 0, h, 4096);
    if (16 + segs * 8ul > len) { give(m); give(h); return 0; }
    for (c = 32; c < 256; c++) {
        u = sym ? 0xF000 + c : c >= 128 && c < 160 ? high[c - 128] : c; g = 0;
        for (k = 0; k < segs; k++) {
            e = BE(m + 14 + k * 2); if (u > e) continue; s = BE(m + 16 + segs * 2 + k * 2); if (u < s) break;
            d = BE(m + 16 + segs * 4 + k * 2); o = BE(m + 16 + segs * 6 + k * 2);
            if (!o) g = u + d; else { u32 q = 16 + segs * 6ul + k * 2 + o + (u - s) * 2; if (q + 2 <= len) { g = BE(m + (u16)q); if (g) g += d; } } break;
        }
        if (g >= wide) g = wide - 1;
        if (g < 1024) f->wid[c] = scaled(BE(h + g * 4), em); else { font_table(font, style, "hmtx", g * 4ul, b, 4); f->wid[c] = scaled(BE(b), em); }
    }
    give(m); give(h); return 1;
}
Face *face_of(Look l)
{
    u8 n = FONT(l) < FONTS ? FONT(l) : 0, s = FLAGS(l) & 3; Face *f = faces[n] + s; u16 i; if (f->ok) return f;
    if (!f->wid && !(f->wid = (u16 FAR *)mem_big(512))) { for (i = 0; i < FONTS; i++) for (s = 0; s < 4; s++) if (faces[i][s].ok) return faces[i] + s; return f; }
    if (!from_file(n, s, f)) font_plain(n, s, f); for (i = 0; i < 32; i++) f->wid[i] = 0; f->ok = 1; return f;
}
void faces_forget(void) { u8 i, k; Face *f; for (i = 0; i < FONTS; i++) for (k = 0; k < 4; k++) { f = faces[i] + k; if (f->wid) mem_free(f->wid); f->wid = NULL; f->ok = 0; } }
u8 small_size(Look l) { u8 s = SIZE(l); return FLAGS(l) & (SUPER | SUB) ? (u8)((s * 2u + 1) / 3) : s; }

/* ---- lines.  Widths are added in parts of 2048 of half a point (204.8 in a twentieth of a point) ---- */
#define WIDE(t) (((u32)(t) << 10) / 5)
#define TWIPS(v) ((i16)(((v) * 5 + 512) >> 10))
u8 lay_begin(void) { lines = (Line FAR *)mem_big(MAXLINES * sizeof(Line)); pages = (Start FAR *)mem_big(MAXPAGES * sizeof(Start)); return lines && pages; }
/* the characters from s on that stand together, at most n, and how wide they are: up to a space or less, or with the first - */
#ifdef HOST
u16 h_word(const u8 *s, u16 n, const u16 *wid, u16 *wide) { u16 k = 0, a = 0; while (k < n && s[k] > 32) { a += wid[s[k]]; if (s[k++] == '-') break; } *wide = a; return k; }
#else
u16 __far __cdecl h_word(const u8 FAR *s, u16 n, const u16 FAR *wid, u16 *wide);
#endif
#define PIECE 16                                /* so that a u16 holds the width */
static u16 room_r;                              /* where the lines end */
static i16 first_at(Props *p) { i16 a = p->left + p->first; if (p->list) return p->first < 0 ? p->left : a + 360; return a > 0 ? a : 0; }
static u16 next_tab(Props *p, u16 x, u8 *kind)
{
    u8 i; u16 best = 0xFFFF, t; *kind = LEFT; for (i = 0; i < p->ntabs; i++) { t = p->tab[i] & 0x3FFF; if (t > x && t < best) { best = t; *kind = p->tab[i] >> 14; } }
    if (p->first < 0 && (i16)x < p->left && (u16)p->left < best) { *kind = LEFT; return p->left; } if (best != 0xFFFF) return best; return (x / DEFTAB + 1) * DEFTAB;
}
typedef struct { u32 x, tab_x, stop; u8 kind; } Pen;    /* after a tab that is not a left one, the text goes to the left as it comes */
static u32 pen_x(Pen *q) { u32 v; if (q->kind == LEFT) return q->tab_x + q->x; v = q->tab_x + q->x; if (q->kind == RIGHT) return MAX(v, q->stop); return MAX(v, q->stop + q->x / 2); }
static void tab(Pen *q, Props *p) { u32 x = pen_x(q); u8 k; u16 t = next_tab(p, (u16)TWIPS(x), &k); q->stop = WIDE(t); q->kind = k; q->tab_x = k == LEFT ? q->stop : x; q->x = 0; }
static Props pr_;
u16 lay(Rec FAR *r)
{
    u16 n = 0, i = 0, k, left, len = r->len, run = 0, rl, brk, brk_run, brk_rl, wide, start_run; const u8 FAR *t = TEXT(r); Run FAR *q = RUNS(r); Look look, before; Pen pen, sp; u32 end, x, wid_brk; Face *f = NULL; u8 size = 0, stop, c; u16 asc, h, a, g; Line FAR *l; static u16 one;
    fmemcpy(&pr_, &r->p, sizeof pr_); room_r = TEXT_W() - pr_.right; if ((i16)room_r < pr_.left + 360) room_r = pr_.left + 360; end = WIDE(room_r) + 512; rl = r->nr ? q[0].n : 0; look = r->nr ? q[0].l : r->last; before = ~look;
    do {
        if (!rl && i < len) rl = q[++run].n; l = lines + n; l->from = i; pen.x = 0; pen.tab_x = WIDE((u16)(n ? pr_.left : first_at(&pr_))); pen.kind = LEFT; brk = 0; brk_run = run; brk_rl = rl; wid_brk = 0; x = 0; stop = 0; start_run = run; sp = pen;
        while (i < len && !stop) {
            if (!rl) { run++; rl = q[run].n; } look = q[run].l; if (look != before) { before = look; f = face_of(look); size = small_size(look); }
            c = t[i];
            if (c == 32) { x = pen_x(&pen); wide = f->wid[32]; do { pen.x += UMUL(wide, size); i++; rl--; } while (rl && i < len && t[i] == 32); if (brk != i - 1 || !brk) wid_brk = x; brk = i; brk_run = run; brk_rl = rl; if (i - l->from >= MAXLINE) stop = 1; continue; }        /* spaces may go over the edge */
            if (c == NEWLINE) { i++; rl--; wid_brk = pen_x(&pen); brk = 0; stop = 2; continue; }
            if (c == 9) { sp = pen; tab(&pen, &pr_); if (pen_x(&pen) > end && i > l->from) { pen = sp; wid_brk = brk == i ? wid_brk : pen_x(&pen); brk = 0; stop = 1; continue; } i++; rl--; wid_brk = pen_x(&pen); brk = i; brk_run = run; brk_rl = rl; continue; }
            left = MIN(rl, PIECE); k = h_word(t + i, left, f->wid, &one); if (!k) { k = 1; one = 0; }
            sp = pen; pen.x += UMUL(one, size);
            if (pen_x(&pen) > end || i + k - l->from > MAXLINE) {
                if (brk > l->from) { i = brk; run = brk_run; rl = brk_rl; look = q[run].l; before = ~look; stop = 1; continue; }
                pen = sp; for (;;) { sp = pen; pen.x += UMUL(f->wid[t[i]], size); if (i > l->from && pen_x(&pen) > end) { pen = sp; break; } i++; if (!--rl || i == len || i - l->from >= MAXLINE) break; }        /* a word longer than the line */
                if (rl && i < len) { stop = 1; wid_brk = pen_x(&pen); } continue;
            }
            i += k; rl -= k; if (t[i - 1] == '-' && i < len) { wid_brk = pen_x(&pen); brk = i; brk_run = run; brk_rl = rl; }
        }
        if (!stop) { x = pen_x(&pen); if (!len || t[len - 1] != 32) wid_brk = x; }
        l->to = i; l->wide = wid_brk; l->last = stop != 1;
        for (k = start_run, asc = a = 0, c = 0; ; k++) {        /* as high as the highest */
            Look v = r->nr ? q[k].l : r->last; Face *z = face_of(v); u8 s = SIZE(v); u16 up = (u16)(UMUL(z->asc + z->gap, s * 10) >> 11), dn = (u16)(UMUL(z->desc, s * 10) >> 11); if (FLAGS(v) & SUPER) up += s; if (FLAGS(v) & SUB) dn += s; asc = MAX(asc, up); a = MAX(a, dn); if (k >= run || !r->nr) break; if (k + 1 == run && rl == q[run].n) break;
        }
        h = asc + a; if (pr_.line != 240) { g = (u16)(UMUL(h, pr_.line) / 240); asc = asc + g > h ? asc + g - h : 0; h = g; } l->h = h; l->asc = asc; n++;
    } while ((i < len || stop == 2) && n < MAXLINES);
    return n;
}
u32 para_height(Rec FAR *r, u16 n) { u32 h = (u32)r->p.before + r->p.after; u16 i; for (i = 0; i < n; i++) h += lines[i].h; return h ? h : 1; }

static void settle(Rec FAR *r, Line FAR *l, u16 from, u16 to, u32 at, i16 *x)  /* text pushed to the left by its tab: where it begins is known only at its end */
{
    u16 a = l->from + from, b; Run FAR *q = RUNS(r); const u8 FAR *t = TEXT(r) + l->from; Look v; if (from < to) { while (a >= q->n) { a -= q->n; q++; } b = q->n - a; x[from] = TWIPS(at);
    for (; from < to; from++, b--) { if (!b) { q++; b = q->n; } v = q->l; at += UMUL(face_of(v)->wid[t[from]], small_size(v)); x[from + 1] = TWIPS(at); } }
}
void line_x(Rec FAR *r, Line FAR *l, u8 first, i16 *x)
{
    u16 i = 0, k, n = l->to - l->from, rl = 0, run = 0, from = 0, spaces = 0, end, w, gaps; const u8 FAR *t = TEXT(r) + l->from; Run FAR *q = RUNS(r); Pen pen; Face *f = NULL; u8 size = 0, c; i16 shift; i32 extra; Look look;
    fmemcpy(&pr_, &r->p, sizeof pr_); room_r = TEXT_W() - pr_.right; if ((i16)room_r < pr_.left + 360) room_r = pr_.left + 360;
    pen.x = 0; pen.tab_x = WIDE((u16)(first ? first_at(&pr_) : pr_.left)); pen.kind = LEFT; pen.stop = 0; x[0] = TWIPS(pen.tab_x);
    if (n) { for (k = l->from; k >= q[run].n; ) k -= q[run++].n; rl = q[run].n - k; look = q[run].l; f = face_of(look); size = small_size(look); }
    while (i < n) {
        if (!rl) { rl = q[++run].n; look = q[run].l; f = face_of(look); size = small_size(look); }
        c = t[i++]; rl--; if (c == 9) { if (pen.kind != LEFT) settle(r, l, from, i - 1, pen_x(&pen) - pen.x, x); tab(&pen, &pr_); from = i; } else pen.x += UMUL(f->wid[c], size);
        x[i] = TWIPS(pen_x(&pen));
    }
    if (pen.kind != LEFT) settle(r, l, from, n, pen_x(&pen) - pen.x, x);
    if (pr_.align == LEFT) return;
    extra = (i32)(i16)room_r - TWIPS(l->wide); if (extra <= 0) return;
    if (pr_.align != JUSTIFY) { shift = pr_.align == RIGHT ? (i16)extra : (i16)(extra / 2); for (i = 0; i <= n; i++) x[i] += shift; return; }
    if (l->last) return;
    for (end = n; end > from && t[end - 1] == 32; end--) ; for (i = from; i < end; i++) if (t[i] == 32) spaces++; if (!spaces) return;
    for (i = from, w = 0, gaps = 0; i <= n; i++) { x[i] += w; if (i < end && t[i] == 32) { gaps++; w = (u16)((u32)extra * gaps / spaces); } }
}
/* what is in from the edge as much as the item belongs to the item before it: the numbers go on after it */
u16 number_next(Seq *s, const Props *p, u16 at)  /* the number of a paragraph like that at that place, by those before it */
{
    Rec FAR *r; u16 n = 1; u8 lev = p->level; i16 in = p->left, side = p->right; while (at) {
        --at; r = s == &doc ? rec(at) : ent(s, at)->r; if (r->p.list == NO_LIST && in > 0 && r->p.left - (r->p.right - side) >= in && !r->p.style) continue;
        if (r->p.list == NO_LIST || r->p.level < lev) break; if (r->p.level == lev) { if (r->p.list != NUMBER) break; n++; }
    } return n;
}
u16 number_of(u16 p) { Props q; fmemcpy(&q, &rec(p)->p, sizeof q); return number_next(&doc, &q, p); }

/* ---- lines that were laid are kept: only what changed is laid again ---- */
#define KEPT 128
#define POOL 2000
static struct { u16 p, n, at; } kept[KEPT]; static u16 nkept, pool_n, last_k; static Line FAR *pool;
static u32 mix(u32 h, const u8 FAR *p, u16 n) { u16 a = (u16)h, b = (u16)(h >> 16); while (n--) { a = (u16)((a << 5 | a >> 11) ^ *p++); b += a; } return (u32)b << 16 | a; }
static void mark_lines(Rec FAR *r, u16 n)       /* a number for each that is another if it looks different */
{
    u16 i, k = 0, e, a, b, m; Run FAR *q = RUNS(r); u32 h0 = mix(1, (u8 FAR *)&r->p, sizeof(Props) - 2 * TABS + 2 * r->p.ntabs), h; if (!r->nr) h0 = mix(h0, (u8 FAR *)&r->last, 4); e = r->nr ? q[0].n : 0;
    for (i = 0; i < n; i++) { Line FAR *l = lines + i; h = h0 + (i ? 0 : 77); a = l->from; b = l->to; h = mix(h, TEXT(r) + a, b - a); h = mix(h, (u8 FAR *)&l->asc, 9); while (a < b) { while (a >= e) e += q[++k].n; m = MIN(b, e) - a; h = mix(h, (u8 FAR *)&q[k].l, 4); h = mix(h, (u8 FAR *)&m, 2); a += m; } l->id = h; }
}
Line FAR *lines_of(u16 p, u16 *n)
{
    u16 i, k; Rec FAR *r; if (last_k < nkept && kept[last_k].p == p) { *n = kept[last_k].n; return pool + kept[last_k].at; }
    for (i = 0; i < nkept; i++) if (kept[i].p == p) { last_k = i; *n = kept[i].n; return pool + kept[i].at; }
    r = rec(p); k = lay(r); mark_lines(r, k); if (!ent(&doc, p)->h) set_height(p, para_height(r, k)); *n = k; if (k > POOL || (!pool && !(pool = (Line FAR *)mem_big(POOL * sizeof(Line))))) return lines;
    if (pool_n + k > POOL || nkept == KEPT) nkept = pool_n = 0; fmemcpy(pool + pool_n, lines, k * sizeof(Line)); last_k = nkept; kept[nkept].p = p; kept[nkept].n = k; kept[nkept++].at = pool_n; pool_n += k; return pool + pool_n - k;
}
u8 lay_sync(void)                               /* the document has changed */
{
    u16 i, o, f, n, was; w_close(); f = dirty_from; n = dirty_n; was = dirty_was; if (!n && !was) return 0; dirty_from = dirty_n = dirty_was = 0;
    for (i = o = 0; i < nkept; i++) if (kept[i].p < f || kept[i].p >= f + was) { kept[o] = kept[i]; if (kept[i].p >= f) kept[o].p += n - was; o++; } nkept = o; for (i = f; i < f + n; i++) set_height(i, 0); page_again(f, n, was); return 1;
}

/* ---- pages ---- */
static u16 at_p; static u32 used_;
static u16 old_n, old_ok, old_i; static i16 old_d;      /* pages from npages (old_i at least) to old_n are those from before the change: their paragraphs moved by old_d, and are the same from old_ok on */
static u8 turn(u16 p, u16 line)                 /* 1: from there on all is as before */
{
    u16 i; used_ = 0; if (npages < old_n && npages >= old_i && p >= old_ok && pages[npages].line == line && (u16)(pages[npages].p + old_d) == p) { for (i = npages; i < old_n; i++) pages[i].p += old_d; npages = old_n; old_n = 0; return paged = 1; }
    if (npages < MAXPAGES) { pages[npages].p = p; pages[npages].line = line; npages++; } return 0;
}
void page_again(u16 from, u16 n, u16 was)
{
    u16 i, k = npages; if (paged) { old_n = npages; old_d = 0; old_ok = old_i = 0; } else if (old_n && old_ok > from) old_ok = old_ok >= from + was ? old_ok - was + n : from + n; if (old_n) { if (!paged) old_i = MAX(old_i, k); old_d += n - was; old_ok = MAX(old_ok, from + n); }
    paged = 0; i = k ? page_of(from, 0) : 0; i = i > 2 ? i - 2 : 0; while (i && pages[i].line) i--; if (!i || !k) { npages = 0; at_p = 0; if (old_n) npages = 1; else turn(0, 0); used_ = 0; return; } npages = i + 1; at_p = pages[i].p; used_ = 0;       /* from two pages before, where what is kept together may begin, or the last one that begins with a paragraph */
}
void page_all_again(void) { npages = old_n = 0; paged = 0; at_p = 0; turn(0, 0); nkept = pool_n = 0; }
u8 page_some(u16 paras)
{
    u32 full_ = TEXT_H(), h; Rec FAR *r; u16 n, i, j; Ent FAR *e; if (paged) return 0;
    for (; paras && at_p < doc.count; paras--, at_p++) {
        e = ent(&doc, at_p); r = e->r; if (at_p == w_p) { r = rec(at_p); e = ent(&doc, at_p); }
        n = 0; if (!e->h) { n = lay(r); set_height(at_p, para_height(r, n)); } h = ent(&doc, at_p)->h;
        if (r->p.flags & PAGE_BEFORE && (used_ || at_p) && !(pages[npages - 1].p == at_p && !pages[npages - 1].line)) if (turn(at_p, 0)) return 0;
        if (used_ + h - r->p.after <= full_) { used_ += h; continue; }
        if (!n) n = lay(r); used_ += r->p.before;
        for (i = 0; i < n; i++) {
            if (used_ + lines[i].h > full_ && (used_ > r->p.before || i)) {
                j = i; if (n > 1) { if (j == 1) j = 0; else if (j == n - 1 && j > 1) j = n - 2 > 1 ? n - 2 : j; }      /* no line of a paragraph alone */
                if (pages[npages - 1].p == at_p && j <= pages[npages - 1].line && pages[npages - 1].line) j = i; if (!j && pages[npages - 1].p == at_p && !pages[npages - 1].line) j = i;
                if (!j) { u16 b = at_p; while (b && b - 1 > pages[npages - 1].p && ent(&doc, b - 1)->r->p.flags & KEEP_NEXT) b--; if (b && b < at_p && b - 1 == pages[npages - 1].p && ent(&doc, b - 1)->r->p.flags & KEEP_NEXT) b = at_p; if (turn(b, 0)) return 0;       /* more than a page of them: not kept */ if (b < at_p) { at_p = b - 1; goto next; } }
                else if (turn(at_p, j)) return 0;
                i = j; if (!j) used_ = r->p.before;
            }
            used_ += lines[i].h;
        }
        used_ += r->p.after;
next:   ;
    }
    return !(paged = at_p >= doc.count);
}
u16 page_of(u16 p, u16 line)
{
    u16 a = 0, b = npages, m; while (b - a > 1) { m = (a + b) / 2; if (pages[m].p < p || (pages[m].p == p && pages[m].line <= line)) a = m; else b = m; } return a;
}

/* ---- a page ---- */
i16 marker_at(const Props FAR *p) { i16 a = p->left + p->first; return a > 0 ? a : 0; }
Look marker_look(Rec FAR *r) { Look l = r->nr ? RUNS(r)[0].l : r->last; FLAGS(l) &= BOLD | ITALIC; return l; }
u8 marker(u16 p, char *s)
{
    u8 k = rec(p)->p.list, n = 0; u16 v; char b[6]; if (k == NO_LIST) return 0; if (k == BULLET) { s[0] = (char)149; return 1; } v = number_of(p); do { b[n++] = '0' + v % 10; v /= 10; } while (v); for (k = 0; k < n; k++) s[k] = b[n - 1 - k]; s[n] = '.'; return n + 1;
}
static i16 xs[MAXLINE + 4];
static i16 marks(const char *s, u16 n, Look l, i16 x) { u32 v = 0; u16 i; Face *f = face_of(l); xs[0] = x; for (i = 0; i < n; i++) { v += UMUL(f->wid[(u8)s[i]], small_size(l)); xs[i + 1] = x + TWIPS(v); } return xs[n]; }
static void around(const char *s, u16 n, i16 y, Out out)        /* what goes above or below: left, centre and right */
{
    static char b[200]; char t[44]; u8 at = 0, k = 0; Look l = plain_look; i16 w; for (;;) {
        if (*s && !(*s == '&' && s[1]) && k < 150) { b[k++] = *s++; continue; }
        if (*s && s[1] && k < 150) {
            char c = s[1]; s += 2; if (c == '&') { b[k++] = '&'; continue; } if (c == 'p' || c == 'n') { u16 v = c == 'p' ? n + 1 : npages; u8 d = 0; do { t[d++] = '0' + v % 10; v /= 10; } while (v); while (d) b[k++] = t[--d]; continue; }
            if (c == 'f' || c == 'd' || c == 't') { t[0] = 0; stamp(c, t); { char *q = t; while (*q) b[k++] = *q++; } continue; }
            if (c != 'l' && c != 'c' && c != 'r') { b[k++] = '&'; b[k++] = c; continue; }
            if (k) goto flush; at = c == 'c' ? 1 : c == 'r' ? 2 : 0; continue;
flush:      w = marks(b, k, l, 0); marks(b, k, l, page.left + (at ? (i16)(TEXT_W() - w) / (at == 1 ? 2 : 1) : 0)); out((u8 FAR *)b, k, l, xs, y); k = 0; at = c == 'c' ? 1 : c == 'r' ? 2 : 0; continue;
        }
        if (k) { w = marks(b, k, l, 0); marks(b, k, l, page.left + (at ? (i16)(TEXT_W() - w) / (at == 1 ? 2 : 1) : 0)); out((u8 FAR *)b, k, l, xs, y); } return;
    }
}
void page_out(u16 n, Out out)
{
    u16 p = pages[n].p, i = pages[n].line, k, m, a, b, r_, end_p = n + 1 < npages ? pages[n + 1].p : doc.count, end_i = n + 1 < npages ? pages[n + 1].line : 0; i16 y = page.top; Rec FAR *r; Run FAR *q; char s[8]; const u8 FAR *t;
    if (page.head[0]) around(page.head, n, MAX(page.top / 2, 300), out); if (page.foot[0]) around(page.foot, n, page.h - MAX(page.bottom / 2, 300), out);
    for (; p < end_p || (p == end_p && end_i); p++, i = 0) {
        r = rec(p); m = lay(r); if (!i) y += r->p.before;
        for (; i < m && !(p == end_p && i >= end_i); y += lines[i].h, i++) {
            Line FAR *l = lines + i; i16 at = y + l->asc; if (!i && r->p.list && (k = marker(p, s)) != 0) { marks(s, k, marker_look(r), page.left + marker_at(&r->p)); out((u8 FAR *)s, k, marker_look(r), xs, at); r = rec(p); }
            line_x(r, l, !i, xs); for (k = 0; k <= l->to - l->from; k++) xs[k] += page.left; t = TEXT(r); q = RUNS(r); a = l->from; for (r_ = q->n; r->nr && a >= r_ && a < r->len; r_ += q->n) q++;
            while (a < l->to) { b = MIN(l->to, r_); for (k = a; k < b && t[k] != 9 && t[k] != NEWLINE; k++) ; if (k > a) out(t + a, k - a, q->l, xs + (a - l->from), at); a = k < b ? k + 1 : k; if (a >= r_ && a < l->to) { q++; r_ += q->n; } }
        }
        if (p == end_p) return; y += r->p.after;
    }
}
