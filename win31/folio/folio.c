/* folio.c - a word processor for Windows 3.1 on a 286: the window, files, the clipboard, the menu
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "folio.h"
#include "file.h"
#include "hot.h"
#include <commdlg.h>
#include <shellapi.h>
#include <dos.h>
#include <direct.h>
#include <stdio.h>

HINSTANCE inst; HWND frame, paper, bar, ruler, status; int lang = ENGLISH; Pos at, mark; Look now; u8 now_set, printing;
static HMENU menu; static HACCEL accel; static u8 show_ruler = 1, show_bar = 1; static char path[100], recent[4][100]; static u8 must_name; static u8 paper_letter;
static const char ini[] = "FOLIO.INI", app[] = "Folio";
char *text(int id) { static char b[400]; b[0] = 0; LoadString(inst, lang + id, b, sizeof b); return b; }

/* ---- memory: some of it stays for the rest of Windows ---- */
#define SPARE 250000L
u32 mem_left(void) { u32 n = GetFreeSpace(0); return n > SPARE ? n - SPARE : 0; }
void FAR *mem_big(u16 size)
{
    HGLOBAL h; void FAR *p; if (mem_left() < size || !(h = GlobalAlloc(GMEM_MOVEABLE, size))) return NULL; p = GlobalLock(h); if (!p) GlobalFree(h); return p;
}
void mem_free(void FAR *p) { HGLOBAL h; if (!p) return; h = (HGLOBAL)LOWORD(GlobalHandle(FP_SEG(p))); GlobalUnlock(h); GlobalFree(h); }

/* ---- files, or a block of memory for the clipboard ---- */
static HFILE in_ = HFILE_ERROR, out_ = HFILE_ERROR; u32 file_size; static HGLOBAL mh; static u32 mlen, mcap, mat; static u8 FAR *mp; static u8 to_mem, from_mem;
static u8 FAR *spot(u32 o) { return (u8 FAR *)MK_FP(FP_SEG(mp) + ((u16)(o >> 16) << 3), (u16)o); }
u16 file_read(void FAR *to, u16 n)
{
    u16 k, m; if (!from_mem) { n = _lread(in_, to, n); return n == (u16)HFILE_ERROR ? 0 : n; } if (mat >= file_size) return 0; if (file_size - mat < n) n = (u16)(file_size - mat);
    for (k = 0; k < n; k += m) { m = n - k; if ((u16)mat && m > (u16)(0 - (u16)mat)) m = 0 - (u16)mat; fmemcpy((u8 FAR *)to + k, spot(mat), m); mat += m; } return n;
}
void file_seek(u32 to) { if (from_mem) mat = to; else _llseek(in_, to, 0); }
u8 file_write(const void FAR *p, u16 n)
{
    u16 k, m; if (!to_mem) return _lwrite(out_, (LPCSTR)p, n) == n; if (mlen + n + 1 > mcap) { HGLOBAL h; GlobalUnlock(mh); mcap += 32768ul; if (GetFreeSpace(0) < mcap + 100000ul || !(h = GlobalReAlloc(mh, mcap, GMEM_MOVEABLE))) { mp = (u8 FAR *)GlobalLock(mh); return 0; } mh = h; mp = (u8 FAR *)GlobalLock(mh); }
    for (k = 0; k < n; k += m) { m = n - k; if ((u16)mlen && m > (u16)(0 - (u16)mlen)) m = 0 - (u16)mlen; fmemcpy(spot(mlen), (const u8 FAR *)p + k, m); mlen += m; } return 1;
}
void file_back(u32 to) { if (to_mem) mlen = to; else _llseek(out_, to, 0); }

u32 font_table(u8 font, u8 style, const char *tag, u32 from, void FAR *to, u16 n)
{
    static HFONT h; static u8 hf = 255, hs; static HDC dc; HFONT o; DWORD t, r;
    if (font == 255) { if (h) DeleteObject(h); h = NULL; hf = 255; return 0; }
    if (!h || hf != font || hs != style) { if (h) DeleteObject(h); h = CreateFont(-64, 0, 0, 0, style & BOLD ? 700 : 400, (style & ITALIC) != 0, 0, 0, !strcmp(fonts[font], "Symbol") || !strcmp(fonts[font], "Wingdings") ? SYMBOL_CHARSET : ANSI_CHARSET, OUT_TT_PRECIS, 0, 0, 0, fonts[font]); hf = font; hs = style; }
    dc = GetDC(NULL); o = SelectObject(dc, h); t = tag ? *(const DWORD FAR *)tag : 0; r = GetFontData(dc, t, from, to, n); SelectObject(dc, o); ReleaseDC(NULL, dc); return r == 0xFFFFFFFFul ? 0 : r;
}
void font_plain(u8 font, u8 style, Face *f)     /* a font without a TrueType file: as wide as on the screen */
{
    HDC dc = GetDC(NULL); HFONT h = CreateFont(-64, 0, 0, 0, style & BOLD ? 700 : 400, (style & ITALIC) != 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, fonts[font]), o = SelectObject(dc, h); TEXTMETRIC t; int w[256], i, em; GetTextMetrics(dc, &t); GetCharWidth(dc, 0, 255, w); em = MAX(1, t.tmHeight - t.tmInternalLeading);
    for (i = 0; i < 256; i++) f->wid[i] = (u16)(UMUL(MAX(0, w[i] - t.tmOverhang), 2048) / em); f->asc = (u16)(UMUL(t.tmAscent, 2048) / em); f->desc = (u16)(UMUL(t.tmDescent, 2048) / em); f->gap = (u16)(UMUL(t.tmExternalLeading, 2048) / em); SelectObject(dc, o); DeleteObject(h); ReleaseDC(NULL, dc);
}
static char *file_name(char *p) { char *n = p; for (; *p; p++) if (*p == '\\' || *p == ':') n = p + 1; return n; }
void stamp(char what, char *s)
{
    struct dosdate_t d; struct dostime_t t; char p[4]; if (what == 'f') { strncpy(s, *path ? file_name(path) : text(T_NONAME), 39); s[39] = 0; return; }
    if (what == 't') { _dos_gettime(&t); wsprintf(s, "%d:%02d", t.hour, t.minute); return; }
    _dos_getdate(&d); if (what == 'l') { wsprintf(s, lang == SPANISH ? "%d de %s de %d" : "%d %s %d", d.day, (LPSTR)text(T_WORDS + 9 + d.month), d.year); return; }
    GetProfileString("intl", "sDate", "/", p, 3); switch (GetProfileInt("intl", "iDate", 0)) { case 0: wsprintf(s, "%d%s%d%s%d", d.month, (LPSTR)p, d.day, (LPSTR)p, d.year); break; case 1: wsprintf(s, "%d%s%d%s%d", d.day, (LPSTR)p, d.month, (LPSTR)p, d.year); break; default: wsprintf(s, "%d%s%02d%s%02d", d.year, (LPSTR)p, d.month, (LPSTR)p, d.day); }
}

