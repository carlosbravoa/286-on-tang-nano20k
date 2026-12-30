/* host.c - the document of Folio on Linux, for the tests in Python.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>
#include "../text.h"
#include "../lay.h"
#include "../file.h"
static u32 used, limit = 60000000;
void FAR *mem_big(u16 n) { u32 *p; if (used + n > limit || !(p = malloc(n + 8u))) return NULL; *p = n; used += n; return p + 2; }
void mem_free(void FAR *p) { if (p) { used -= ((u32 *)p)[-2]; free((u32 *)p - 2); } }
u32 mem_left(void) { return limit - used; }
void t_limit(u32 n) { limit = n; }
void t_start(void) { if (!w) doc_begin(); if (!nfonts) { font_of("Times New Roman"); font_of("Arial"); font_of("Courier New"); plain_look = LOOK(0, 24, 0, 0); } doc_new(); }
u32 t_used(void) { return used; }
u16 t_length(u16 p) { return len_of(p); }
u16 t_count(void) { return doc.count; }
/* a paragraph: its length, the characters, a look for each, the properties */
u16 t_para(u16 p, u8 *text, u32 *look, u8 *props, u32 *last)
{
    Rec *r = rec(p); u16 k, i = 0, j; Run *q = RUNS(r); memcpy(text, TEXT(r), r->len); memcpy(props, &r->p, sizeof(Props)); *last = r->last;
    for (k = 0; k < r->nr; k++) { if (!q[k].n || (k && q[k].l == q[k - 1].l)) return 0xFFFF; for (j = 0; j < q[k].n; j++) look[i++] = q[k].l; }
    return i == r->len ? i : 0xFFFE;
}
static u16 b_[2]; static Pos P(u32 v) { Pos p; p.p = v >> 16; p.i = (u16)v; return p; }
#define U(o) ((u32)(o).p << 16 | (o).i)
void t_step(u8 kind, u32 at) { step(kind, P(at)); } void t_done(u32 at) { step_done(P(at)); }
u32 t_insert(u32 at, u8 *s, u32 n, u32 l) { Pos p = do_insert(P(at), s, n, l); return U(p); }
u32 t_delete(u32 a, u32 b) { Pos p = do_delete(P(a), P(b)); return U(p); }
void t_look(u32 a, u32 b, u32 mask, u32 be) { do_look(P(a), P(b), mask, be); }
static i16 v_; static void left_(Props *p) { p->left = v_; } static void align_(Props *p) { p->align = (u8)v_; }
void t_props(u16 a, u16 b, int what, int v) { v_ = (i16)v; do_props(a, b, what ? align_ : left_); }
u32 t_undo(u8 again) { Pos p; if (!undo(&p, again)) return 0xFFFFFFFF; return U(p); }
u32 t_paste(u32 at, u32 a, u32 b)               /* a copy of a part of the document */
{
    Seq s; u16 p, k, i, x, y; Pos f = P(a), t = P(b), e; memset(&s, 0, sizeof s); b_begin(&s);
    for (p = f.p; p <= t.p; p++) { Rec *r = ent(&doc, p)->r; Run *q = RUNS(r); for (k = i = 0; k < r->nr; k++) { x = MAX(i, p == f.p ? f.i : 0); i += q[k].n; y = MIN(i, p == t.p ? t.i : r->len); if (y > x) b_text(TEXT(r) + x, y - x, q[k].l); } b_para(&r->p, r->last); }
    e = do_paste(P(at), &s); return U(e);
}
u32 t_find(u32 at, char *s, u8 how, u8 back) { Pos p = P(at); return find(&p, s, how, back) ? U(p) : 0xFFFFFFFF; }
u8 t_full(void) { u8 f = full; full = 0; return f; }
void t_dirty(u16 *o) { o[0] = dirty_from; o[1] = dirty_n; o[2] = dirty_was; dirty_from = dirty_n = dirty_was = 0; (void)b_; }

