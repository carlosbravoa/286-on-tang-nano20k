/* doc.c - the layers, what can be undone, and how the picture looks
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"

Meta doc; Map grid[LAYERS]; Map sel; u8 sel_on, no_memory; u8 FAR *mul;
u8 line[TCOLS * TS * 3 + 8], cov[TS + 8], four[TS * 4 + 8]; static u8 temp[TS * 4 + 8];

/* A step keeps what the picture was: the tiles that have changed, and the list of layers.  Undoing it changes them for
   what there is now, and so the same step serves to redo. */
typedef struct { u16 t; u8 slot; u8 x; Tile was; } Change;
typedef struct { Meta meta; u16 n; Change FAR *c; } Step;
#define MAX_CHANGES 4000
#define MAX_STEPS 100
static Step FAR *step[MAX_STEPS]; static u8 nsteps, place;      /* those from place on can be redone */
static Change FAR *now; static u16 nnow; static u16 FAR *mark;  /* the step that is being made; for each tile its number in it + 1 */
static u8 open_; static Meta meta0; static u16 ax0, ay0, ax1, ay1;

#define SPARE 8
static Tile spare[SPARE]; static u8 nspare;
static u16 steps_forget(void);

static void FAR *get(u16 size)                  /* the oldest steps go if there is no more memory */
{
    void FAR *p;
    while (!(p = mem_get(size))) if (!steps_forget()) { no_memory = 1; return NULL; }
    return p;
}
Tile tile_new(void) { return nspare ? spare[--nspare] : (Tile)get(TILE_BYTES); }
void tile_free(Tile t) { if (!t) return; if (nspare < SPARE) spare[nspare++] = t; else mem_free(t); }

static void step_drop(Step FAR *s) { u16 i; for (i = 0; i < s->n; i++) tile_free(s->c[i].was); if (s->c) mem_free(s->c); mem_free(s); }
static void drop_redo(void) { while (nsteps > place) step_drop(step[--nsteps]); }
static u16 steps_forget(void)
{
    u8 i;
    if (nspare) { while (nspare) mem_free(spare[--nspare]); return 1; }
    if (nsteps > place) { drop_redo(); return 1; }
    if (!nsteps) return 0;
    step_drop(step[0]); nsteps--; place--; for (i = 0; i < nsteps; i++) step[i] = step[i + 1];
    return 1;
}

int mask_make(Map *m) { *m = (Map)get(NT * 4 * (sizeof(Tile) / 4)); if (*m) fmemset(*m, 0, NT * sizeof(Tile)); return *m != NULL; }
void mask_clear(Map m) { u16 i; for (i = 0; i < NT; i++) if (m[i]) { mem_free(m[i]); m[i] = NULL; } }
Tile mask_tile(Map m, u16 t) { if (!m[t] && (m[t] = (Tile)get(TS * TS)) != NULL) fmemset(m[t], 0, TS * TS); return m[t]; }

int doc_init(void)
{
    u16 a, b; u32 p;
    if (!(mul = (u8 FAR *)mem_get(65535u))) return 0;
    for (a = 0; a < 256; a++) for (p = 127, b = 0; b < 256; b++, p += a) if ((a & b) != 255) mul[a << 8 | b] = (u8)(p / 255);
    mul[65535u] = 255;                          /* Windows gives 65536 bytes for 65535: blocks are of 32 */
    if (!(now = (Change FAR *)mem_get(MAX_CHANGES * sizeof(Change))) || !(mark = (u16 FAR *)mem_get((u16)LAYERS * NT * 2))) return 0;
    fmemset(mark, 0, (u16)LAYERS * NT * 2);
    return mask_make(&sel);
}

static int slot_make(u8 s) { if (!grid[s]) return mask_make(&grid[s]); return 1; }

static void props(u8 s, const char *name) { Props *p = doc.p + s; memset(p, 0, sizeof *p); strncpy(p->name, name, sizeof p->name - 1); p->used = 1; p->op = 255; p->vis = 1; }

int doc_new(u16 w, u16 h, u8 paper, u8 r, u8 g, u8 b)
{
    u16 i; u8 s;
    forget_steps(); mask_clear(sel); sel_on = 0;
    for (s = 0; s < LAYERS; s++) if (grid[s]) for (i = 0; i < NT; i++) if (grid[s][i]) { tile_free(grid[s][i]); grid[s][i] = NULL; }
    memset(&doc, 0, sizeof doc); doc.w = w; doc.h = h; doc.paper = paper; doc.rgb[0] = r; doc.rgb[1] = g; doc.rgb[2] = b;
    doc.n = 1; props(0, "Layer 1"); return slot_make(0);
}