/* ---- what is selected ---- */
void selection(Pos *a, Pos *b) { if (BEFORE(at, mark)) { *a = at; *b = mark; } else { *a = mark; *b = at; } }
static int goal = -1;                           /* where the caret goes up and down */
static void caret_to(Pos p, u8 keep) { at = p; if (!keep) mark = at; now_set = 0; goal = -1; view_show(0); }
Look look_now(void) { Pos a, b; if (now_set) return now; if (!SELECTED) return look_at(at.p, at.i, 1); selection(&a, &b); if (a.i < len_of(a.p)) a.i++; return look_at(a.p, a.i, 1); }
static void title(void) { char b[60]; static char was[60]; wsprintf(b, "Folio - %s%s", (LPSTR)(*path ? file_name(path) : text(T_NONAME)), (LPSTR)(changed ? " *" : "")); if (strcmp(b, was)) { strcpy(was, b); SetWindowText(frame, b); } }
static u8 quiet;                                /* nobody is there to answer */
static int box(int id, int how) { return quiet ? IDOK : MessageBox(frame, text(id), app, how); }
static void no_room(void) { if (full) { full = 0; box(T_MEMORY, MB_OK | MB_ICONEXCLAMATION); } }
static DWORD last_change; static u8 to_recover;
void after(void) { mark = at; goal = -1; view_show(0); title(); bar_words(); no_room(); last_change = GetTickCount(); to_recover = 1; }
static void after_sel(void) { goal = -1; view_update(); view_caret(); title(); no_room(); last_change = GetTickCount(); to_recover = 1; }     /* the same is still selected */
void set_look(Look mask, Look be)
{
    Pos a, b; selection(&a, &b); if (!SELECTED) { now = (look_now() & ~mask) | be; now_set = 1; view_caret(); bar_state(); return; } step(K_OTHER, at); do_look(a, b, mask, be); step_done(at); now_set = 0; after_sel();
}
static void toggle(u8 f) { Look l = look_now(), m = LOOK(0, 0, f, 0); if (f & (SUPER | SUB)) m = LOOK(0, 0, SUPER | SUB, 0); set_look(m, FLAGS(l) & f ? 0 : LOOK(0, 0, f, 0)); }
static void paras(Pos *a, Pos *b) { selection(a, b); if (b->p > a->p && !b->i) b->p--; }
void set_props(void (*f)(Props FAR *p)) { Pos a, b; paras(&a, &b); step(K_OTHER, at); do_props(a.p, b.p, f); step_done(at); after_sel(); }
static i16 prop_; static void f_align(Props FAR *p) { p->align = (u8)prop_; } static void f_line(Props FAR *p) { p->line = prop_; }
static void f_list(Props FAR *p) { if (p->list == (u8)prop_ || !prop_) { p->list = NO_LIST; if (p->first < 0) { p->left += p->first; if (p->left < 0) p->left = 0; p->first = 0; } } else { if (!p->list && p->first >= 0) { p->left += p->first + 360; p->first = -360; } p->list = (u8)prop_; } }
static void f_in(Props FAR *p) { i16 l = p->left + prop_; if (l > 8000) return; if (l + p->first < 0) l = -p->first; p->left = l < 0 ? 0 : l; if (p->list) p->level = (u8)MIN(3, MAX(0, (int)p->level + (prop_ > 0 ? 1 : -1))); }
static void f_break(Props FAR *p) { p->flags |= PAGE_BEFORE; } static void f_no_break(Props FAR *p) { p->flags &= ~PAGE_BEFORE; } static void f_flat(Props FAR *p) { p->left = p->first = 0; }
static u8 style_; static void f_style(Props FAR *p) { p->style = style_; p->before = st_[style_].before; p->after = st_[style_].after; p->align = style_ == TITLE ? CENTRE : p->align == CENTRE ? LEFT : p->align; if (style_) p->flags |= KEEP_NEXT; else p->flags &= ~KEEP_NEXT; }
void set_style(u8 s)
{
    Pos a, b; Look l; paras(&a, &b); a.i = 0; b.i = len_of(b.p); style_ = s; l = s ? LOOK(font_of("Arial"), st_[s].size, BOLD, 0) : plain_look; step(K_OTHER, at); do_props(a.p, b.p, f_style); if (a.p != b.p || b.i) do_look(a, b, LOOK(255, 255, BOLD | ITALIC, 255), l); step_done(at); if (a.p == b.p && !b.i) { now = l; now_set = 1; } after_sel();
}

/* ---- writing ---- */
static void rub_out(void) { Pos a, b; selection(&a, &b); at = do_delete(a, b); mark = at; }
static u8 begin_with(Pos p, const char *s) { u16 n = (u16)strlen(s); return p.i == n && !fmemcmp(TEXT(rec(p.p)), (const u8 FAR *)s, n); }
static void put_in(const u8 *s, u16 n)
{
    Look l = look_now(); if (SELECTED) { step(K_OTHER, at); rub_out(); } else step(K_TYPE, at); at = do_insert(at, (const u8 FAR *)s, n, l); mark = at; step_done(at); now_set = 0;
    if (n == 1 && s[0] == ' ' && at.i <= 4 && !rec(at.p)->p.list) {     /* "* " and "1. " at the beginning make a list, "# " a heading; Ctrl+Z gives them back */
        u8 k = begin_with(at, "* ") || begin_with(at, "- ") ? BULLET : begin_with(at, "1. ") ? NUMBER : 0; if (k) { Pos o = at; step(K_OTHER, at); o.i = 0; at = do_delete(o, at); prop_ = k; do_props(at.p, at.p, f_list); step_done(at); }
        if (rec(at.p)->p.style == NORMAL) for (k = HEAD1; k <= HEAD3; k++) if (begin_with(at, "### " + 3 - k)) { Pos o = at; step(K_OTHER, at); o.i = 0; at = mark = do_delete(o, at); step_done(at); after(); set_style(k); return; }
    }
    after();
}
static void enter(void)
{
    Look l = look_now(); Props p; fmemcpy(&p, &rec(at.p)->p, sizeof p); if (!SELECTED && p.list && !len_of(at.p)) { prop_ = 0; step(K_OTHER, at); do_props(at.p, at.p, f_list); step_done(at); after(); return; }
    step(K_OTHER, at); if (SELECTED) rub_out(); if (p.style && at.i == len_of(at.p)) { l = plain_look; } at = do_insert(at, (const u8 FAR *)"\r", 1, l); if (p.style && !len_of(at.p)) { style_ = NORMAL; do_props(at.p, at.p, f_style); } mark = at; step_done(at); now = l; after(); now_set = p.style != 0; view_caret();
}
static u8 kind_at(Pos p) { u8 c = TEXT(rec(p.p))[p.i]; return c <= 32 || c == 160 ? 0 : is_letter(c) || (c >= '0' && c <= '9') ? 1 : 2; }
static Pos word_right(Pos p) { u16 n = len_of(p.p); u8 k; if (p.i >= n) { if (p.p + 1 < doc.count) { p.p++; p.i = 0; } return p; } k = kind_at(p); while (p.i < n && kind_at(p) == k) p.i++; while (p.i < n && !kind_at(p)) p.i++; return p; }
static Pos word_left(Pos p) { u8 k; if (!p.i) { if (p.p) { p.p--; p.i = len_of(p.p); } return p; } p.i--; while (p.i && !kind_at(p)) p.i--; k = kind_at(p); while (p.i) { p.i--; if (kind_at(p) != k) { p.i++; break; } } return p; }
static Pos left_of(Pos p) { if (p.i) p.i--; else if (p.p) { p.p--; p.i = len_of(p.p); } return p; }
static Pos right_of(Pos p) { if (p.i < len_of(p.p)) p.i++; else if (p.p + 1 < doc.count) { p.p++; p.i = 0; } return p; }
static void erase(u8 back, u8 word)
{
    Pos o; Rec FAR *r; if (SELECTED) { step(K_OTHER, at); rub_out(); step_done(at); after(); return; }
    if (back && !at.i) {                        /* first what is before the text goes: the mark of a list, a new page, the indent */
        void (*f)(Props FAR *) = NULL; r = rec(at.p); if (r->p.list) { prop_ = 0; f = f_list; } else if (r->p.flags & PAGE_BEFORE) f = f_no_break; else if (r->p.left || r->p.first) f = f_flat; if (f) { step(K_OTHER, at); do_props(at.p, at.p, f); step_done(at); after(); return; }
    }
    o = back ? (word ? word_left(at) : left_of(at)) : (word ? word_right(at) : right_of(at)); if (o.p == at.p && o.i == at.i) return; step(word || o.p != at.p ? K_OTHER : K_ERASE, at); if (back) at = do_delete(o, at); else at = do_delete(at, o); mark = at; step_done(at); after();
}
static void typed(char c)
{
    static u8 b[40]; u16 n = 0; MSG m; if (c == 8) { erase(1, 0); return; } if (c == 127) { erase(1, 1); return; }
    if (c == 13 && GetKeyState(VK_SHIFT) < 0) c = NEWLINE; else if (c == 13) { enter(); return; } else if (c == 10) { command(I_BREAK); return; } else if (c < 32 && c != 9 && (u8)c < 128) return;
    if (c == 9 && !SELECTED && !at.i && rec(at.p)->p.list) { command(GetKeyState(VK_SHIFT) < 0 ? F_OUT : F_IN); return; }
    b[n++] = (u8)c; while (n < 32 && c != ' ' && PeekMessage(&m, paper, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE | PM_NOYIELD)) {      /* what was typed meanwhile goes in at once */
        if (m.message == WM_KEYUP) { PeekMessage(&m, paper, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE | PM_NOYIELD); continue; } if (m.message == WM_KEYDOWN && ((m.wParam >= 'A' && m.wParam <= 'Z') || m.wParam == VK_SPACE) && GetKeyState(VK_CONTROL) >= 0) { PeekMessage(&m, paper, WM_KEYFIRST, WM_KEYLAST, PM_REMOVE | PM_NOYIELD); TranslateMessage(&m); continue; }
        if (m.message != WM_CHAR || (u8)m.wParam < 32 || m.wParam == 127) break; PeekMessage(&m, paper, WM_CHAR, WM_CHAR, PM_REMOVE | PM_NOYIELD); b[n++] = (u8)m.wParam; if (m.wParam == ' ') break;
    } put_in(b, n);
}
static int page_lines(void) { return MAX(1, vh / MAX(8, PX(300)) - 1); }
static void key(WPARAM k)
{
    u8 c = GetKeyState(VK_CONTROL) < 0, s = GetKeyState(VK_SHIFT) < 0; Pos p = at, a, b; int g = goal;
    switch (k) {
    case VK_LEFT: if (c) p = word_left(p); else if (SELECTED && !s) { selection(&a, &b); p = a; } else p = left_of(p); break;
    case VK_RIGHT: if (c) p = word_right(p); else if (SELECTED && !s) { selection(&a, &b); p = b; } else p = right_of(p); break;
    case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT: if (g < 0) g = caret_x(at); if (c && k == VK_UP) { if (p.i) p.i = 0; else if (p.p) { p.p--; p.i = 0; } break; } if (c && k == VK_DOWN) { if (p.p + 1 < doc.count) { p.p++; p.i = 0; } break; }
        if (k == VK_PRIOR || k == VK_NEXT) { p = by_line(at, k == VK_PRIOR ? -page_lines() : page_lines(), g); view_scroll(k == VK_PRIOR ? -(long)(vh - 30) : vh - 30); } else p = by_line(at, k == VK_UP ? -1 : 1, g); break;
    case VK_HOME: if (c) { p.p = p.i = 0; } else p = line_end(p, 0); break; case VK_END: if (c) { p.p = doc.count - 1; p.i = len_of(p.p); } else p = line_end(p, 1); break;
    case VK_DELETE: if (s) command(E_CUT); else erase(0, c); return; case VK_INSERT: if (c) command(E_COPY); else if (s) command(E_PASTE); return; default: return;
    }
    caret_to(p, s); if (k == VK_UP || k == VK_DOWN || k == VK_PRIOR || k == VK_NEXT) goal = g;
}