/* ---- layout, with the fonts in font_dir: name-style.ttf, style 0 to 3 ---- */
static char dir_[200];
void t_fonts(char *d) { strcpy(dir_, d); }
u32 font_table(u8 font, u8 style, const char *tag, u32 at, void FAR *to, u16 n)
{
    char b[300]; FILE *f; u8 h[16]; u16 k, c; u32 o = 0, z = 0; sprintf(b, "%s/%s-%d.ttf", dir_, fonts[font], style); if (!(f = fopen(b, "rb"))) { sprintf(b, "%s/%s-0.ttf", dir_, fonts[font]); if (!(f = fopen(b, "rb"))) return 0; }      /* as Windows makes them */
    if (fread(h, 1, 12, f) != 12) h[5] = 0; c = h[4] << 8 | h[5]; for (k = 0; k < c && fread(h, 1, 16, f) == 16; k++) if (tag && !memcmp(h, tag, 4)) { o = h[8] << 24 | h[9] << 16 | h[10] << 8 | h[11]; z = h[12] << 24 | h[13] << 16 | h[14] << 8 | h[15]; }
    if (!tag) { o = 0; fseek(f, 0, SEEK_END); z = ftell(f); } k = 0; if (z > at) { if (n > z - at) n = z - at; fseek(f, o + at, SEEK_SET); k = fread(to, 1, n, f); } fclose(f); return k;
}
void font_plain(u8 font, u8 style, Face *f) { u16 i; (void)font; (void)style; f->asc = 1800; f->desc = 500; f->gap = 0; for (i = 0; i < 256; i++) f->wid[i] = 1000; }
u16 t_wid(u8 font, u8 style, u16 *w, u16 *m) { Face *f = face_of(LOOK(font, 24, style, 0)); memcpy(w, f->wid, 512); m[0] = f->asc; m[1] = f->desc; m[2] = f->gap; return f->ok; }
void t_page(u16 *v) { if (!lines) lay_begin(); memcpy(&page, v, 12); forget_heights(); page_all_again(); }
u16 t_lay(u16 p, u32 *o, i16 *x) { Rec *r = rec(p); u16 n = lay(r), i; for (i = 0; i < n; i++) { o[i * 6] = lines[i].from; o[i * 6 + 1] = lines[i].to; o[i * 6 + 2] = lines[i].asc; o[i * 6 + 3] = lines[i].h; o[i * 6 + 4] = lines[i].wide; o[i * 6 + 5] = lines[i].last; line_x(r, lines + i, !i, x); x += lines[i].to - lines[i].from + 1; } o[n * 6] = para_height(r, n); return n; }
void t_set(u16 p, u8 *props) { Rec *r = rec(p); memcpy(&r->p, props, sizeof(Props)); }
u16 t_pages(u16 *o, int from) { u16 i; if (from >= 0) page_again(from, 0, 0); else page_all_again(); while (page_some(7)) ; for (i = 0; i < npages; i++) { o[i * 2] = pages[i].p; o[i * 2 + 1] = pages[i].line; } return npages; }
u8 t_font(char *s) { return font_of(s); }

/* ---- files ---- */
static FILE *in_, *out_; u32 file_size; u16 file_read(void *to, u16 n) { return (u16)fread(to, 1, n, in_); } void file_seek(u32 to) { fseek(in_, to, SEEK_SET); }
u8 file_write(const void *p, u16 n) { return fwrite(p, 1, n, out_) == n; } void file_back(u32 to) { fseek(out_, to, SEEK_SET); } u8 working(u16 d, u16 a) { (void)d; (void)a; return 0; }
static char name_[40] = "test"; void t_name(char *s) { strcpy(name_, s); }
void stamp(char c, char *s) { strcpy(s, c == 'f' ? name_ : c == 'd' ? "30/12/2026" : "12:00"); }
int t_load(char *f) { static Seq s; int e; if (!lines) lay_begin(); in_ = fopen(f, "rb"); if (!in_) return 99; fseek(in_, 0, SEEK_END); file_size = ftell(in_); memset(&s, 0, sizeof s); { char *x = strrchr(f, '.'); e = load(&s, x && !strcasecmp(x, ".md") ? AS_MD : AS_TXT); } fclose(in_); if (!e) { doc_new(); doc_take(&s); page_all_again(); } return e; }
int t_save(char *f, int as) { int e; out_ = fopen(f, "wb"); if (!out_) return 99; if (!lines) lay_begin(); e = save(as); fclose(out_); return e; }
u8 t_lost(void) { return lost; } void t_paper(u16 *v, char *h, char *f) { memcpy(v, &page, 12); strcpy(h, page.head); strcpy(f, page.foot); }
void t_paper_to(u16 *v, char *h, char *f) { if (!lines) lay_begin(); memcpy(&page, v, 12); strcpy(page.head, h); strcpy(page.foot, f); forget_heights(); page_all_again(); }
char *t_fontname(u8 i) { return i < nfonts ? fonts[i] : ""; } u32 t_colour(u8 i) { return colours[i]; } u8 t_colour_of(u32 c) { return colour_of(c); }

u8 t_sync(void) { return lay_sync(); } u16 t_some(u16 n) { return page_some(n); }
static Start was_[MAXPAGES]; void t_was(u16 *o, u16 n) { memcpy(o, was_, n * sizeof(Start)); }
/* everything that is kept against the same made anew: 0 if it is the same */
int t_same(void)
{
    Start *o = was_; u16 n, m, k, i, p; Line *l, *c; while (page_some(3)) ; n = npages; memcpy(o, pages, n * sizeof(Start)); for (p = 0; p < doc.count; p++) { u32 h; l = lines_of(p, &k); c = malloc(k * sizeof(Line) + 1); memcpy(c, l, k * sizeof(Line)); m = lay(rec(p)); h = para_height(rec(p), m); if (m != k) return 1; for (i = 0; i < m; i++) if (c[i].from != lines[i].from || c[i].to != lines[i].to || c[i].h != lines[i].h || c[i].wide != lines[i].wide) return 2; free(c); if (ent(&doc, p)->h != h) return 3; }
    page_all_again(); while (page_some(100)) ; if (n != npages) return 4; for (i = 0; i < n; i++) if (o[i].p != pages[i].p || o[i].line != pages[i].line) return 5; return 0;
}
u32 t_id(u16 p, u16 i) { u16 n; Line *l = lines_of(p, &n); return i < n ? l[i].id : 0; }
void t_fresh(void) { doc_new(); faces_forget(); nfonts = ncolours = 0; font_of("Times New Roman"); font_of("Arial"); font_of("Courier New"); plain_look = LOOK(0, 24, 0, 0); doc_new(); page.w = 11906; page.h = 16838; page.left = page.right = page.top = page.bottom = 1440; page.head[0] = page.foot[0] = 0; }      /* as the window does before it opens a file */
u8 t_fits(void) { return md_fits(); }
