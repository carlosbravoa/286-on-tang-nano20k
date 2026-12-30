/* view.c - the document in its window: only what is different is drawn.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A list says which lines are in the window, with a number for each that changes if the line looks different.  After any
   change a new list is made and compared: what is at another height is moved on the screen, what is new is drawn. */
#include "folio.h"
#include "hot.h"

u16 zoom = 100; int hx, vw, vh;
static u16 top_p; static long top_off;          /* the paragraph at the upper edge, and how much of it is above */

/* ---- fonts of the screen ---- */
#define SCREENS 20
static Screen FAR *sf[SCREENS]; static u8 nsf, next_sf; static Screen near_; static u8 near_ok; static Look near_l;
void fonts_forget(void) { u8 i; for (i = 0; i < nsf; i++) DeleteObject(sf[i]->h); nsf = next_sf = 0; near_ok = 0; }
Screen *screen_font(Look l)
{
    u8 i; HDC dc; TEXTMETRIC tm; LOGFONT f; HFONT o; int w[256], k, h; Look key = l; COLOUR(key) = 0; if (near_ok && key == near_l) return &near_;
    for (i = 0; i < nsf; i++) if (sf[i]->l == key && sf[i]->z == (u8)zoom) goto found;
    memset(&f, 0, sizeof f); h = PX(small_size(l) * 10); f.lfHeight = -MAX(h, 2); f.lfWeight = FLAGS(l) & BOLD ? 700 : 400; f.lfItalic = (FLAGS(l) & ITALIC) != 0; f.lfUnderline = (FLAGS(l) & UNDER) != 0; f.lfStrikeOut = (FLAGS(l) & STRIKE) != 0;
    strcpy(f.lfFaceName, fonts[FONT(l)]); f.lfCharSet = !strcmp(f.lfFaceName, "Symbol") || !strcmp(f.lfFaceName, "Wingdings") ? SYMBOL_CHARSET : ANSI_CHARSET; f.lfOutPrecision = OUT_TT_PRECIS;
    if (nsf < SCREENS) { if (!sf[nsf] && !(sf[nsf] = (Screen FAR *)mem_big(sizeof(Screen)))) { if (!nsf) return &near_; i = 0; goto found; } i = nsf++; } else { i = next_sf; next_sf = (next_sf + 1) % SCREENS; DeleteObject(sf[i]->h); }
    sf[i]->l = key; sf[i]->z = (u8)zoom; sf[i]->h = CreateFontIndirect(&f); dc = GetDC(paper); o = SelectObject(dc, sf[i]->h); GetTextMetrics(dc, &tm); GetCharWidth(dc, 0, 255, w); for (k = 0; k < 256; k++) sf[i]->wid[k] = (u8)MIN(255, w[k] - tm.tmOverhang); SelectObject(dc, o); ReleaseDC(paper, dc);
    sf[i]->asc = tm.tmAscent; sf[i]->desc = tm.tmDescent; h = RAISE(l); sf[i]->dn = h < 0 ? PX(-h) : -PX(h);
found: fmemcpy(&near_, sf[i], sizeof near_); near_l = key; near_ok = 1; return &near_;
}