/* ---- the mouse ---- */
static u8 dragging, by_words; static Pos word_a, word_b;
static void drag_to(int x, int y)
{
    Pos p = view_hit(x, y); if (by_words) { Pos a = p, b = p; if (BEFORE(p, word_a)) { while (a.i && kind_at(left_of(a)) == 1) a.i--; mark = word_b; p = a; } else { while (b.i < len_of(b.p) && kind_at(b) == 1) b.i++; mark = word_a; p = BEFORE(b, word_b) ? word_b : b; } } if (p.p == at.p && p.i == at.i) return; at = p; now_set = 0; goal = -1; view_update(); view_caret();
}
static void press(int x, int y, u8 twice)
{
    Pos p = view_hit(x, y), a, b; SetFocus(paper); by_words = 0; if (x + hx < GUTTER - 2) { mark = line_end(p, 0); at = line_end(p, 1); if (at.i == len_of(at.p) && at.p + 1 < doc.count) { at.p++; at.i = 0; } now_set = 0; view_update(); view_caret(); return; }
    if (twice) { u16 n = len_of(p.p); u8 k; a = b = p; if (n) { if (a.i == n) a.i--; k = kind_at(a); b = a; while (a.i && kind_at(left_of(a)) == k) a.i--; while (b.i < n && kind_at(b) == k) b.i++; } mark = a; at = b; word_a = a; word_b = b; by_words = 1; now_set = 0; goal = -1; view_update(); view_caret(); } else caret_to(p, GetKeyState(VK_SHIFT) < 0);
    dragging = 1; SetCapture(paper); SetTimer(paper, 1, 60, NULL);
}

