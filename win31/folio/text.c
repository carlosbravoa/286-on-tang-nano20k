/* text.c - the document: paragraphs in memory, what is done to them, and undoing it
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A paragraph is one piece of memory (Rec): how it is, its runs of one look, its characters.  It is never changed in its place:
   it is copied to w, changed there, and a new one takes its place; undoing puts the old one back.  So a step costs what its
   paragraphs cost, and typing touches one. */
#include "text.h"

char fonts[FONTS][32]; u8 nfonts; u32 colours[COLOURS]; u8 ncolours;
u8 changed, full; u16 dirty_from, dirty_n, dirty_was;
const Shape st_[STYLES] = { { 0, 0, 0, 0 }, { 32, 1, 240, 80 }, { 28, 1, 200, 60 }, { 24, 1, 160, 60 }, { 44, 1, 0, 240 } };
const Props plain = { 0, 0, 0, 0, 0, 240, LEFT, NORMAL, NO_LIST, 0, 0, 0, { 0 } }; Look plain_look;

static u8 same_name(const char *a, const char *b) { while (*a && lower[(u8)*a] == lower[(u8)*b]) { a++; b++; } return *a == *b; }
u8 font_of(const char *name)
{
    u8 i; char b[32]; strncpy(b, name, 31); b[31] = 0; if (!b[0]) return 0; for (i = 0; i < nfonts; i++) if (same_name(fonts[i], b)) return i;
    if (nfonts == FONTS) return 0; strcpy(fonts[nfonts], b); return nfonts++;
}
u8 colour_of(u32 rgb) { u8 i; if (!rgb) return 0; for (i = 1; i < ncolours; i++) if (colours[i] == rgb) return i; if (!ncolours) ncolours = 1; if (ncolours == COLOURS) return 0; colours[ncolours] = rgb; return ncolours++; }

/* ---- memory: blocks of nearly 64 KB, cut into pieces of 16 bytes and more.  What is given back waits in a list of its size ---- */
#ifdef HOST
#define BLOCKS 1000
#else
#define BLOCKS 100
#endif
#define BINS 130
#define BLOCK 65520u
typedef struct Free { struct Free FAR *next; } Free;
static u8 FAR *blk[BLOCKS]; static u16 nblk, blk_at; static Free FAR *bin[BINS + 1];
#define HEAD 4                                  /* before a piece: its size in 16 bytes, so that they stay where a word is whole */
static void back(void FAR *p) { u16 k; Free FAR *f = (Free FAR *)p; k = *(u16 FAR *)((u8 FAR *)p - HEAD); if (k > BINS) k = BINS; f->next = bin[k]; bin[k] = f; }
static u8 fixed_;                               /* undoing: no step may go, and there is some more memory for it */
static void FAR *take_(u16 n)
{
    u16 k = (n + HEAD + 15) >> 4, b, m; u8 FAR *p; Free FAR *f, FAR * FAR *q; if (k < 1) k = 1;
    for (b = k; b < BINS && b < k + 3; b++) if ((f = bin[b]) != NULL) { bin[b] = f->next; return f; }
    if (k >= BINS) for (q = &bin[BINS]; (f = *q) != NULL; q = &f->next) { m = *(u16 FAR *)((u8 FAR *)f - HEAD); if (m >= k && m - k <= k / 4) { *q = f->next; return f; } }
    if (!nblk || blk_at + ((u32)k << 4) > BLOCK) {
        u16 left = nblk ? (BLOCK - blk_at) >> 4 : 0; if (k > BLOCK >> 4) return NULL;
        for (b = k + 3; b < BINS; b++) if ((f = bin[b]) != NULL) { bin[b] = f->next; p = (u8 FAR *)f - HEAD; m = b - k; *(u16 FAR *)p = k; *(u16 FAR *)(p + (k << 4)) = m; back(p + (k << 4) + HEAD); return f; }        /* cut a larger one */
        for (q = &bin[BINS]; (f = *q) != NULL; q = &f->next) { p = (u8 FAR *)f - HEAD; m = *(u16 FAR *)p; if (m > k) { *q = f->next; *(u16 FAR *)p = k; *(u16 FAR *)(p + (k << 4)) = m - k; back(p + (k << 4) + HEAD); return f; } }
        if (nblk == BLOCKS || mem_left() < (fixed_ ? 60000ul : 200000ul) || !(p = (u8 FAR *)mem_big(BLOCK))) return NULL;
        if (left) { u8 FAR *o = blk[nblk - 1] + blk_at; *(u16 FAR *)o = left; back(o + HEAD); }
        blk[nblk++] = p; blk_at = 0;
    }
    p = blk[nblk - 1] + blk_at; blk_at += k << 4; *(u16 FAR *)p = k; return p + HEAD;
}
static u32 pieces; static u8 less(void);
void FAR *take(u16 n) { void FAR *p; while (!(p = take_(n)) && less()) ; if (p) pieces++; return p; }        /* rather than nothing, the oldest steps are forgotten */
void give(void FAR *p) { if (!p) return; back(p); if (!--pieces) { while (nblk) mem_free(blk[--nblk]); memset(bin, 0, sizeof bin); } }   /* when nothing is left, all of it goes back to Windows */