int layer_add(const char *name)
{
    u8 s, i;
    if (doc.n == LAYERS) return -1;
    for (s = 0; doc.p[s].used; s++) ;
    if (!slot_make(s)) return -1;
    props(s, name); doc.cur++;
    for (i = doc.n; i > doc.cur; i--) doc.order[i] = doc.order[i - 1];
    doc.order[doc.cur] = s; doc.n++; return doc.cur;
}

void layer_remove(u8 at)
{
    u8 s = doc.order[at], i; u16 t;
    for (t = 0; t < NT; t++) if (grid[s][t]) replace(s, t, NULL);
    doc.p[s].used = 0; doc.n--; for (i = at; i < doc.n; i++) doc.order[i] = doc.order[i + 1];
    if (doc.cur > at || doc.cur == doc.n) doc.cur--;
}

int layer_first(void) { doc.n = 1; doc.cur = 0; doc.order[0] = 0; props(0, "Layer 1"); return slot_make(0); }

/* ---- steps ---- */
void step_begin(void) { if (open_) step_end(); meta0 = doc; nnow = 0; open_ = 1; }

static Change FAR *change(u8 s, u16 t)          /* the first time that this tile changes in this step */
{
    Change FAR *c;
    if (nnow == MAX_CHANGES) { no_memory = 1; return NULL; }
    c = now + nnow++; c->t = t; c->slot = s; c->was = grid[s][t]; mark[(u16)s * NT + t] = nnow; return c;
}

Tile touch(u8 s, u16 t)
{
    Tile p, q;
    if (mark[(u16)s * NT + t]) { if (grid[s][t]) return grid[s][t]; q = NULL; } else q = grid[s][t];
    if (!(p = tile_new())) return NULL;
    if (!mark[(u16)s * NT + t] && !change(s, t)) { tile_free(p); return NULL; }
    if (q) fmemcpy(p, q, TILE_BYTES); else fmemset(p, 0, TILE_BYTES);
    grid[s][t] = p; return p;
}

Tile before(u8 s, u16 t) { u16 m = mark[(u16)s * NT + t]; return m ? now[m - 1].was : grid[s][t]; }

void replace(u8 s, u16 t, Tile p)
{
    if (mark[(u16)s * NT + t]) tile_free(grid[s][t]);
    else if (!change(s, t)) { tile_free(p); return; }
    grid[s][t] = p;
}

void step_end(void)
{
    Step FAR *s; u16 i; Change FAR *c = NULL;
    if (!open_) return;
    open_ = 0; for (i = 0; i < nnow; i++) mark[(u16)now[i].slot * NT + now[i].t] = 0;
    i = meta0.cur; meta0.cur = doc.cur; if (!nnow && !memcmp(&meta0, &doc, sizeof doc)) return;     /* to choose a layer is no step */
    meta0.cur = (u8)i;
    drop_redo(); if (nsteps == MAX_STEPS) { while (nspare) mem_free(spare[--nspare]); steps_forget(); }
    s = (Step FAR *)get(sizeof(Step)); if (s && nnow) { c = (Change FAR *)get(nnow * sizeof(Change)); if (!c) { mem_free(s); s = NULL; } }
    if (!s) { for (i = 0; i < nnow; i++) tile_free(now[i].was); place = 0; drop_redo(); return; }       /* it cannot be undone */
    if (nnow) fmemcpy(c, now, nnow * sizeof(Change));
    fmemcpy(&s->meta, &meta0, sizeof(Meta)); s->n = nnow; s->c = c; step[nsteps++] = s; place = nsteps;
}

void step_cancel(void)
{
    u16 i; if (!open_) return;
    open_ = 0; for (i = nnow; i--; ) { Change FAR *c = now + i; mark[(u16)c->slot * NT + c->t] = 0; tile_free(grid[c->slot][c->t]); grid[c->slot][c->t] = c->was; }
    doc = meta0;
}

void forget_steps(void)
{
    u16 i; for (i = 0; open_ && i < nnow; i++) { mark[(u16)now[i].slot * NT + now[i].t] = 0; tile_free(now[i].was); }
    open_ = 0; nnow = 0; place = 0; drop_redo();
}