/* ---- files ---- */
static HCURSOR was_c; HCURSOR busy(void) { return was_c = SetCursor(LoadCursor(NULL, IDC_WAIT)); } static void ready(void) { SetCursor(was_c); InvalidateRect(status, NULL, FALSE); }
static void fresh_page(void) { page.w = paper_letter ? 12240 : 11906; page.h = paper_letter ? 15840 : 16838; page.left = page.right = page.top = page.bottom = 1440; page.head[0] = page.foot[0] = 0; }
static void empty(void) { doc_new(); font_table(255, 0, NULL, 0, NULL, 0); faces_forget(); fonts_forget(); nfonts = ncolours = 0; font_of("Times New Roman"); font_of("Arial"); font_of("Courier New"); plain_look = LOOK(0, 24, 0, 0); fresh_page(); doc_new(); lost = 0; must_name = 0; path[0] = 0; }
static void show_new(void) { at.p = at.i = 0; mark = at; now_set = 0; goal = -1; hx = 0; lay_sync(); page_all_again(); view_top(0, 0); view_all(); bar_forget(); bar_state(); bar_words(); title(); InvalidateRect(ruler, NULL, FALSE); }
static void recover_name(char *b) { GetWindowsDirectory(b, 80); if (b[strlen(b) - 1] != '\\') strcat(b, "\\"); strcat(b, "FOLIO.SAV"); }
static void forget_recover(void) { char b[100]; recover_name(b); remove(b); to_recover = 0; }
static void add_recent(const char *p)
{
    int i, k; char b[100]; if (!*p) return; strcpy(b, p); for (i = 0; i < 3 && strcmp(recent[i], b); i++) ; for (k = i; k; k--) strcpy(recent[k], recent[k - 1]); strcpy(recent[0], b); for (i = 0; i < 4; i++) { char n[8]; wsprintf(n, "File%d", i + 1); WritePrivateProfileString(app, n, recent[i][0] ? recent[i] : NULL, ini); }
}
static void menu_recent(void) { HMENU f = GetSubMenu(menu, 0); int i; char b[110]; for (i = 0; i < 4; i++) DeleteMenu(f, M_LAST + i, MF_BYCOMMAND); for (i = 0; i < 4 && recent[i][0]; i++) { wsprintf(b, "&%d %s", i + 1, (LPSTR)recent[i]); InsertMenu(f, M_EXIT, MF_BYCOMMAND | MF_STRING, M_LAST + i, b); } }
static u8 as_of(const char *n)
{
    static const struct { char e[6]; u8 as; } t[] = { { ".DOC", AS_DOCX }, { ".DOCX", AS_DOCX }, { ".TXT", AS_TXT }, { ".ASC", AS_TXT }, { ".INI", AS_TXT }, { ".BAT", AS_TXT }, { ".SYS", AS_TXT }, { ".MD", AS_MD }, { ".MAR", AS_MD }, { ".MKD", AS_MD }, { ".PDF", AS_PDF } }; const char *e = strrchr(n, '.'); u8 i; if (e) for (i = 0; i < sizeof t / sizeof t[0]; i++) if (!stricmp(e, t[i].e)) return t[i].as; return AS_RTF;
}
static u8 open_file(const char *name)
{
    static Seq s; int e; char n[100]; strncpy(n, name, 99); n[99] = 0; AnsiUpper(n); in_ = _lopen(n, OF_READ | OF_SHARE_DENY_WRITE); if (in_ == HFILE_ERROR) { box(T_CANTOPEN, MB_OK | MB_ICONEXCLAMATION); return 0; }
    busy(); empty(); file_size = _llseek(in_, 0, 2); from_mem = 0; memset(&s, 0, sizeof s); e = load(&s, as_of(n)); _lclose(in_); in_ = HFILE_ERROR; ready(); if (e) { full = 0; fresh_page(); show_new(); if (e != E_STOP) box(e == E_FORMAT ? T_FORMAT : e == E_MEMORY ? T_MEMORY : T_DAMAGED, MB_OK | MB_ICONEXCLAMATION); return 0; }
    doc_take(&s); strcpy(path, n); must_name = (lost & L_WRITE) != 0; show_new(); add_recent(path); menu_recent(); if (lost & L_ASK && !quiet) { char b[400]; strcpy(b, text(T_LOST)); if (lost & L_TABLE) strcat(b, text(T_TABLES)); if (lost & L_PICTURE) strcat(b, text(T_PICTURES)); if (lost & L_OTHER) strcat(b, text(T_OTHERS)); if (lost & L_SIGNS) strcat(b, text(T_SIGNS)); MessageBox(frame, b, app, MB_OK | MB_ICONINFORMATION); } return 1;
}
static u8 write_file(const char *n, u8 as)      /* first beside it, so that a mistake leaves the old one */
{
    char t[100], *p; int e; strcpy(t, n); p = file_name(t); strcpy(p, "FOLIO$$$.TMP"); out_ = _lcreat(t, 0); if (out_ == HFILE_ERROR) { box(T_CANTSAVE, MB_OK | MB_ICONEXCLAMATION); return 0; } busy(); to_mem = 0; lay_sync(); e = save(as); if (_lclose(out_) == HFILE_ERROR && !e) e = E_OPEN; ready();
    if (!e) { remove(n); if (rename(t, n)) e = E_OPEN; } else remove(t); if (e) { if (e != E_STOP) box(e == E_MEMORY ? T_MEMORY : T_CANTSAVE, MB_OK | MB_ICONEXCLAMATION); return 0; } return 1;
}
static u8 ask_name(char *b, u8 open, int filter, int nth)
{
    OPENFILENAME o; static char f[260]; char *p; memset(&o, 0, sizeof o); strcpy(f, text(filter)); for (p = f; *p; p++) if (*p == '|') *p = 0; o.lStructSize = sizeof o; o.hwndOwner = frame; o.lpstrFilter = f; o.nFilterIndex = nth; o.lpstrFile = b; o.nMaxFile = 99; o.Flags = OFN_HIDEREADONLY | (open ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOREADONLYRETURN);
    o.lpstrDefExt = filter == T_PDFFILTER ? "PDF" : open ? NULL : nth == 2 ? "DOC" : nth == 3 ? "TXT" : nth == 4 ? "MD" : "RTF"; if (!(open ? GetOpenFileName(&o) : GetSaveFileName(&o))) return 0; if (!open && filter == T_SAVEFILTER && o.nFilterIndex != (DWORD)nth && (p = strrchr(b, '.')) != NULL) { static const char *const e[] = { ".RTF", ".DOC", ".TXT", ".MD" }; if (o.nFilterIndex >= 1 && o.nFilterIndex <= 4 && as_of(b) != (u8)(o.nFilterIndex - 1)) strcpy(p, e[o.nFilterIndex - 1]); } return 1;
}
static u8 save_as(void)
{
    char b[100], *p; u8 as; strcpy(b, path); as = *path ? as_of(path) : AS_RTF; if (must_name && (p = strrchr(b, '.')) != NULL) strcpy(p, ".RTF"); if (!ask_name(b, 0, T_SAVEFILTER, as == AS_DOCX ? 2 : as == AS_TXT ? 3 : as == AS_MD ? 4 : 1)) return 0; AnsiUpper(b); as = as_of(b); if (!write_file(b, as)) return 0;
    if (as == AS_PDF) return 1; strcpy(path, b); changed = 0; must_name = 0; lost = 0; forget_recover(); title(); add_recent(path); menu_recent(); return 1;
}
static u8 is_plain(void) { u16 p; Look l = plain_look; for (p = 0; p < doc.count; p++) { Rec FAR *r = rec(p); if (r->nr > 1 || (r->nr && RUNS(r)->l != l) || fmemcmp(&r->p, &plain, 30)) return 0; } return 1; }
static u8 save_it(void)
{
    if (!*path || must_name) return save_as(); if (lost & L_ASK && MessageBox(frame, text(T_LOST + 50), app, MB_YESNO | MB_ICONQUESTION) != IDYES) return save_as(); if (as_of(path) == AS_TXT && !is_plain() && box(T_PLAINLOSES, MB_YESNO | MB_ICONQUESTION) != IDYES) return save_as(); if (as_of(path) == AS_MD && !md_fits() && box(T_MARKLOSES, MB_YESNO | MB_ICONQUESTION) != IDYES) return save_as();
    if (!write_file(path, as_of(path))) return 0; changed = 0; lost = 0; forget_recover(); title(); return 1;
}
static u8 may_go(void) { char b[200]; int r; if (!changed) return 1; { char n[40]; n[0] = 0; if (*path) wsprintf(n, " %s", (LPSTR)file_name(path)); wsprintf(b, text(T_SAVEIT), (LPSTR)n); } r = MessageBox(frame, b, app, MB_YESNOCANCEL | MB_ICONQUESTION); if (r == IDYES) return save_it(); if (r == IDNO) { forget_recover(); return 1; } return 0; }
static void keep_safe(void)                     /* now and then, if nothing is typed */
{
    static DWORD last, took; DWORD t = GetTickCount(); char b[100]; int e; if (!to_recover || !changed || t - last < 30000 + took * 30 || t - last_change < 2000) return; recover_name(b); out_ = _lcreat(b, 0); if (out_ == HFILE_ERROR) return; printing = 2; to_mem = 0; e = save(AS_RTF); printing = 0; _lclose(out_); if (e) remove(b); else to_recover = 0; last = GetTickCount(); took = last - t; InvalidateRect(status, NULL, FALSE);
}

/* ---- the clipboard ---- */
static UINT cf_rtf;
static u8 block(void) { mcap = 16384; mlen = 0; mh = GlobalAlloc(GMEM_MOVEABLE, mcap); if (!mh) return 0; mp = (u8 FAR *)GlobalLock(mh); to_mem = 1; return 1; }
static HGLOBAL block_end(u8 ok) { u8 z = 0; to_mem = 0; if (ok) { to_mem = 1; ok = file_write((u8 FAR *)&z, 1); to_mem = 0; } GlobalUnlock(mh); if (!ok) { GlobalFree(mh); return NULL; } return mh; }
static void text_out(Pos a, Pos b) { u16 p, i, x, e, k; out_file(); for (p = a.p; p <= b.p; p++) { Rec FAR *r = rec(p); u8 FAR *t = TEXT(r); x = p == a.p ? a.i : 0; e = p == b.p ? b.i : r->len; for (i = k = x; i <= e; i++) if (i == e || t[i] == NEWLINE) { put(t + k, i - k); k = i + 1; if (i < e || p < b.p) puts_("\r\n"); } } out_flush(); }
static u8 copy(void)
{
    Pos a, b; HGLOBAL t = NULL, r = NULL; if (!SELECTED) return 0; selection(&a, &b); busy();
    if (block()) { u8 ok = 0; if (!setjmp(bail)) { rtf_write(a, b, 0); ok = 1; } r = block_end(ok); } if (block()) { u8 ok = 0; if (!setjmp(bail)) { text_out(a, b); ok = 1; } t = block_end(ok); } ready(); if (!t && !r) { box(T_MEMORY, MB_OK | MB_ICONEXCLAMATION); return 0; }
    if (!OpenClipboard(frame)) return 0; EmptyClipboard(); if (r) SetClipboardData(cf_rtf, r); if (t) SetClipboardData(CF_TEXT, t); CloseClipboard(); return 1;
}
static void paste(u8 plainly)
{
    HANDLE h; static Seq s; u8 ok = 0; u32 n = 0; Look l = look_now(); if (!OpenClipboard(frame)) return; busy(); now_set = 0;
    if (!plainly && (h = GetClipboardData(cf_rtf)) != NULL) { mp = (u8 FAR *)GlobalLock(h); file_size = GlobalSize(h); from_mem = 1; memset(&s, 0, sizeof s); if (!setjmp(bail)) { in_file(); rtf_read(&s, 0); ok = 1; } else seq_free(&s); from_mem = 0; GlobalUnlock(h); if (ok) { step(K_OTHER, at); if (SELECTED) rub_out(); at = do_paste(at, &s); step_done(at); } }
    if (!ok && (h = GetClipboardData(CF_TEXT)) != NULL) { mp = (u8 FAR *)GlobalLock(h); file_size = GlobalSize(h); while (n < file_size && *spot(n)) n++; step(K_OTHER, at); if (SELECTED) rub_out(); at = do_insert(at, mp, n, l); step_done(at); GlobalUnlock(h); }
    CloseClipboard(); ready(); after();
}