/* ---- a sequence of paragraphs: chunks of up to 1000 ---- */
Seq doc;
static u8 where(Seq *s, u16 p, u16 *i) { u8 c = 0; while (c + 1 < s->nch && p >= s->n[c]) p -= s->n[c++]; *i = p; return c; }
Ent FAR *ent(Seq *s, u16 p) { u16 i; u8 c = where(s, p, &i); return s->ch[c] + i; }
static u8 seq_put(Seq *s, u16 p, Rec FAR *r)    /* one more, before p */
{
    u16 i; u8 c, k; Ent FAR *e;
    if (s->count >= MAXPARAS) return 0;
    if (!s->nch) { if (!(s->ch[0] = (Ent FAR *)take(CHUNK * sizeof(Ent)))) return 0; s->n[0] = 0; s->h[0] = 0; s->nch = 1; }
    c = where(s, p, &i);
    if (s->n[c] == CHUNK) {                     /* full: cut in two, or go on in an empty one if it is the last place */
        u16 half = i == CHUNK ? CHUNK : CHUNK / 2, j; u32 h = 0; if (s->nch == CHUNKS || !(e = (Ent FAR *)take(CHUNK * sizeof(Ent)))) return 0;
        for (k = (u8)s->nch; k > c + 1; k--) { s->ch[k] = s->ch[k - 1]; s->n[k] = s->n[k - 1]; s->h[k] = s->h[k - 1]; } s->nch++;
        fmemcpy(e, s->ch[c] + half, (CHUNK - half) * sizeof(Ent)); for (j = half; j < CHUNK; j++) h += s->ch[c][j].h;
        s->ch[c + 1] = e; s->n[c + 1] = CHUNK - half; s->h[c + 1] = h; s->n[c] = half; s->h[c] -= h; if (i > half || half == CHUNK) { c++; i -= half; }
    }
    e = s->ch[c] + i; fmemmove(e + 1, e, (s->n[c] - i) * sizeof(Ent)); e->r = r; e->h = 0; s->n[c]++; s->count++; return 1;
}
static Rec FAR *seq_cut(Seq *s, u16 p)
{
    u16 i; u8 c = where(s, p, &i); Ent FAR *e = s->ch[c] + i; Rec FAR *r = e->r;
    s->h[c] -= e->h; s->n[c]--; s->count--; fmemmove(e, e + 1, (s->n[c] - i) * sizeof(Ent));
    if (!s->n[c] && s->nch > 1) { give(s->ch[c]); s->nch--; for (; c < s->nch; c++) { s->ch[c] = s->ch[c + 1]; s->n[c] = s->n[c + 1]; s->h[c] = s->h[c + 1]; } }
    return r;
}
void seq_free(Seq *s) { u16 c, i; for (c = 0; c < s->nch; c++) { for (i = 0; i < s->n[c]; i++) give(s->ch[c][i].r); give(s->ch[c]); } s->nch = s->count = 0; }
void set_height(u16 p, u32 h) { u16 i; u8 c = where(&doc, p, &i); Ent FAR *e = doc.ch[c] + i; doc.h[c] += h - e->h; e->h = h; }
void forget_heights(void) { u16 c, i; for (c = 0; c < doc.nch; c++) { for (i = 0; i < doc.n[c]; i++) doc.ch[c][i].h = 0; doc.h[c] = 0; } }
u32 y_of(u16 p) { u16 i, k; u8 c, j; u32 y = 0; Ent FAR *e; if (p >= doc.count) return total_height(); c = where(&doc, p, &i); for (j = 0; j < c; j++) y += doc.h[j]; e = doc.ch[c]; for (k = 0; k < i; k++, e++) y += e->h; return y; }
u32 total_height(void) { u8 c; u32 y = 0; for (c = 0; c < doc.nch; c++) y += doc.h[c]; return y; }
u16 para_at(u32 y, u32 *top)
{
    u8 c = 0; u16 p = 0, i; u32 t = 0; Ent FAR *e; while (c + 1 < doc.nch && y >= t + doc.h[c]) { t += doc.h[c]; p += doc.n[c++]; }
    for (e = doc.ch[c], i = 0; i + 1 < doc.n[c] && y >= t + e->h; i++, e++) t += e->h; *top = t; return p + i;
}