/* ---- where each letter of a line is on the screen: words begin where they do on paper, the letters in them go as the screen has them ---- */
static int sx[MAXLINE + 4]; static i16 px[MAXLINE + 4]; static u16 sx_p = NOBODY, sx_n; static u32 sx_id;
static Line line_;                              /* the line that sx is of */
static void places(u16 p, u16 n)
{
    u16 k, i, a, e, run, m, cnt; Line FAR *l = lines_of(p, &cnt); Rec FAR *r; const u8 FAR *t; Run FAR *q; Screen *s = NULL; if (n >= cnt) n = cnt - 1; if (sx_p == p && sx_n == n && sx_id == l[n].id) return;
    fmemcpy(&line_, l + n, sizeof line_); sx_p = p; sx_n = n; sx_id = line_.id; r = rec(p); line_x(r, &line_, !n, px); m = line_.to - line_.from; t = TEXT(r) + line_.from; for (i = 0; i <= m; i++) sx[i] = GUTTER + (px[i] < 0 ? 0 : PX(px[i]));
    if (!m) return; q = RUNS(r); a = line_.from; while (a >= q->n) { a -= q->n; q++; } run = q->n - a; s = screen_font(q->l);
    for (i = 0; i < m; ) {
        if (!run) { q++; run = q->n; s = screen_font(q->l); } if (t[i] <= 32) { i++; run--; continue; }
        a = i; e = 0; for (;;) { e += s->wid[t[i]]; i++; run--; if (i == m || t[i] <= 32) break; if (!run) { q++; run = q->n; s = screen_font(q->l); } px[i] = (i16)e; }     /* a word: px holds how far the letters go */
        { int d = sx[i] - sx[a] - (int)e, w_ = i - a, x = sx[a]; if (d >= -1 && d <= 1) d = 0; for (k = 1; k < (u16)w_; k++) sx[a + k] = x + px[a + k] + (d ? d * (int)k / w_ : 0); if (!d && t[i] <= 32 && i < m && t[i] == 32 && sx[i] < x + (int)e) sx[i] = x + e; }
    }
}

/* ---- the list ---- */
typedef struct { u16 p, n; int y, h, base; u32 id; u16 sa, sb; u8 brk; } Seen;  /* sa to sb: selected */
#define SEEN 150
static Seen FAR *seen, FAR *next; static u16 nseen; static int seen_end;        /* where the text ends */
static u8 ready_;
int  text_width(void) { return PX(TEXT_W()); }
static int before_px(Rec FAR *r) { return PX(r->p.before); }
static long para_px(u16 p) { u16 n, i; Line FAR *l = lines_of(p, &n); Rec FAR *r; long h = 0; for (i = 0; i < n; i++) h += PX(l[i].h); r = rec(p); return h + before_px(r) + PX(r->p.after); }
static long line_px(u16 p, u16 k) { u16 n, i; Line FAR *l = lines_of(p, &n); long h = 0; for (i = 0; i < k && i < n; i++) h += PX(l[i].h); return k ? h + before_px(rec(p)) : 0; }
static void fix_top(void)
{
    long h; if (top_p >= doc.count) { top_p = doc.count - 1; top_off = 0; } while (top_off < 0 && top_p) { top_p--; top_off += para_px(top_p); } if (top_off < 0) top_off = 0; for (;;) { h = para_px(top_p); if (top_off < h) return; if (top_p + 1 >= doc.count) { top_off = MAX(0, h - 20); return; } top_off -= h; top_p++; }
}
static u16 make_list(Seen FAR *s, int *end)
{
    u16 p, n, i, k = 0, sa, sb; long y = -top_off; Line FAR *l; Rec FAR *r; int bef, aft, h; Pos a, b; u8 list; u32 num; selection(&a, &b);
    for (p = top_p; p < doc.count && y < vh && k < SEEN; p++) {
        l = lines_of(p, &n); r = rec(p); bef = before_px(r); aft = PX(r->p.after); list = r->p.list; num = list == NUMBER ? number_of(p) : 0;
        for (i = 0; i < n && y < vh && k < SEEN; i++) {
            h = PX(l[i].h) + (i ? 0 : bef) + (i + 1 == n ? aft : 0); if (y + h > 0) {
                Seen v; v.p = p; v.n = i; v.y = (int)y; v.h = h; v.base = PX(l[i].asc) + (i ? 0 : bef); v.id = l[i].id + (i ? 0 : num * 0x10001ul); v.brk = 0; if (npages > 1) { u16 g = page_of(p, i); if (g && pages[g].p == p && pages[g].line == i) v.brk = 1; }
                sa = sb = 0; if ((a.p != b.p || a.i != b.i) && p >= a.p && p <= b.p) { sa = p == a.p ? MAX(a.i, l[i].from) : l[i].from; sb = p == b.p ? MIN(b.i, l[i].to) : l[i].to + (i + 1 == n); if (sa >= sb) sa = sb = 0; } v.sa = sa; v.sb = sb; fmemcpy(s + k++, &v, sizeof v);
            }
            y += h;
        }
    }
    *end = y > vh ? vh : (int)y; return k;
}