static void change_over(Step FAR *s)
{
    u16 i, x, y; Meta m; Tile p;
    fmemcpy(&m, &s->meta, sizeof m); ax0 = ay0 = 65535u; ax1 = ay1 = 0;
    for (i = 0; i < s->n; i++) {
        Change FAR *c = s->c + i; p = grid[c->slot][c->t]; grid[c->slot][c->t] = c->was; c->was = p;
        x = c->t % TCOLS * TS; y = c->t / TCOLS * TS; if (x < ax0) ax0 = x; if (y < ay0) ay0 = y; if (x + TS > ax1) ax1 = x + TS; if (y + TS > ay1) ay1 = y + TS;
    }
    fmemcpy(&s->meta, &doc, sizeof m);
    x = doc.cur; doc.cur = m.cur; if (memcmp(&m, &doc, sizeof m)) { ax0 = ay0 = 0; ax1 = MAX(m.w, doc.w); ay1 = MAX(m.h, doc.h); }
    doc = m;
}
int undo(void) { step_end(); if (!place) return 0; change_over(step[--place]); return 1; }
int redo(void) { step_end(); if (place == nsteps) return 0; change_over(step[place++]); return 1; }
u8 can_undo(void) { return place > 0; }
u8 can_redo(void) { return place < nsteps; }
void touched_area(u16 *x0, u16 *y0, u16 *x1, u16 *y1) { *x0 = ax0; *y0 = ay0; *x1 = MIN(ax1, doc.w); *y1 = MIN(ay1, doc.h); if (*x0 > *x1) *x0 = *x1; if (*y0 > *y1) *y0 = *y1; }

/* ---- how it looks ---- */
#define X(a,b) mul[(u16)(a) << 8 | (u8)(b)]
static void mixed(u8 *d, u8 *s, u16 n, u8 mode) /* s over d, in another way */
{
    u8 k, a, v;
    for (; n; n--, d += 3, s += 4) if (s[3]) {
        a = 255 - s[3];
        for (k = 0; k < 3; k++) { v = X(d[k], s[k]); d[k] = mode == M_MULTIPLY ? X(a, d[k]) + v : d[k] + s[k] - v; }
    }
}

void compose(u16 y, u16 x, u16 n)
{
    u16 i, k, at, t; u8 l; u8 *o = line;
    if (doc.paper) {
        u8 r = doc.rgb[0], g = doc.rgb[1], b = doc.rgb[2];
        if (r == g && g == b) memset(line, r, n * 3); else for (i = 0; i < n; i++, o += 3) { o[0] = r; o[1] = g; o[2] = b; }
    } else for (i = 0; i < n; i++, o += 3) o[0] = o[1] = o[2] = ((x + i) ^ y) & 8 ? 204 : 255;
    for (l = 0; l < doc.n; l++) {
        Props *p = doc.p + doc.order[l]; Map m = grid[doc.order[l]];
        if (!p->vis || !p->op) continue;
        for (i = 0, at = x; i < n; i += k, at += k) {
            k = TS - (at & 63); if (k > n - i) k = n - i;
            t = T_AT(at, y); if (!m[t]) continue;
            { u8 FAR *s = m[t] + ((y & 63) << 8 | (at & 63) << 2);
              if (p->op == 255 && p->mode == M_NORMAL) h_over(line + i * 3, s, k);
              else { h_scale(temp, s, k, p->op); if (p->mode == M_NORMAL) h_over(line + i * 3, (u8 FAR *)temp, k); else mixed(line + i * 3, temp, k, p->mode); } }
        }
    }
}

void point(u16 x, u16 y, u8 *rgb) { compose(y, x, 1); memcpy(rgb, line, 3); }

void paint_row(u8 slot, u16 y, u16 x, u16 n, const u8 *rgb, u8 erase)
{
    u16 t = T_AT(x, y), at = (y & 63) << 8 | (x & 63) << 2, i; Tile d, w;
    if (sel_on) { if (!sel[t]) return; h_by(cov, sel[t] + ((y & 63) << 6 | (x & 63)), n); }
    for (i = 0; i < n && !cov[i]; i++) ;
    if (i == n || (erase && !before(slot, t))) return;
    if (!(d = touch(slot, t))) return;
    w = before(slot, t); if (w) fmemcpy(temp, w + at, n * 4); else memset(temp, 0, n * 4);
    if (erase) { u8 k; for (i = 0; i < n; i++) if (cov[i]) for (k = 0; k < 4; k++) d[at + i * 4 + k] = X(255 - cov[i], temp[i * 4 + k]); }
    else h_paint(d + at, temp, cov, n, rgb);
}

void over_row(u8 slot, u16 y, u16 x, u16 n)
{
    u16 t = T_AT(x, y), i; Tile d; u8 k, a;
    if (sel_on) {
        u8 FAR *s; if (!sel[t]) return;
        s = sel[t] + ((y & 63) << 6 | (x & 63)); for (i = 0; i < n; i++) if ((a = s[i]) != 255) for (k = 0; k < 4; k++) four[i * 4 + k] = X(a, four[i * 4 + k]);
    }
    for (i = 0; i < n && !four[i * 4 + 3]; i++) ;
    if (i < n && (d = touch(slot, t)) != NULL) h_over4(d + ((y & 63) << 8 | (x & 63) << 2), four, n);
}