/* ---- the paragraph that is being changed ---- */
Work FAR *w; u16 w_p = NOBODY; static u8 w_dirty; static u16 now_step = 1;
static void put_new(u16 p, Rec FAR *r);
static Rec FAR *make(u16 from, u16 to, const Props FAR *p)      /* a paragraph from a part of w */
{
    u16 k, i = 0, nr = 0, a, b, j; Run FAR *q; Rec FAR *r; static Rec FAR *z; Run FAR *o;
    for (k = 0; k < w->r.nr; k++) { a = i; i += w->run[k].n; if (i > from && a < to) nr++; }
    if (!(r = (Rec FAR *)take(sizeof(Rec) + nr * sizeof(Run) + (to - from)))) { full = 1; return NULL; }
    z = r; r->step = now_step; r->len = to - from; r->nr = nr; r->last = w->r.last; fmemcpy(&r->p, p, sizeof(Props)); o = RUNS(r);
    for (i = 0, k = 0; k < w->r.nr; k++) { q = w->run + k; a = i; i += q->n; if (i > from && a < to) { j = MAX(a, from); b = MIN(i, to); o->n = b - j; o->l = q->l; o++; if (from == to) break; } }
    if (from == to && w->r.len) for (i = 0, k = 0; k < w->r.nr; k++) { q = w->run + k; i += q->n; if (i >= from) { r->last = q->l; break; } }
    fmemcpy(TEXT(r), w->text + from, to - from); return z;
}
void w_close(void)
{
    Rec FAR *r; u16 p = w_p; w_p = NOBODY; if (p == NOBODY || !w_dirty) return; w_dirty = 0;
    if ((r = make(0, w->r.len, &w->r.p)) != NULL) put_new(p, r);
}
static void load(Rec FAR *r) { fmemcpy(&w->r, r, sizeof(Rec)); fmemcpy(w->run, RUNS(r), r->nr * sizeof(Run)); fmemcpy(w->text, TEXT(r), r->len); }
void w_open(u16 p) { if (w_p == p) return; w_close(); load(ent(&doc, p)->r); w_p = p; w_dirty = 0; }
Rec FAR *rec(u16 p) { if (p == w_p) { w_close(); } return ent(&doc, p)->r; }
u16 len_of(u16 p) { return p == w_p ? w->r.len : ent(&doc, p)->r->len; }

static u16 cut_run(u16 at)                      /* a run begins there: its number */
{
    u16 k, i = 0; Run FAR *q;
    for (k = 0, q = w->run; k < w->r.nr && i < at; k++, q++) {
        if (i + q->n > at) { fmemmove(q + 1, q, (w->r.nr - k) * sizeof(Run)); q[1].n = i + q->n - at; q->n = at - i; w->r.nr++; return k + 1; }
        i += q->n;
    }
    return k;
}
static void tidy(void)                          /* no empty runs, nor two that are the same */
{
    u16 k, o = 0; Run FAR *q = w->run;
    for (k = 0; k < w->r.nr; k++) if (q[k].n) { if (o && q[o - 1].l == q[k].l) q[o - 1].n += q[k].n; else { if (o != k) q[o] = q[k]; o++; } }
    w->r.nr = o;
}
static void touch(void) { w_dirty = 1; changed = 1; }
u8 w_ins(u16 at, const u8 FAR *s, u16 n, Look l)
{
    u16 k, i = 0; Run FAR *q; if (!n) return 1; if (w->r.len + (u32)n > MAXTEXT || w->r.nr + 2 > MAXRUNS) { full = 1; return 0; }
    touch(); fmemmove(w->text + at + n, w->text + at, w->r.len - at); fmemcpy(w->text + at, s, n); w->r.len += n;
    for (k = 0, q = w->run; k < w->r.nr; k++, q++) { if (at >= i && at <= i + q->n && q->l == l) { q->n += n; return 1; } i += q->n; if (i > at) break; }
    k = cut_run(at); q = w->run + k; fmemmove(q + 1, q, (w->r.nr - k) * sizeof(Run)); q->n = n; q->l = l; w->r.nr++; tidy(); return 1;
}
void w_del(u16 at, u16 n)
{
    u16 k, i = 0, a, b; Run FAR *q; if (!n) return; touch(); if (n == w->r.len) w->r.last = w->run[0].l;
    fmemmove(w->text + at, w->text + at + n, w->r.len - at - n); w->r.len -= n;
    for (k = 0, q = w->run; k < w->r.nr; k++, q++) { a = MAX(i, at); i += q->n; b = MIN(i, at + n); if (b > a) q->n -= b - a; } tidy();
}
void w_look(u16 from, u16 to, Look mask, Look be)
{
    u16 a, b; if (from == to || w->r.nr + 2 > MAXRUNS) return; a = cut_run(from); b = cut_run(to); touch(); for (; a < b; a++) w->run[a].l = (w->run[a].l & ~mask) | be; tidy();
}
Look look_at(u16 p, u16 i, u8 left)
{
    Rec FAR *r; Run FAR *q; u16 k, n, a = 0; if (p == w_p) { r = &w->r; q = w->run; } else { r = ent(&doc, p)->r; q = RUNS(r); }
    n = r->nr; if (!n) return r->last; if (left && i) i--; for (k = 0; k + 1 < n; k++) { a += q[k].n; if (i < a) break; } return q[k].l;
}