/* ---- drawing a line ---- */
static void one_line(HDC dc, Seen FAR *v)
{
    Seen s; RECT r; u16 i, a, k, m, run; Rec FAR *q; const u8 FAR *t; Run FAR *u; Screen *f; HFONT old = NULL, h; int base; char mk[8]; u8 c; static int dx[MAXLINE + 4];
    fmemcpy(&s, v, sizeof s); places(s.p, s.n); m = line_.to - line_.from; base = s.y + s.base; SetRect(&r, 0, s.y, m ? sx[0] - hx : vw, s.y + s.h); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL);
    if (!s.n && (c = marker(s.p, mk)) != 0) { Look l; q = rec(s.p); l = marker_look(q); f = screen_font(l); h = SelectObject(dc, f->h); if (!old) old = h; SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT)); ExtTextOut(dc, GUTTER + PX(marker_at(&q->p)) - hx, base, 0, NULL, mk, c, NULL); }
    q = rec(s.p); t = TEXT(q) + line_.from; u = RUNS(q); if (m) { a = line_.from; while (a >= u->n) { a -= u->n; u++; } run = u->n - a; }
    for (i = 0; i < m; ) {                      /* pieces that look the same, up to a tab */
        if (!run) { u++; run = u->n; } k = MIN(run, m - i); for (a = 0; a < k && t[i + a] != 9 && t[i + a] != NEWLINE; a++) ; r.left = sx[i] - hx; r.right = i + (a ? a : 1) == m ? vw : sx[i + (a ? a : 1)] - hx; if (!a) { ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL); i++; run--; continue; }
        if (r.left < vw && (r.right > 0)) { Look l = u->l; f = screen_font(l); h = SelectObject(dc, f->h); if (!old) old = h; SetTextColor(dc, COLOUR(l) ? colours[COLOUR(l)] : GetSysColor(COLOR_WINDOWTEXT)); for (k = 0; k < a; k++) dx[k] = sx[i + k + 1] - sx[i + k]; ExtTextOut(dc, r.left, base + f->dn, ETO_OPAQUE | ETO_CLIPPED, &r, (LPCSTR)(t + i), a, dx); }
        i += a; run -= a;
    }
    if (old) SelectObject(dc, old);
    if (s.brk) { HPEN p = CreatePen(PS_DOT, 1, RGB(0, 0, 128)), o = SelectObject(dc, p); MoveTo(dc, 0, s.y); LineTo(dc, vw, s.y); SelectObject(dc, o); DeleteObject(p); }
    if (s.sa < s.sb) { a = MIN(s.sb, line_.to); r.left = sx[s.sa - line_.from] - hx; r.right = s.sb > line_.to ? sx[m] - hx + 5 : sx[a - line_.from] - hx; r.top = s.y; r.bottom = s.y + s.h; if (r.left < r.right) InvertRect(dc, &r); }
}
static void set_dc(HDC dc) { SetTextAlign(dc, TA_BASELINE); SetBkColor(dc, GetSysColor(COLOR_WINDOW)); SetBkMode(dc, OPAQUE); }
void view_paint(HWND w)
{
    PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps); RECT r; u16 i; if (ready_) { set_dc(dc); for (i = 0; i < nseen; i++) { SetRect(&r, 0, seen[i].y, vw, seen[i].y + seen[i].h); if (r.bottom > ps.rcPaint.top && r.top < ps.rcPaint.bottom && RectVisible(dc, &r)) one_line(dc, seen + i); }
    SetRect(&r, 0, seen_end, vw, vh); if (r.top < r.bottom) ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL); } EndPaint(w, &ps);
}