/* ---- searching ---- */
static FINDREPLACE fr; static char what[80], with[80]; static HWND find_box; static UINT find_msg;
static u8 find_how(void) { return (fr.Flags & FR_MATCHCASE ? F_CASE : 0) | (fr.Flags & FR_WHOLEWORD ? F_WORD : 0); }
static u8 look_for(u8 back)
{
    Pos a, b, p; u8 r; if (!what[0]) return 0; selection(&a, &b); p = back ? a : b; busy(); r = find(&p, what, find_how(), back); if (!r) { p.p = back ? doc.count - 1 : 0; p.i = back ? len_of(p.p) : 0; r = find(&p, what, find_how(), back); } ready();
    if (!r) { char m[160]; wsprintf(m, text(T_NOTFOUND), (LPSTR)what); MessageBox(find_box ? find_box : frame, m, app, MB_OK | MB_ICONINFORMATION); return 0; } mark = p; at = p; at.i += (u16)strlen(what); now_set = 0; goal = -1; view_show(1); return 1;
}
static u8 is_found(void) { Pos a, b, p; u16 n = (u16)strlen(what); selection(&a, &b); if (a.p != b.p || b.i - a.i != n || !n) return 0; p = a; return find(&p, what, find_how(), 0) && p.p == a.p && p.i == a.i; }
static void change_one(void) { Pos a, b; Look l; selection(&a, &b); l = look_at(a.p, a.i + 1, 1); at = do_delete(a, b); if (with[0]) at = do_insert(at, (u8 FAR *)with, strlen(with), l); mark = at; }
static void replace_all(void)
{
    Pos p; u16 n = 0; char b[80]; if (!what[0]) return; busy(); p.p = p.i = 0; step(K_OTHER, at); while (!full && find(&p, what, find_how(), 0)) { mark = p; at = p; at.i += (u16)strlen(what); change_one(); p = at; n++; if (working(p.p, doc.count)) break; } step_done(at); ready(); if (n) after(); wsprintf(b, text(T_REPLACED), n); MessageBox(find_box ? find_box : frame, b, app, MB_OK | MB_ICONINFORMATION);
}
static void find_dialog(u8 replace)
{
    Pos a, b; if (find_box) { SetFocus(find_box); return; } selection(&a, &b); if (SELECTED && a.p == b.p && b.i - a.i < 79) { fmemcpy(what, TEXT(rec(a.p)) + a.i, b.i - a.i); what[b.i - a.i] = 0; }
    fr.lStructSize = sizeof fr; fr.hwndOwner = frame; fr.Flags = (fr.Flags & (FR_MATCHCASE | FR_WHOLEWORD)) | FR_DOWN; fr.lpstrFindWhat = what; fr.lpstrReplaceWith = with; fr.wFindWhatLen = fr.wReplaceWithLen = 79; find_box = replace ? ReplaceText(&fr) : FindText(&fr);
}
static void found(void)
{
    if (fr.Flags & FR_DIALOGTERM) { find_box = NULL; SetFocus(paper); return; } if (fr.Flags & FR_FINDNEXT) look_for(!(fr.Flags & FR_DOWN)); else if (fr.Flags & FR_REPLACE) { if (is_found()) { step(K_OTHER, at); change_one(); step_done(at); after(); } look_for(0); } else if (fr.Flags & FR_REPLACEALL) replace_all();
}