/* ---- undoing ---- */
#define ENTRIES 2500
#define STEPS 400
#define MANY 1000                               /* in one entry */
typedef struct { u16 a, n, m, pad; void FAR *old; } Entry;      /* n paragraphs from a on became m; old: the n, or a list of them */
typedef struct { u16 first, n; Pos before, after; u8 kind; } Step;
static Entry FAR *en; static u16 nen; static Step FAR *st; static u16 nst, at_st; static u8 open_, taught;   /* nst steps, at_st of them done */

static void drop(Entry FAR *e) { u16 i; if (e->n == 1) give(e->old); else if (e->n) { Rec FAR * FAR *l = (Rec FAR * FAR *)e->old; for (i = 0; i < e->n; i++) give(l[i]); give(l); } }
static void forget_first(void)
{
    u16 i, k; if (!nst) return; k = st[0].n; for (i = 0; i < k; i++) drop(en + i);
    fmemmove(en, en + k, (nen - k) * sizeof(Entry)); nen -= k; nst--; if (at_st) at_st--; fmemmove(st, st + 1, nst * sizeof(Step)); for (i = 0; i < nst; i++) st[i].first -= k;
}
static u8 less(void) { if (fixed_ || at_st < 2 || nst < 2) return 0; forget_first(); return 1; }
static void forget_redo(void) { while (nst > at_st) { nst--; while (nen > st[nst].first) drop(en + --nen); } }
void undo_forget(void) { while (nst) forget_first(); at_st = 0; open_ = 0; now_step++; }
u8 can_undo(u8 again) { return again ? at_st < nst : at_st > 0; }
static u8 ready(void) { if (!en) { en = (Entry FAR *)mem_big(ENTRIES * sizeof(Entry)); st = (Step FAR *)mem_big(STEPS * sizeof(Step)); } return en && st; }
static Entry FAR *entry(u16 a, u16 n, u16 m)
{
    Entry FAR *e; if (!ready() || !at_st) return NULL;
    while (nen == ENTRIES && nst > 1) forget_first(); if (nen == ENTRIES) return NULL;
    e = en + nen++; e->a = a; e->n = n; e->m = m; e->old = NULL; st[at_st - 1].n++; return e;
}
void step(u8 kind, Pos c)
{
    w_close(); if (!ready()) { full = 1; return; } full = 0;
    if (kind != K_OTHER && at_st && at_st == nst && st[at_st - 1].kind == kind && st[at_st - 1].after.p == c.p && st[at_st - 1].after.i == c.i && !taught) { open_ = 1; return; }
    forget_redo(); if (nst == STEPS) forget_first();
    if (++now_step == 0) now_step = 1; st[nst].first = nen; st[nst].n = 0; st[nst].before = st[nst].after = c; st[nst].kind = kind; at_st = ++nst; open_ = 1; taught = 0;
}
void step_done(Pos c) { w_close(); if (at_st && open_) st[at_st - 1].after = c; open_ = 0; if (at_st && at_st == nst && !st[at_st - 1].n) { nst--; at_st--; } }
static void soiled(u16 a, u16 n, u16 m)         /* n from a on became m: joined with what was so already */
{
    u16 e, d; if (!dirty_n && !dirty_was) { dirty_from = a; dirty_was = n; dirty_n = m; return; }
    if (a < dirty_from) { d = dirty_from - a; dirty_from = a; dirty_n += d; dirty_was += d; }
    e = dirty_from + dirty_n; if (a + n > e) { d = a + n - e; dirty_n += d; dirty_was += d; } dirty_n = dirty_n - n + m;
}
static void put_new(u16 p, Rec FAR *r)          /* r instead of the one there */
{
    Ent FAR *e = ent(&doc, p); Rec FAR *o = e->r; Entry FAR *u; soiled(p, 1, 1);
    if (o->step == now_step || !open_) { if (o != r) give(o); } else if ((u = entry(p, 1, 1)) != NULL) u->old = o; else give(o);
    e->r = r; changed = 1;
}
static u8 swap(u16 a, u16 n, u16 m, Rec FAR * FAR *in, Rec FAR * FAR *out)      /* n from a on go out, m come in */
{
    u16 i, k = MIN(n, m); Ent FAR *e; u8 f = fixed_; fixed_ = 1; soiled(a, n, m);
    for (i = 0; i < k; i++) { e = ent(&doc, a + i); out[i] = e->r; e->r = in[i]; }
    for (i = k; i < n; i++) out[i] = seq_cut(&doc, a + k);
    for (i = k; i < m; i++) if (!seq_put(&doc, a + i, in[i])) { full = 1; for (; i < m; i++) give(in[i]); fixed_ = f; return 0; }
    fixed_ = f; return 1;
}
static u8 replace(u16 a, u16 n, u16 m, Rec FAR * FAR *in)       /* n, m <= MANY */
{
    Entry FAR *u; Rec FAR * FAR *l = NULL; Rec FAR *one = NULL; u16 was = doc.count; w_close(); changed = 1;
    if (n > 1 && !(l = (Rec FAR * FAR *)take(n * sizeof(Rec FAR *)))) { full = 1; return 0; }
    if (!(u = entry(a, n, m))) { give(l); full = 1; return 0; }
    swap(a, n, m, in, l ? l : (Rec FAR * FAR *)&one); u->m = doc.count - (was - n); u->old = l ? (void FAR *)l : (void FAR *)one; return 1;
}
u8 undo(Pos *a, u8 again)
{
    Step FAR *s; u16 i, k, n; Entry FAR *e; Rec FAR * FAR *l; Rec FAR * FAR *o; Rec FAR *one; Rec FAR *out;
    w_close(); if (!can_undo(again)) return 0; s = st + (again ? at_st : at_st - 1); fixed_ = 1;
    for (k = 0; k < s->n; k++) {
        e = en + s->first + (again ? k : s->n - 1 - k); n = e->n; l = NULL; one = (Rec FAR *)e->old; o = n > 1 ? (Rec FAR * FAR *)e->old : (Rec FAR * FAR *)&one;
        if (e->m > 1) { l = (Rec FAR * FAR *)take(e->m * sizeof(Rec FAR *)); if (!l) { full = 1; fixed_ = 0; return 0; } }
        swap(e->a, e->m, n, o, l ? l : (Rec FAR * FAR *)&out); if (n > 1) give(o); i = e->m; e->m = n; e->n = i; e->old = l ? (void FAR *)l : i ? (void FAR *)out : NULL;
    }
    fixed_ = 0; *a = again ? s->after : s->before; if (again) at_st++; else at_st--; changed = 1; taught = 1; if (++now_step == 0) now_step = 1; return 1;
}