/* ---- what is different ---- */
#define SAME(a, b) ((a)->id == (b)->id && (a)->h == (b)->h && (a)->brk == (b)->brk)
static void old_from(int y, int to) { RECT r; SetRect(&r, 0, MAX(y, 0), vw, MIN(to, vh)); if (r.top < r.bottom) InvalidateRect(paper, &r, FALSE); }
static void compare(void)
{
    u16 n, i, j, k, m = 0, c, was = nseen; int end, dy = 0, last = seen_end; RECT r; Seen FAR *old = seen; u8 all = GetUpdateRect(paper, &r, FALSE) || !ready_; if (!seen) return;
    n = make_list(next, &end); for (k = 0; k < n && k < was && next[k].y == old[k].y && SAME(next + k, old + k); k++) ;
    for (i = k; i < n; i++) {                   /* the rest: is it the same as before, but at another height? */
        for (j = k; j < was; j++) if (SAME(next + i, old + j)) { for (c = 1; i + c < n && j + c < was && SAME(next + i + c, old + j + c); c++) ; if (i + c == n || j + c == was) { m = c; break; } } if (m) break;
    }
    seen = next; next = old; nseen = n; seen_end = end; if (all) { InvalidateRect(paper, NULL, FALSE); UpdateWindow(paper); return; }
    if (m) { dy = seen[i].y - old[j].y; if (dy) { if (abs(dy) < vh) { SetRect(&r, 0, MAX(0, MIN(seen[i].y, old[j].y)), vw, vh); ScrollWindow(paper, 0, dy, &r, &r); } else old_from(0, vh); } if (k < i) old_from(seen[k].y, seen[i].y); if (i + m < n) old_from(seen[i + m].y, vh); if (last + dy != end) old_from(MIN(last + dy, end), vh); }
    else if (k < n || k < was) old_from(k < n ? seen[k].y : end, vh);
    for (c = 0; c < k; c++) if (seen[c].sa != old[c].sa || seen[c].sb != old[c].sb) old_from(seen[c].y, seen[c].y + seen[c].h);
    for (c = 0; c < m; c++) if (seen[i + c].sa != old[j + c].sa || seen[i + c].sb != old[j + c].sb) old_from(seen[i + c].y, seen[i + c].y + seen[i + c].h);
    UpdateWindow(paper);
}
void view_all(void) { if (!seen) { seen = (Seen FAR *)mem_big(SEEN * sizeof(Seen)); next = (Seen FAR *)mem_big(SEEN * sizeof(Seen)); } sx_p = NOBODY; near_ok = 0; lay_sync(); fix_top(); nseen = make_list(seen, &seen_end); ready_ = 1; InvalidateRect(paper, NULL, FALSE); view_bars(); view_caret(); }
void view_update(void) { lay_sync(); fix_top(); compare(); view_bars(); }
u16 view_last(void) { return nseen ? seen[nseen - 1].p : 0; }
void view_top(u16 p, u16 line) { top_p = p; top_off = line ? line_px(p, line) : 0; view_update(); view_caret(); }
void view_scroll(long dy)
{
    long y; u16 p; top_off += dy; fix_top(); y = -top_off; if (dy > 0) { for (p = top_p; p < doc.count && y < vh; p++) y += para_px(p); if (p == doc.count && y < vh - 30) { top_off -= vh - 30 - y; if (top_off < 0 && !top_p) top_off = 0; fix_top(); } } compare(); view_bars(); view_caret();
}
void view_bars(void)
{
    static u16 was = NOBODY; long all = total_height(), y = y_of(top_p) + UMUL((u16)MIN(top_off, 30000), 15) * 100 / zoom; u16 s = all > 0 ? (u16)(y / ((all >> 10) + 1)) : 0; if (s > 1000) s = 1000; if (s != was) SetScrollPos(paper, SB_VERT, was = s, TRUE);
}