/* ---- dialogs ---- */
void centre(HWND d) { RECT r, f; GetWindowRect(d, &r); GetWindowRect(frame, &f); SetWindowPos(d, NULL, MAX(0, (f.left + f.right - r.right + r.left) / 2), MAX(0, (f.top + f.bottom - r.bottom + r.top) / 3), 0, 0, SWP_NOSIZE | SWP_NOZORDER); }
int dialog(int id, DLGPROC f) { FARPROC p = MakeProcInstance((FARPROC)f, inst); int r = DialogBox(inst, MAKEINTRESOURCE(lang + id), frame, (DLGPROC)p); FreeProcInstance(p); UpdateWindow(frame); return r; }
static void put_len(HWND d, int id, i16 t) { char b[16]; long v = (long)t * 100; i16 u = inches ? 1440 : 567; v = (v + (v < 0 ? -u / 2 : u / 2)) / u; wsprintf(b, "%s%d%c%02d", (LPSTR)(v < 0 ? "-" : ""), (int)(labs(v) / 100), lang == SPANISH ? ',' : '.', (int)(labs(v) % 100)); SetDlgItemText(d, id, b); }
static long hundredths(HWND d, int id) { char b[20], *p = b; long v = 0; u8 neg = 0, k = 0, dot = 0; GetDlgItemText(d, id, b, 18); while (*p == ' ') p++; if (*p == '-') { neg = 1; p++; } for (; *p; p++) { if (*p == '.' || *p == ',') dot = 1; else if (*p >= '0' && *p <= '9' && k < 2 && v < 100000l) { v = v * 10 + *p - '0'; if (dot) k++; } } while (k++ < 2) v *= 10; return neg ? -v : v; }
static i16 get_len(HWND d, int id) { long v = hundredths(d, id) * (inches ? 1440 : 567); v = (v + (v < 0 ? -50 : 50)) / 100; return (i16)MAX(-20000, MIN(20000, v)); }
BOOL FAR PASCAL __export dlg_about(HWND d, UINT m, WPARAM w, LPARAM l) { (void)l; if (m == WM_INITDIALOG) { centre(d); return TRUE; } if (m == WM_COMMAND && (w == IDOK || w == IDCANCEL)) { EndDialog(d, 0); return TRUE; } return FALSE; }
static Props asked;
static void f_para(Props FAR *p) { p->left = asked.left; p->right = asked.right; p->first = asked.first; p->before = asked.before; p->after = asked.after; p->line = asked.line; p->flags = asked.flags; if (p->left + p->first < 0) p->left = -p->first; }
BOOL FAR PASCAL __export dlg_para(HWND d, UINT m, WPARAM w, LPARAM l)
{
    static const u16 v[4] = { 240, 276, 360, 480 }; static const char *const n[4] = { "1", "1.15", "1.5", "2" }; int i; Pos a, b; (void)l;
    if (m == WM_INITDIALOG) { centre(d); paras(&a, &b); fmemcpy(&asked, &rec(a.p)->p, sizeof asked); put_len(d, I_1, asked.left); put_len(d, I_1 + 1, asked.right); put_len(d, I_1 + 2, asked.first); SetDlgItemInt(d, I_1 + 3, asked.before / 20, FALSE); SetDlgItemInt(d, I_1 + 4, asked.after / 20, FALSE); for (i = 0; i < 4; i++) { SendDlgItemMessage(d, I_1 + 5, CB_ADDSTRING, 0, (LPARAM)(LPSTR)n[i]); if (v[i] <= asked.line) SendDlgItemMessage(d, I_1 + 5, CB_SETCURSEL, i, 0); } CheckDlgButton(d, I_1 + 6, (asked.flags & KEEP_NEXT) != 0); CheckDlgButton(d, I_1 + 7, asked.flags & PAGE_BEFORE); return TRUE; }
    if (m != WM_COMMAND) return FALSE; if (w == IDCANCEL) { EndDialog(d, 0); return TRUE; } if (w != IDOK) return FALSE;
    asked.left = MAX(0, get_len(d, I_1)); asked.right = MAX(0, get_len(d, I_1 + 1)); asked.first = get_len(d, I_1 + 2); asked.before = MIN(200, GetDlgItemInt(d, I_1 + 3, NULL, FALSE)) * 20; asked.after = MIN(200, GetDlgItemInt(d, I_1 + 4, NULL, FALSE)) * 20; i = (int)SendDlgItemMessage(d, I_1 + 5, CB_GETCURSEL, 0, 0); if (i >= 0) asked.line = v[i];
    asked.flags = (IsDlgButtonChecked(d, I_1 + 6) ? KEEP_NEXT : 0) | (IsDlgButtonChecked(d, I_1 + 7) ? PAGE_BEFORE : 0); EndDialog(d, 1); return TRUE;
}
static const u16 sizes_[4][2] = { { 11906, 16838 }, { 12240, 15840 }, { 12240, 20160 }, { 8391, 11906 } };
BOOL FAR PASCAL __export dlg_page(HWND d, UINT m, WPARAM w, LPARAM l)
{
    static Page p; static const char *const n[4] = { "A4", "Letter", "Legal", "A5" }; int i, k; u16 t; (void)l;
    if (m == WM_INITDIALOG) { centre(d); p = page; k = -1; for (i = 0; i < 4; i++) { SendDlgItemMessage(d, I_1, CB_ADDSTRING, 0, (LPARAM)(LPSTR)n[i]); if (abs((int)MIN(p.w, p.h) - (int)sizes_[i][0]) < 30 && abs((int)MAX(p.w, p.h) - (int)sizes_[i][1]) < 30) k = i; } SendDlgItemMessage(d, I_1, CB_SETCURSEL, k, 0); CheckDlgButton(d, I_1 + 1, p.w > p.h); for (i = 0; i < 4; i++) put_len(d, I_1 + 2 + i, (&p.left)[i]); SetDlgItemText(d, I_1 + 6, p.head); SetDlgItemText(d, I_1 + 7, p.foot); SendDlgItemMessage(d, I_1 + 6, EM_LIMITTEXT, 78, 0); SendDlgItemMessage(d, I_1 + 7, EM_LIMITTEXT, 78, 0); return TRUE; }
    if (m != WM_COMMAND) return FALSE; if (w == IDCANCEL) { EndDialog(d, 0); return TRUE; } if (w != IDOK) return FALSE;
    p = page; i = (int)SendDlgItemMessage(d, I_1, CB_GETCURSEL, 0, 0); if (i >= 0) { p.w = sizes_[i][0]; p.h = sizes_[i][1]; } k = IsDlgButtonChecked(d, I_1 + 1) != 0; if (k != (p.w > p.h)) { t = p.w; p.w = p.h; p.h = t; } for (i = 0; i < 4; i++) (&p.left)[i] = MAX(0, get_len(d, I_1 + 2 + i)); GetDlgItemText(d, I_1 + 6, p.head, 79); GetDlgItemText(d, I_1 + 7, p.foot, 79);
    if (p.left + p.right + 1440u > p.w || p.top + p.bottom + 1440u > p.h) { MessageBeep(0); SetFocus(GetDlgItem(d, I_1 + 2)); return TRUE; } i = memcmp(&p, &page, sizeof p); page = p; EndDialog(d, i != 0); return TRUE;
}
BOOL FAR PASCAL __export dlg_goto(HWND d, UINT m, WPARAM w, LPARAM l) { (void)l; if (m == WM_INITDIALOG) { centre(d); SetDlgItemInt(d, I_1, line_page() + 1, FALSE); return TRUE; } if (m == WM_COMMAND && w == IDCANCEL) { EndDialog(d, 0); return TRUE; } if (m == WM_COMMAND && w == IDOK) { EndDialog(d, GetDlgItemInt(d, I_1, NULL, FALSE)); return TRUE; } return FALSE; }
#define CELL 15
BOOL FAR PASCAL __export dlg_char(HWND d, UINT m, WPARAM w, LPARAM l)   /* all the characters of the font: a click puts one in */
{
    static HFONT f; PAINTSTRUCT ps; HDC dc; int i, x, y; char c; RECT r; HFONT o;
    switch (m) {
    case WM_INITDIALOG: { Look k = look_now(); GetWindowRect(d, &r); GetClientRect(d, &ps.rcPaint); SetWindowPos(d, NULL, 0, 0, 20 + 28 * CELL + r.right - r.left - ps.rcPaint.right, 54 + 8 * (CELL + 4) + r.bottom - r.top - ps.rcPaint.bottom, SWP_NOMOVE | SWP_NOZORDER); GetClientRect(GetDlgItem(d, IDOK), &r); SetWindowPos(GetDlgItem(d, IDOK), NULL, 10 + 14 * CELL - r.right / 2, 18 + 8 * (CELL + 4), 0, 0, SWP_NOSIZE | SWP_NOZORDER); centre(d); f = CreateFont(-13, 0, 0, 0, 400, 0, 0, 0, !strcmp(fonts[FONT(k)], "Symbol") || !strcmp(fonts[FONT(k)], "Wingdings") ? SYMBOL_CHARSET : ANSI_CHARSET, 0, 0, 0, 0, fonts[FONT(k)]); return TRUE; }
    case WM_PAINT: dc = BeginPaint(d, &ps); o = SelectObject(dc, f); SetTextAlign(dc, TA_CENTER | TA_TOP); for (i = 0; i < 224; i++) { x = 10 + i % 28 * CELL; y = 8 + i / 28 * (CELL + 4); c = (char)(i + 32); SetRect(&r, x + 1, y + 1, x + CELL, y + CELL + 4); ExtTextOut(dc, x + CELL / 2, y + 2, ETO_OPAQUE | ETO_CLIPPED, &r, &c, 1, NULL); } SelectObject(dc, o); EndPaint(d, &ps); return TRUE;
    case WM_LBUTTONDOWN: x = ((int)LOWORD(l) - 10) / CELL; y = ((int)HIWORD(l) - 8) / (CELL + 4); if (x >= 0 && x < 28 && y >= 0 && y < 8) { u8 b = (u8)(32 + y * 28 + x); put_in(&b, 1); } return TRUE;
    case WM_COMMAND: if (w == IDOK || w == IDCANCEL) { DeleteObject(f); EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}
static void font_dialog(void)
{
    CHOOSEFONT c; LOGFONT f; Look l = look_now(), be; HDC dc = GetDC(frame); int dpi = GetDeviceCaps(dc, LOGPIXELSY); memset(&c, 0, sizeof c); memset(&f, 0, sizeof f); strcpy(f.lfFaceName, fonts[FONT(l)]); f.lfHeight = -MulDiv(SIZE(l), dpi, 144); f.lfWeight = FLAGS(l) & BOLD ? 700 : 400; f.lfItalic = (FLAGS(l) & ITALIC) != 0; f.lfUnderline = (FLAGS(l) & UNDER) != 0; f.lfStrikeOut = (FLAGS(l) & STRIKE) != 0;
    c.lStructSize = sizeof c; c.hwndOwner = frame; c.hDC = dc; c.lpLogFont = &f; c.Flags = CF_SCREENFONTS | CF_EFFECTS | CF_INITTOLOGFONTSTRUCT; c.rgbColors = COLOUR(l) ? colours[COLOUR(l)] : 0; if (ChooseFont(&c)) { be = LOOK(font_of(f.lfFaceName), MIN(254, MAX(2, (c.iPointSize + 2) / 5)), (f.lfWeight >= 600 ? BOLD : 0) | (f.lfItalic ? ITALIC : 0) | (f.lfUnderline ? UNDER : 0) | (f.lfStrikeOut ? STRIKE : 0), c.rgbColors ? colour_of(c.rgbColors) : 0); set_look(LOOK(255, 255, BOLD | ITALIC | UNDER | STRIKE, 255), be); } ReleaseDC(frame, dc);
}
static void count(void) { u32 w_, c; char b[300]; u16 p, n = 0; busy(); count_all(&w_, &c); while (page_some(50)) ; for (p = 0; p < doc.count; p++) if (len_of(p)) n++; ready(); wsprintf(b, text(T_COUNTED), npages, (DWORD)w_, (DWORD)c, n); MessageBox(frame, b, app, MB_OK | MB_ICONINFORMATION); }

/* ---- the window ---- */
void arrange(void)
{
    RECT r; int y = 0, w, h; if (IsIconic(frame) || previewing()) return; ShowWindow(paper, SW_SHOWNA); GetClientRect(frame, &r); w = r.right; h = r.bottom; ShowWindow(bar, show_bar ? SW_SHOWNA : SW_HIDE); ShowWindow(ruler, show_ruler ? SW_SHOWNA : SW_HIDE); if (show_bar) { MoveWindow(bar, 0, 0, w, BAR_H, TRUE); y += BAR_H; } if (show_ruler) { MoveWindow(ruler, 0, y, w, RULER_H, TRUE); y += RULER_H; } MoveWindow(status, 0, h - STATUS_H, w, STATUS_H, TRUE); MoveWindow(paper, 0, y, w, MAX(0, h - STATUS_H - y), TRUE);
}
static void set_zoom(u16 z) { if (z == zoom) return; zoom = z; hx = 0; view_all(); InvalidateRect(ruler, NULL, FALSE); view_show(1); }
static void set_language(int to) { HMENU o = menu; lang = to; menu = LoadMenu(inst, MAKEINTRESOURCE(lang)); SetMenu(frame, menu); if (o) DestroyMenu(o); menu_recent(); inches = GetProfileInt("intl", "iMeasure", lang == ENGLISH) != 0; bar_language(); bar_forget(); }
void command(int id)
{
    char b[100]; Pos p; Look l; if (id >= F_ALIGN && id < F_ALIGN + 4) { prop_ = id - F_ALIGN; set_props(f_align); return; } if (id >= F_STYLE && id < F_STYLE + STYLES) { set_style((u8)(id - F_STYLE)); return; } if (id >= V_ZOOM && id < V_ZOOM + 5) { static const u16 z[5] = { 75, 100, 125, 150, 200 }; set_zoom(z[id - V_ZOOM]); return; } if (id >= M_LAST && id < M_LAST + 4) { strcpy(b, recent[id - M_LAST]); if (may_go()) open_file(b); return; }
    switch (id) {
    case M_NEW: if (may_go()) { empty(); show_new(); } break; case M_OPEN: b[0] = 0; if (may_go() && ask_name(b, 1, T_FILTER, 1)) open_file(b); break; case M_SAVE: save_it(); break; case M_SAVEAS: save_as(); break;
    case M_PDF: { char *e; strcpy(b, path); if ((e = strrchr(b, '.')) != NULL) strcpy(e, ".PDF"); if (ask_name(b, 0, T_PDFFILTER, 1)) write_file(b, AS_PDF); view_show(0); break; }
    case M_PAGE: if (dialog(D_PAGE, dlg_page) == 1) { forget_heights(); page_all_again(); changed = 1; paper_letter = page.w == 12240 || page.h == 12240; WritePrivateProfileString(app, "Letter", paper_letter ? "1" : "0", ini); view_all(); view_show(0); title(); InvalidateRect(ruler, NULL, FALSE); } break;
    case M_PREVIEW: preview(); break; case M_PRINT: print_document(); view_all(); break; case M_EXIT: SendMessage(frame, WM_CLOSE, 0, 0); break;
    case E_UNDO: case E_REDO: if (undo(&p, id == E_REDO)) { at = p; now_set = 0; after(); } else MessageBeep(0); break;
    case E_CUT: if (copy()) { step(K_OTHER, at); rub_out(); step_done(at); after(); } break; case E_COPY: copy(); break; case E_PASTE: paste(0); break; case E_PLAINPASTE: paste(1); break; case E_CLEAR: erase(0, 0); break;
    case E_ALL: mark.p = mark.i = 0; at.p = doc.count - 1; at.i = len_of(at.p); now_set = 0; view_update(); view_caret(); break; case E_FIND: find_dialog(0); break; case E_REPLACE: find_dialog(1); break; case E_NEXT: if (what[0]) look_for(GetKeyState(VK_SHIFT) < 0); else find_dialog(0); break;
    case E_GOTO: { int n = dialog(D_GOTO, dlg_goto); if (n > 0) { busy(); while (npages < (u16)n && page_some(20)) ; ready(); n = MIN(n, (int)npages); p.p = pages[n - 1].p; { u16 c; p.i = lines_of(p.p, &c)[pages[n - 1].line].from; } at = mark = p; now_set = 0; goal = -1; view_top(p.p, pages[n - 1].line); } break; }
    case F_FONT: font_dialog(); break; case F_PARA: if (dialog(D_PARA, dlg_para)) set_props(f_para); break; case F_BOLD: toggle(BOLD); break; case F_ITALIC: toggle(ITALIC); break; case F_UNDER: toggle(UNDER); break; case F_STRIKE: toggle(STRIKE); break; case F_SUPER: toggle(SUPER); break; case F_SUB: toggle(SUB); break; case F_PLAIN: set_look(0xFFFFFFFFul, plain_look); break;
    case F_BULLET: case F_NUMBER: prop_ = id == F_BULLET ? BULLET : NUMBER; set_props(f_list); break; case F_LINE1: case F_LINE15: case F_LINE2: prop_ = 240 + (id - F_LINE1) * 120; set_props(f_line); break; case F_IN: case F_OUT: prop_ = id == F_IN ? 360 : -360; set_props(f_in); break;
    case F_LARGER: case F_SMALLER: { int s; l = look_now(); s = SIZE(l) + (id == F_LARGER ? 2 : -2); if (s >= 8 && s <= 254) set_look(0xFF00, (Look)s << 8); break; }
    case I_BREAK: step(K_OTHER, at); if (SELECTED) rub_out(); l = look_now(); if (at.i || !rec(at.p)->p.list) { if (at.i) at = do_insert(at, (const u8 FAR *)"\r", 1, l); } do_props(at.p, at.p, f_break); step_done(at); after(); break; case I_DATE: stamp('l', b); put_in((u8 *)b, (u16)strlen(b)); break; case I_TIME: stamp('t', b); put_in((u8 *)b, (u16)strlen(b)); break; case I_CHAR: dialog(D_CHAR, dlg_char); break;
    case V_RULER: show_ruler ^= 1; arrange(); break; case V_BAR: show_bar ^= 1; arrange(); break; case T_COUNT: count(); break; case H_KEYS: { char *t = text(T_KEYS), k[800]; strcpy(k, t); strcat(k, text(T_KEYS2)); strcat(k, text(T_KEYS3)); MessageBox(frame, k, app, MB_OK); break; } case H_LANGUAGE: set_language(lang == ENGLISH ? SPANISH : ENGLISH); WritePrivateProfileString(app, "Language", lang == SPANISH ? "es" : "en", ini); arrange(); title(); break; case H_ABOUT: dialog(D_ABOUT, dlg_about); break;
    }
}
long FAR PASCAL __export paper_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    int x = (int)LOWORD(b), y = (int)HIWORD(b);
    switch (m) {
    case WM_PAINT: view_paint(w); return 0; case WM_ERASEBKGND: return 1; case WM_SIZE: vw = x; vh = y; SetScrollRange(w, SB_HORZ, 0, MAX(1, GUTTER + text_width() + 40 - vw), FALSE); if (doc.count && vh) view_all(); return 0;
    case WM_SETFOCUS: caret_begin(); return 0; case WM_KILLFOCUS: caret_end(); return 0; case WM_CHAR: typed((char)a); return 0; case WM_KEYDOWN: key(a); return 0;
    case WM_LBUTTONDOWN: press(x, y, 0); return 0; case WM_LBUTTONDBLCLK: press(x, y, 1); return 0; case WM_MOUSEMOVE: if (dragging && y >= 0 && y < vh) drag_to(x, y); return 0; case WM_LBUTTONUP: if (dragging) { dragging = 0; ReleaseCapture(); KillTimer(w, 1); } return 0;
    case WM_TIMER: if (dragging) { POINT p; GetCursorPos(&p); ScreenToClient(w, &p); if (p.y < 0) { view_scroll(-MIN(60, -p.y + 8)); drag_to(p.x, 0); } else if (p.y >= vh) { view_scroll(MIN(60, p.y - vh + 8)); drag_to(p.x, vh - 1); } } return 0;
    case WM_VSCROLL: { static long total; int h = PX(276); switch (a) { case SB_LINEUP: view_scroll(-h); break; case SB_LINEDOWN: view_scroll(h); break; case SB_PAGEUP: view_scroll(-(long)(vh - h)); break; case SB_PAGEDOWN: view_scroll(vh - h); break; case SB_THUMBPOSITION: case SB_THUMBTRACK: { u32 t, g; u16 p; total = total_height(); g = (((u32)total >> 10) + 1) * LOWORD(b); if ((long)g >= total) g = total - 1; p = para_at(g, &t); view_top(p, 0); view_scroll((long)((g - t) * zoom / 1500)); break; } } return 0; }
    case WM_HSCROLL: { int o = hx, r = MAX(0, GUTTER + text_width() + 40 - vw); switch (a) { case SB_LINEUP: hx -= 20; break; case SB_LINEDOWN: hx += 20; break; case SB_PAGEUP: hx -= vw / 2; break; case SB_PAGEDOWN: hx += vw / 2; break; case SB_THUMBPOSITION: case SB_THUMBTRACK: hx = LOWORD(b); } hx = MAX(0, MIN(hx, r)); if (hx != o) { SetScrollPos(w, SB_HORZ, hx, TRUE); ScrollWindow(w, o - hx, 0, NULL, NULL); UpdateWindow(w); InvalidateRect(ruler, NULL, FALSE); view_caret(); } return 0; }
    }
    return DefWindowProc(w, m, a, b);
}
static void check(int id, u8 on) { CheckMenuItem(menu, id, on ? MF_CHECKED : MF_UNCHECKED); } static void allow(int id, u8 on) { EnableMenuItem(menu, id, on ? MF_ENABLED : MF_GRAYED); }
long FAR PASCAL __export frame_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == find_msg && find_msg) { found(); return 0; }
    switch (m) {
    case WM_SIZE: arrange(); return 0; case WM_SETFOCUS: if (paper) SetFocus(paper); return 0; case WM_COMMAND: command(a); return 0;
    case WM_INITMENU: { Look l = look_now(); Pos f, e; Props FAR *p; int i; selection(&f, &e); p = &rec(f.p)->p; allow(E_UNDO, can_undo(0)); allow(E_REDO, can_undo(1)); allow(E_CUT, SELECTED); allow(E_COPY, SELECTED); allow(E_PASTE, IsClipboardFormatAvailable(CF_TEXT) || IsClipboardFormatAvailable(cf_rtf)); check(F_BOLD, FLAGS(l) & BOLD); check(F_ITALIC, FLAGS(l) & ITALIC); check(F_UNDER, FLAGS(l) & UNDER); check(F_STRIKE, FLAGS(l) & STRIKE); check(F_SUPER, FLAGS(l) & SUPER); check(F_SUB, FLAGS(l) & SUB); for (i = 0; i < 4; i++) check(F_ALIGN + i, p->align == i); for (i = 0; i < STYLES; i++) check(F_STYLE + i, p->style == i); check(F_BULLET, p->list == BULLET); check(F_NUMBER, p->list == NUMBER); check(F_LINE1, p->line == 240); check(F_LINE15, p->line == 360); check(F_LINE2, p->line == 480); check(V_RULER, show_ruler); check(V_BAR, show_bar); check(V_ZOOM, zoom == 75); check(V_ZOOM + 1, zoom == 100); check(V_ZOOM + 2, zoom == 125); check(V_ZOOM + 3, zoom == 150); check(V_ZOOM + 4, zoom == 200); return 0; }
    case WM_DROPFILES: { char n[100]; DragQueryFile((HDROP)a, 0, n, 99); DragFinish((HDROP)a); if (may_go()) open_file(n); return 0; }
    case WM_SYSCOLORCHANGE: InvalidateRect(paper, NULL, FALSE); InvalidateRect(ruler, NULL, FALSE); return 0; case WM_FONTCHANGE: bar_fonts(); fonts_forget(); view_all(); return 0;
    case WM_TIMER: return 0;                    /* only so that idle() comes by */
    case WM_QUERYENDSESSION: return may_go(); case WM_CLOSE: if (previewing()) { preview_close(); return 0; } if (may_go()) DestroyWindow(w); return 0;
    case WM_DESTROY: { RECT r; char s[60]; if (!IsIconic(w)) { WritePrivateProfileString(app, "Max", IsZoomed(w) ? "1" : "0", ini); if (!IsZoomed(w)) { GetWindowRect(w, &r); wsprintf(s, "%d %d %d %d", r.left, r.top, r.right - r.left, r.bottom - r.top); WritePrivateProfileString(app, "Window", s, ini); } } wsprintf(s, "%u", zoom); WritePrivateProfileString(app, "Zoom", s, ini); WritePrivateProfileString(app, "Ruler", show_ruler ? "1" : "0", ini); WritePrivateProfileString(app, "Bar", show_bar ? "1" : "0", ini); if (!changed) forget_recover(); PostQuitMessage(0); return 0; }
    }
    return DefWindowProc(w, m, a, b);
}
static void convert(const char *list)           /* FOLIO /c LIST: a file with lines "from to" */
{
    static char b[2000], *p, *a, *e; u16 n; in_ = _lopen(list, OF_READ); if (in_ == HFILE_ERROR) return; n = _lread(in_, b, sizeof b - 1); _lclose(in_); if (n >= sizeof b) return; b[n] = 0; quiet = 1;
    for (p = b; *p; ) { for (a = p; *p && *p != ' ' && *p != 13 && *p != 10; p++) ; if (!*p || *p != ' ') { while (*p == 13 || *p == 10 || *p == 26) p++; continue; } *p++ = 0; for (e = p; (u8)*p > 32; p++) ; if (*p) *p++ = 0; if (open_file(a)) { while (page_some(50)) ; write_file(e, as_of(e)); } while (*p == 10 || *p == 13 || *p == 26) p++; } changed = 0; quiet = 0;
}
static u8 idle(void)                            /* a little of what can wait; 0: there is nothing */
{
    static u8 told; u8 was = paged; if (previewing()) return 0; if (w_p != NOBODY || dirty_n || dirty_was) view_update(); if (!paged) { page_some(4); if (paged != was) { view_update(); told = 0; } return 1; } if (!told) { told = 1; view_bars(); } bar_idle(); keep_safe(); return 0;
}
static HWND make(const char *cls, WNDPROC f, HWND in, DWORD how, HBRUSH b, int cur)
{
    WNDCLASS c; memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.lpfnWndProc = f; c.hInstance = inst; c.hCursor = LoadCursor(NULL, cur ? IDC_IBEAM : IDC_ARROW); c.hbrBackground = b; c.lpszClassName = cls; RegisterClass(&c); return CreateWindow(cls, "", how, 0, 0, 10, 10, in, NULL, inst, NULL);
}
int PASCAL WinMain(HINSTANCE i, HINSTANCE prev, LPSTR line, int show)
{
    WNDCLASS c; MSG m; char b[100]; int x = CW_USEDEFAULT, y = 0, w_ = CW_USEDEFAULT, h = 0, k; (void)prev; inst = i; SetMessageQueue(60); GetPrivateProfileString(app, "Language", "en", b, 9, ini); lang = b[0] == 'e' && b[1] == 's' ? SPANISH : ENGLISH; zoom = GetPrivateProfileInt(app, "Zoom", 100, ini); if (zoom < 50 || zoom > 200) zoom = 100; show_ruler = GetPrivateProfileInt(app, "Ruler", 1, ini) != 0; show_bar = GetPrivateProfileInt(app, "Bar", 1, ini) != 0; paper_letter = GetPrivateProfileInt(app, "Letter", 0, ini) != 0;
    for (k = 0; k < 4; k++) { char n[8]; wsprintf(n, "File%d", k + 1); GetPrivateProfileString(app, n, "", recent[k], 99, ini); } GetPrivateProfileString(app, "Window", "", b, 60, ini); if (b[0]) sscanf(b, "%d %d %d %d", &x, &y, &w_, &h); if (GetPrivateProfileInt(app, "Max", 1, ini) && show == SW_SHOWNORMAL) show = SW_SHOWMAXIMIZED;
    memset(&c, 0, sizeof c); c.lpfnWndProc = frame_proc; c.hInstance = inst; c.hIcon = LoadIcon(inst, MAKEINTRESOURCE(1)); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = NULL; c.lpszClassName = "FolioFrame"; if (!RegisterClass(&c) && !prev) return 0; if (!doc_begin() || !lay_begin()) { MessageBox(NULL, text(T_MEMORY), app, MB_OK); return 0; }
    if (!(frame = CreateWindow("FolioFrame", app, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w_, h, NULL, NULL, inst, NULL))) return 0; empty(); cf_rtf = RegisterClipboardFormat("Rich Text Format"); find_msg = RegisterWindowMessage("commdlg_FindReplace");
    bar = make("FolioBar", bar_proc, frame, WS_CHILD | WS_CLIPCHILDREN, (HBRUSH)(COLOR_BTNFACE + 1), 0); ruler = make("FolioRuler", ruler_proc, frame, WS_CHILD, NULL, 0); status = make("FolioStatus", status_proc, frame, WS_CHILD | WS_VISIBLE, NULL, 0); paper = make("FolioPaper", paper_proc, frame, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL, NULL, 1); SetScrollRange(paper, SB_VERT, 0, 1000, FALSE);
    bar_create(); set_language(lang); accel = LoadAccelerators(inst, MAKEINTRESOURCE(1)); DragAcceptFiles(frame, TRUE); title(); ShowWindow(frame, show); arrange(); show_new(); UpdateWindow(frame); SetFocus(paper); SetTimer(frame, 1, 5000, NULL);
    recover_name(b); in_ = _lopen(b, OF_READ); if (in_ != HFILE_ERROR) { _lclose(in_); if (box(T_RECOVER, MB_YESNO | MB_ICONQUESTION) == IDYES) { if (open_file(b)) { path[0] = 0; changed = 1; title(); } } else remove(b); } if (!changed) { for (k = 0; line[k] == ' ' || line[k] == '"'; k++) ; if (line[k] == '/' && (line[k + 1] | 32) == 'c') { for (k += 2; line[k] == ' '; k++) ; lstrcpy(b, line + k); convert(b); DestroyWindow(frame); k = lstrlen(line); } if (line[k]) { lstrcpy(b, ""); for (x = 0; line[k] && line[k] != '"' && x < 98; k++) b[x++] = line[k]; b[x] = 0; open_file(b); } }
    for (;;) {
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) return (int)m.wParam; if (find_box && IsDialogMessage(find_box, &m)) continue; if (bar_key(&m)) continue; if (GetFocus() == paper && TranslateAccelerator(frame, accel, &m)) continue; TranslateMessage(&m); DispatchMessage(&m); }
        if (!idle()) WaitMessage();
    }
}