/* ---- changes ---- */
#define LIST 64
static Rec FAR *list_[LIST];
#define LINES 8
static Seq *b_to; static u8 small[256];
Pos do_insert(Pos at, const u8 FAR *s, u32 n, Look l)
{
    const u8 FAR *p; u32 done = 0; u16 k, part; Props pr; w_open(at.p);
#ifdef HOST
#define ADD(b,i) ((b) + (i))
#else
#define ADD(b,i) ((const u8 FAR *)MK_FP(FP_SEG(b) + (((u16)(((u32)FP_OFF(b) + (i)) >> 16)) << 3), (u16)(FP_OFF(b) + (u16)(i))))
#endif
    for (k = 0; done < n && k < LINES; done++) if (*ADD(s, done) == 13) k++;
    if (k == LINES) {                           /* much: made apart, and put in at once */
        static Seq q; fmemcpy(&pr, &w->r.p, sizeof pr); b_begin(&q); part = 0;
        for (done = 0; done < n && !full; done++) {
            u8 c = *ADD(s, done); if (c != 13 && c != 10) { small[part++] = c; if (part < sizeof small) continue; }
            b_text(small, part, l); part = 0; if (c == 13 || c == 10) { if (c == 13 && done + 1 < n && *ADD(s, done + 1) == 10) done++; b_para(&pr, l); }
        }
        b_text(small, part, l); b_para(&pr, l); if (full) { seq_free(&q); return at; } return do_paste(at, &q);
    }
    done = 0;
    while (done < n && !full) {
        p = ADD(s, done); part = n - done > 4000 ? 4000 : (u16)(n - done); 
#ifndef HOST
        if (FP_OFF(p) > 0xFFFFu - part + 1) part = (u16)(0u - FP_OFF(p)); if (!part) part = 1;
#endif
        for (k = 0; k < part && p[k] != 13 && p[k] != 10; k++) ;
        if (k) { u16 r = MAXTEXT - w->r.len; if (!r) { full = 1; break; } if (k > r) k = r; if (!w_ins(at.i, p, k, l)) break; at.i += k; done += k; continue; }
        done++; if (*p == 13 && done < n && *ADD(s, done) == 10) done++;
        fmemcpy(&pr, &w->r.p, sizeof pr); { u16 q = w_p, e = w->r.len; Rec FAR *a = make(0, at.i, &pr), FAR *b; pr.flags &= ~PAGE_BEFORE; if (!a) break; if (at.i == e && pr.style != NORMAL && e) { pr.style = NORMAL; }
            b = make(at.i, e, &pr); if (!b) { give(a); break; } if (at.i == e) b->last = l; w_dirty = 0; w_p = NOBODY; list_[0] = a; list_[1] = b; if (!replace(q, 1, 2, (Rec FAR * FAR *)list_)) { give(a); give(b); break; } at.p = q + 1; at.i = 0; w_open(at.p); }
    }
    w_close(); return at;
}
Pos do_delete(Pos a, Pos b)
{
    u16 k, n, i; Rec FAR *r, FAR *t; Look last;
    if (a.p == b.p) { w_open(a.p); w_del(a.i, b.i - a.i); w_close(); return a; }
    t = rec(b.p); w_open(a.p); last = w->r.last; n = t->len - b.i;
    if (a.i + (u32)n > MAXTEXT || w->r.nr + t->nr + 2 > MAXRUNS) { full = 1; w_close(); return a; }
    if (!a.i) { Props p; fmemcpy(&p, &t->p, sizeof p); w_del(0, w->r.len); fmemcpy(&w->r.p, &p, sizeof p); w->r.last = t->len ? last : t->last; } else w_del(a.i, w->r.len - a.i);       /* from its beginning: what stays is as the last one was */
    { Run FAR *q = RUNS(t); u8 FAR *s = TEXT(t); u16 g; for (k = 0, i = 0; k < t->nr; k++) { g = i; i += q[k].n; if (i > b.i) { g = MAX(g, b.i); w_ins(w->r.len, s + g, i - g, q[k].l); } } }
    r = make(0, w->r.len, &w->r.p); w_dirty = 0; w_p = NOBODY; if (!r) return a;
    n = b.p - a.p + 1; while (n > MANY) { k = MIN(n - 1, MANY); if (!replace(a.p + 1, k, 0, NULL)) { give(r); return a; } n -= k; }
    list_[0] = r; if (!replace(a.p, n, 1, (Rec FAR * FAR *)list_)) give(r); return a;
}
static void (*each)(u16 p); static Pos r_a, r_b; static Look r_mask, r_be; static void (*r_f)(Props FAR *p);
static void range(u16 a, u16 b)                 /* each on every paragraph from a to b, a few hundred at once */
{
    Rec FAR * FAR *l; u16 k, i; if (a == b) { w_open(a); each(a); w_close(); return; }
    w_close(); if (!(l = (Rec FAR * FAR *)take(MANY * sizeof(Rec FAR *)))) { full = 1; return; }
    for (; a <= b && !full; a += k) {
        for (k = 0; k < MANY && a + k <= b; k++) { load(ent(&doc, a + k)->r); each(a + k); w_dirty = 0; if (!(l[k] = make(0, w->r.len, &w->r.p))) break; }
        if (!k || !replace(a, k, k, l)) { for (i = 0; i < k; i++) give(l[i]); break; }
    }
    give(l);
}
static void look_(u16 p)
{
    u16 from = p == r_a.p ? r_a.i : 0, to = p == r_b.p ? r_b.i : w->r.len;
    if (w->r.len) w_look(from, to, r_mask, r_be); else if (r_a.p != r_b.p) { w->r.last = (w->r.last & ~r_mask) | r_be; touch(); }
}
static void props_(u16 p) { (void)p; r_f(&w->r.p); touch(); }
void do_look(Pos a, Pos b, Look mask, Look be) { r_a = a; r_b = b; r_mask = mask; r_be = be; each = look_; range(a.p, b.p); }
void do_props(u16 a, u16 b, void (*f)(Props FAR *p)) { r_f = f; each = props_; range(a, b); }
Pos do_paste(Pos at, Seq *s)
{
    u16 n = s->count, k, i, tail, m; Rec FAR *a, FAR *b, FAR *f; Pos e; if (!n) return at;
    f = ent(s, 0)->r; w_open(at.p);
    if (n == 1) {                               /* inside a paragraph */
        Run FAR *q = RUNS(f); u8 FAR *t = TEXT(f); if (!w->r.len) fmemcpy(&w->r.p, &f->p, sizeof(Props)); for (k = 0, i = 0; k < f->nr; k++) { if (!w_ins(at.i, t + i, q[k].n, q[k].l)) break; at.i += q[k].n; i += q[k].n; } w_close(); seq_free(s); return at;
    }
    if (w->r.len + (u32)f->len > MAXTEXT || at.i + f->nr + 4 > MAXRUNS + (u32)at.i) { full = 1; seq_free(s); return at; }
    b = make(at.i, w->r.len, &w->r.p); if (!b) { seq_free(s); return at; } { Props p; fmemcpy(&p, at.i ? &w->r.p : &f->p, sizeof p); w_del(at.i, w->r.len - at.i); fmemcpy(&w->r.p, &p, sizeof p); }
    { Run FAR *q = RUNS(f); u8 FAR *t = TEXT(f); for (k = 0, i = 0; k < f->nr; k++) { w_ins(w->r.len, t + i, q[k].n, q[k].l); i += q[k].n; } if (!f->nr) w->r.last = f->last; }
    a = make(0, w->r.len, &w->r.p); w_dirty = 0; w_p = NOBODY; if (!a) { give(b); seq_free(s); return at; }
    f = ent(s, n - 1)->r; load(f); tail = w->r.len; { Run FAR *q = RUNS(b); u8 FAR *t = TEXT(b); u8 d = changed; if (!tail && b->len) fmemcpy(&w->r.p, &b->p, sizeof(Props)); for (k = 0, i = 0; k < b->nr; k++) { if (!w_ins(w->r.len, t + i, q[k].n, q[k].l)) break; i += q[k].n; } changed = d; }
    give(b); b = make(0, w->r.len, &w->r.p); w_dirty = 0; if (!b) { give(a); seq_free(s); return at; }
    list_[0] = a; list_[1] = b; if (!replace(at.p, 1, 2, (Rec FAR * FAR *)list_)) { give(a); give(b); seq_free(s); return at; }
    { Rec FAR * FAR *l = (Rec FAR * FAR *)take(MANY * sizeof(Rec FAR *)); u16 most = MANY; if (!l) { l = (Rec FAR * FAR *)list_; most = LIST; }
    for (i = 1; i + 1 < n && !full; i += m) { m = MIN(most, n - 1 - i); for (k = 0; k < m; k++) { Ent FAR *t = ent(s, i + k); l[k] = t->r; t->r->step = now_step; t->r = NULL; } if (!replace(at.p + i, 0, m, l)) { for (k = 0; k < m; k++) give(l[k]); break; } }
    if (l != (Rec FAR * FAR *)list_) give(l); }
    e.p = at.p + i; e.i = tail; seq_free(s); return e;
}