/* ---- the caret ---- */
static u16 line_no(Pos p) { u16 n, i; Line FAR *l = lines_of(p.p, &n); for (i = 0; i + 1 < n && p.i >= l[i].to; i++) ; return i; }
int caret_x(Pos p) { u16 n = line_no(p); places(p.p, n); return sx[p.i - line_.from]; }
static int ch;
void view_caret(void)
{
    u16 i, n; int x, y = -1000, h; Screen *f; Look l; if (GetFocus() != paper || !ready_) return; n = line_no(at); x = caret_x(at) - hx; l = now_set ? now : look_at(at.p, at.i, 1); f = screen_font(l); h = f->asc + f->desc;
    for (i = 0; i < nseen; i++) if (seen[i].p == at.p && seen[i].n == n) { y = seen[i].y + seen[i].base - f->asc + f->dn; break; } if (h != ch) { CreateCaret(paper, NULL, zoom > 120 ? 2 : 1, h); ch = h; ShowCaret(paper); } SetCaretPos(x, y);
}
void caret_begin(void) { ch = 0; view_caret(); }
void caret_end(void) { DestroyCaret(); ch = 0; }
void view_show(u8 middle)
{
    u16 i, n; int x, h = 0, o = hx; long y; u8 how = 3; lay_sync(); n = line_no(at); compare();
    for (i = 0; i < nseen; i++) if (seen[i].p == at.p && seen[i].n == n) { h = seen[i].h; if (seen[i].y >= 0 && seen[i].y + h <= vh) how = 0; else how = seen[i].y < 0 ? 1 : 2; break; }
    if (how == 3) { how = at.p < top_p || (at.p == top_p && line_px(at.p, n) < top_off) ? 1 : 2; { u16 c; Line FAR *l = lines_of(at.p, &c); h = PX(l[n].h) + (n ? 0 : before_px(rec(at.p))); } }
    if (how) { y = line_px(at.p, n); top_p = at.p; top_off = y; if (how == 2) top_off -= vh - h; if (middle) top_off += how == 1 ? -(vh / 3) : vh / 2; fix_top(); compare(); view_bars(); }
    x = caret_x(at); if (x - hx > vw - 8) hx = x - vw + 60; else if (x - hx < GUTTER / 2) hx = MAX(0, x - 100); if (x < vw - 60 && GUTTER + text_width() < vw) hx = 0; if (hx != o) { SetScrollPos(paper, SB_HORZ, hx, TRUE); InvalidateRect(paper, NULL, FALSE); InvalidateRect(ruler, NULL, TRUE); UpdateWindow(paper); } view_caret();
}
static Pos in_line(u16 p, u16 n, int x)
{
    Pos o; u16 i, m; places(p, n); m = line_.to - line_.from; o.p = p; for (i = 0; i < m && x >= (sx[i] + sx[i + 1]) / 2; i++) ; if (i == m && m && (line_.to < len_of(p) || TEXT(rec(p))[line_.to - 1] == NEWLINE)) i--; o.i = line_.from + i; return o;
}
Pos view_hit(int x, int y)
{
    u16 i; for (i = 0; i + 1 < nseen && y >= seen[i].y + seen[i].h; i++) ; if (!nseen) return at; return in_line(seen[i].p, seen[i].n, x + hx);
}
Pos by_line(Pos p, int d, int x)                /* so many lines further, there */
{
    u16 n = line_no(p), c; while (d < 0) { if (n) n--; else if (p.p) { p.p--; lines_of(p.p, &c); n = c - 1; } else { p.i = 0; return p; } d++; }
    while (d > 0) { lines_of(p.p, &c); if (n + 1 < c) n++; else if (p.p + 1 < doc.count) { p.p++; n = 0; } else { p.i = len_of(p.p); return p; } d--; } return in_line(p.p, n, x);
}
Pos line_end(Pos p, u8 end) { u16 c, n = line_no(p); Line FAR *l = lines_of(p.p, &c) + n; if (!end) p.i = l->from; else p.i = n + 1 == c || l->to == l->from ? l->to : l->to - 1; return p; }
u16 line_page(void) { return npages ? page_of(at.p, line_no(at)) : 0; }