/* ---- new paragraphs at the end of a sequence ---- */
void b_begin(Seq *s) { w_close(); b_to = s; s->nch = s->count = 0; w->r.len = w->r.nr = 0; w->r.last = plain_look; full = 0; }
static u8 b_put(void) { Rec FAR *r = make(0, w->r.len, &w->r.p); w->r.len = w->r.nr = 0; if (!r) return 0; r->step = 0; if (!seq_put(b_to, b_to->count, r)) { give(r); full = 1; return 0; } return 1; }
void b_text(const u8 FAR *s, u16 n, Look l)
{
    u16 k; while (n && !full) {
        if (w->r.len == MAXTEXT || w->r.nr == MAXRUNS) { fmemcpy(&w->r.p, &plain, 0); b_put(); }       /* too long: cut */
        k = MIN(n, MAXTEXT - w->r.len); fmemcpy(w->text + w->r.len, s, k); w->r.len += k; if (w->r.nr && w->run[w->r.nr - 1].l == l) w->run[w->r.nr - 1].n += k; else { w->run[w->r.nr].n = k; w->run[w->r.nr++].l = l; } s += k; n -= k;
    }
}
void b_para(const Props *p, Look last) { if (full) return; fmemcpy(&w->r.p, p, sizeof(Props)); w->r.last = last; b_put(); }
void b_end(void) { if (w->r.len || !b_to->count) b_para(&plain, plain_look); }
void doc_take(Seq *s) { w_p = NOBODY; w_dirty = 0; undo_forget(); seq_free(&doc); doc = *s; s->nch = s->count = 0; changed = 0; dirty_from = 0; dirty_n = doc.count; dirty_was = 0; }
u8 doc_begin(void) { return (w = (Work FAR *)mem_big(sizeof(Work))) != NULL; }
void doc_new(void) { static Seq s; w_p = NOBODY; w_dirty = 0; undo_forget(); seq_free(&doc); b_begin(&s); b_para(&plain, plain_look); doc_take(&s); }

/* ---- letters, searching, counting ---- */
const u8 lower[256] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63,
    64, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 91, 92, 93, 94, 95,
    96, 97, 98, 99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127,
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 154, 139, 156, 141, 158, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156, 157, 158, 255,
    160, 161, 162, 163, 164, 165, 166, 167, 168, 169, 170, 171, 172, 173, 174, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 215, 248, 249, 250, 251, 252, 253, 254, 223,
    224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};
u8 is_letter(u8 c) { return (c >= '0' && c <= '9') || (lower[c] >= 'a' && lower[c] <= 'z') || c >= 192 || c == '\'' || c == 146 || c == 138 || c == 140 || c == 154 || c == 156 || c == 159 || c == 170 || c == 186; }
static u8 fits(u8 FAR *t, u16 len, u16 i, const u8 *s, u16 n, u8 how)
{
    u16 k; if (how & F_CASE) { for (k = 0; k < n; k++) if (t[i + k] != s[k]) return 0; } else for (k = 0; k < n; k++) if (lower[t[i + k]] != lower[s[k]]) return 0;
    return !(how & F_WORD) || ((!i || !is_letter(t[i - 1])) && (i + n == len || !is_letter(t[i + n])));
}
u8 find(Pos *at, const char *str, u8 how, u8 back)
{
    const u8 *s = (const u8 *)str; u16 n = (u16)strlen(str), p = at->p, i = at->i, len; Rec FAR *r; u8 FAR *t; u8 a, b; if (!n) return 0; w_close(); a = how & F_CASE ? s[0] : lower[s[0]]; b = a; if (!(how & F_CASE)) { u16 c; for (c = 0; c < 256; c++) if (lower[c] == a && c != a) b = (u8)c; }
    for (;;) {
        r = ent(&doc, p)->r; t = TEXT(r); len = r->len;
        if (len >= n) {
            if (back) { if (i > len) i = len; while (i) { i--; if (i + n <= len && (t[i] == a || t[i] == b) && fits(t, len, i, s, n, how)) { at->p = p; at->i = i; return 1; } } }
            else for (; i + n <= len; i++) if ((t[i] == a || t[i] == b) && fits(t, len, i, s, n, how)) { at->p = p; at->i = i; return 1; }
        }
        if (back) { if (!p) return 0; p--; i = 0xFFFFu; } else { if (++p == doc.count) return 0; i = 0; }
    }
}
void count_all(u32 *words, u32 *chars)
{
    u16 c, k, n; u8 in; u8 FAR *t; Rec FAR *r; *words = *chars = 0; w_close();
    for (c = 0; c < doc.nch; c++) for (k = 0; k < doc.n[c]; k++) { r = doc.ch[c][k].r; *chars += r->len; for (t = TEXT(r), n = r->len, in = 0; n; n--, t++) { u8 a = *t > 32 && *t != 160; if (a && !in) ++*words; in = a; } }
}
