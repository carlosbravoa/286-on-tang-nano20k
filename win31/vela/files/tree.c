/* tree.c - the folders of all disks
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Every line that can be reached by scrolling is a node, in the order of the screen; what is closed is not there. */
#include "files.h"
#include <dos.h>
#include <stdlib.h>
#define MAX_NODE 2500
#define ROW 16
#define DEEP 32
#define OPEN 1
#define KNOWN 2                                 /* whether there is something in it */
#define KIDS 4

typedef struct { char name[13]; u8 level, flags, kind; u32 lines /* of the levels to its left that go on below; its own: it is not the last one */; } Node;
static Node FAR *node; static HGLOBAL mem; static int n, room, top, seen = 1, sel, marked = -1, focus; static HBRUSH dots; static HBITMAP dot_map;
static POINT from; static int pressed;
typedef char Name[13];

static int make_room(int more)
{
    HGLOBAL h; int want = n + more; if (want > MAX_NODE) return 0;
    if (want <= room) return 1;
    want = min(want + 100, MAX_NODE); if (mem) GlobalUnlock(mem);
    h = mem ? GlobalReAlloc(mem, (long)want * sizeof(Node), GMEM_MOVEABLE) : GlobalAlloc(GMEM_MOVEABLE, (long)want * sizeof(Node));
    if (h) { mem = h; room = want; }
    if (mem) node = (Node FAR *)GlobalLock(mem);
    return h != 0;
}
static int insert(int at, char FAR *name, int level, int kind)
{
    Node FAR *d; if (!make_room(1)) return 0;
    _fmemmove(&node[at + 1], &node[at], (n - at) * sizeof(Node)); d = &node[at]; _fmemset(d, 0, sizeof *d); copy(d->name, name, 13); d->level = level; d->kind = kind; n++;
    if (sel >= at && n > 1) sel++;
    return 1;
}
static int end_of(int i) { int k, l = node[i].level; for (k = i + 1; k < n && node[k].level > l; k++) ; return k; }
static void cut(int a, int b) { if (b <= a) return; _fmemmove(&node[a], &node[b], (n - b) * sizeof(Node)); n -= b - a; if (sel >= b) sel -= b - a; else if (sel >= a) sel = max(a - 1, 0); }
static void lines(void) { int i; u32 run = 0, bit; for (i = n - 1; i >= 0; i--) { bit = 1UL << node[i].level; node[i].lines = run & (bit * 2 - 1); run = run & (bit - 1) | bit; } }

static int path_of(int i, char *to)
{
    int up[DEEP], k = 0, l;
    *to = 0; if (i < 0 || i >= n) return 0;
    if (node[i].kind == K_COMPUTER) return 1;
    if (node[i].kind == K_BIN) { strcpy(to, "*"); return 1; }
    for (l = node[i].level; ; i--) if (node[i].level == l) { up[k++] = i; if (--l < 1) break; }
    to[0] = node[up[--k]].name[0]; strcpy(to + 1, ":\\"); while (k--) join(to, to, node[up[k]].name);
    return 1;
}
int tree_path(char *to) { return path_of(sel, to); }

/* ---- reading ---- */
static int skip(struct find_t *f) { return !(f->attrib & _A_SUBDIR) || f->name[0] == '.' || f->attrib & (_A_HIDDEN | _A_SYSTEM) && !hidden; }
static HGLOBAL kids(char *place, int *many)     /* the names, sorted; -1: cannot be read */
{
    struct find_t f; char p[MAXP]; HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, 1000L * sizeof(Name)); Name FAR *s; int c = 0, lo, hi, m; unsigned r;
    *many = -1; if (!h) return 0;
    s = (Name FAR *)GlobalLock(h); join(p, place, "*.*");
    for (r = _dos_findfirst(p, ALL_FILES, &f); !r && c < 1000; r = _dos_findnext(&f)) {
        if (skip(&f)) continue;
        for (lo = 0, hi = c; lo < hi; ) { m = (lo + hi) / 2; if (_fstrcmp(s[m], f.name) < 0) lo = m + 1; else hi = m; }
        _fmemmove(s[lo + 1 < 1000 ? lo + 1 : lo], s[lo], (c - lo) * sizeof(Name)); _fmemcpy(s[lo], f.name, 13); if (++c == 999) break;
    }
    *many = c; if (r) { r = why(); if (r != 18 && r != 2) *many = c ? c : -1; }
    GlobalUnlock(h); return h;
}

static int sync(int i)                          /* reads what is in an open node, and keeps what is open below it; 0: cannot be read */
{
    char p[MAXP]; int many, k, at, l = node[i].level + 1, r; HGLOBAL h; Name FAR *s;
    path_of(i, p); h = kids(p, &many); if (!h || many < 0) { if (h) GlobalFree(h); return 0; }
    s = (Name FAR *)GlobalLock(h);
    for (k = 0, at = i + 1; k < many || at < n && node[at].level >= l; ) {
        r = k == many ? -1 : at < n && node[at].level >= l ? _fstrcmp(node[at].name, s[k]) : 1;
        if (r < 0) cut(at, end_of(at)); else if (r > 0) { if (!insert(at, s[k], l, K_FOLDER)) break; at++; k++; } else { at = end_of(at); k++; }
    }
    GlobalUnlock(h); GlobalFree(h); node[i].flags = node[i].flags & ~KIDS | KNOWN | (many ? KIDS | OPEN : 0); if (!many) node[i].flags &= ~OPEN;
    lines(); return 1;
}
static void bar(void)
{
    RECT r; int most; GetClientRect(tree, &r); seen = max(r.bottom / ROW, 1); most = max(n - seen, 0); if (top > most) top = most;
    SetScrollRange(tree, SB_VERT, 0, most, FALSE); SetScrollPos(tree, SB_VERT, top, TRUE);
}
static void changed(int i) { RECT r; bar(); GetClientRect(tree, &r); r.top = max((i - top) * ROW, 0); InvalidateRect(tree, &r, FALSE); }
static int expand(int i)
{
    int ok, t = top; if (node[i].flags & OPEN) return 1;
    if (node[i].kind == K_COMPUTER || node[i].kind == K_BIN) return 1;
    SetCursor(LoadCursor(NULL, IDC_WAIT)); ok = sync(i); if (!ok) { char p[MAXP]; path_of(i, p); complain(why(), p); } SetCursor(LoadCursor(NULL, IDC_ARROW));
    changed(t < top ? 0 : i); return ok;
}
static void collapse(int i) { int was = sel; if (!(node[i].flags & OPEN) || !i) return; cut(i + 1, end_of(i)); node[i].flags &= ~OPEN; if (was != sel && was > i) sel = min(sel, i); lines(); changed(top ? 0 : i); }

/* ---- drawing ---- */
static void name_text(int i, char *s) { switch (node[i].kind) { case K_COMPUTER: strcpy(s, text(S_COMPUTER)); break; case K_BIN: strcpy(s, text(S_BIN)); break; case K_FOLDER: pretty(s, node[i].name); break; default: drive_name(node[i].name[0] - 'A', s); } }

static void draw(HDC dc, int i, int wide)
{
    Node FAR *d = &node[i]; int y = (i - top) * ROW, x = d->level * ROW + 2, l, w, on = i == sel || i == marked, lit = focus && i == sel || i == marked; char s[40]; RECT r; COLORREF back = GetSysColor(COLOR_WINDOW);
    SetRect(&r, 0, y, wide, y + ROW); SetBkColor(dc, back); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL);
    if (d->level) {
        SelectObject(dc, dots); SetTextColor(dc, RGB(128, 128, 128)); SetBkColor(dc, back);
        for (l = 1; l < d->level; l++) if (d->lines & 1UL << l) PatBlt(dc, l * ROW - 6, y, 1, ROW, PATCOPY);
        PatBlt(dc, x - 8, y, 1, d->lines & 1UL << l ? ROW : 8, PATCOPY); PatBlt(dc, x - 8, y + 8, 8, 1, PATCOPY);
        if (d->flags & KIDS || !(d->flags & KNOWN) && d->kind != K_FOLDER) {
            SelectObject(dc, GetStockObject(GRAY_BRUSH)); PatBlt(dc, x - 12, y + 4, 9, 9, PATCOPY); SelectObject(dc, GetStockObject(WHITE_BRUSH)); PatBlt(dc, x - 11, y + 5, 7, 7, PATCOPY);
            SelectObject(dc, GetStockObject(BLACK_BRUSH)); PatBlt(dc, x - 10, y + 8, 5, 1, PATCOPY); if (!(d->flags & OPEN)) PatBlt(dc, x - 8, y + 6, 1, 5, PATCOPY);
        }
    }
    icon_draw(dc, d->kind == K_FOLDER && i == sel ? P_OPEN : d->kind == K_BIN && bin_full() ? K_BINFULL : d->kind, x, y);
    name_text(i, s); w = LOWORD(GetTextExtent(dc, s, strlen(s))); SetRect(&r, x + 18, y + 1, x + 22 + w, y + ROW - 1);
    SetBkColor(dc, !on ? back : lit ? GetSysColor(COLOR_HIGHLIGHT) : RGB(192, 192, 192)); SetTextColor(dc, !on ? GetSysColor(COLOR_WINDOWTEXT) : lit ? GetSysColor(COLOR_HIGHLIGHTTEXT) : 0);
    ExtTextOut(dc, r.left + 2, r.top, ETO_OPAQUE | ETO_CLIPPED, &r, s, strlen(s), NULL);
    if (i == sel && focus) { SetBkColor(dc, 0xFFFFFFL); SetTextColor(dc, 0); DrawFocusRect(dc, &r); }
}
static void paint(HDC dc, RECT *what)
{
    RECT all; int i; HFONT f = SelectObject(dc, plain); HBRUSH b, old = SelectObject(dc, dots); GetClientRect(tree, &all);
    for (i = top + what->top / ROW; i < n && (i - top) * ROW < what->bottom; i++) draw(dc, i, all.right);
    if (i >= n) { all.top = (n - top) * ROW; b = CreateSolidBrush(GetSysColor(COLOR_WINDOW)); FillRect(dc, &all, b); DeleteObject(b); }
    SelectObject(dc, old); SelectObject(dc, f);
}
static void redraw(int i) { RECT r; if (i < top || i > top + seen) return; GetClientRect(tree, &r); r.top = (i - top) * ROW; r.bottom = r.top + ROW; InvalidateRect(tree, &r, FALSE); }
static void scroll_to(int t)
{
    int d, most = max(n - seen, 0); if (t > most) t = most; if (t < 0) t = 0;
    d = top - t; if (!d) return;
    top = t; SetScrollPos(tree, SB_VERT, top, TRUE); if (abs(d) < 200) ScrollWindow(tree, 0, d * ROW, NULL, NULL); else InvalidateRect(tree, NULL, FALSE); UpdateWindow(tree);
}
void tree_scroll(int by) { scroll_to(top + by); }
static void show(int i) { if (i < top) scroll_to(i); else if (i >= top + seen) scroll_to(i - seen + 1); }
static void select(int i) { int o = sel; if (i == o) return; sel = i; redraw(o); redraw(i); }

/* ---- together with the other side ---- */
void tree_start(void)                           /* the computer, its drives, the bin */
{
    int d, k; char s[3] = "A:"; n = 0; sel = -1; insert(0, "", 0, K_COMPUTER); node[0].flags = OPEN | KNOWN | KIDS;
    for (d = 0; d < 26; d++) if ((k = drive_kind(d)) != 0) { s[0] = d + 'A'; insert(n, s, 1, k); }
    insert(n, "", 0, K_BIN); node[n - 1].flags = KNOWN; sel = 0; top = 0; lines(); changed(0);
}
void tree_follow(char *p)                       /* opens the way to a place and selects it */
{
    int i = 0, k, end; char one[13], *q;
    if (IS_BIN(p)) i = n - 1;
    else if (p[0]) {
        for (k = 1; k < n && !(node[k].level == 1 && node[k].name[0] == p[0]); k++) ;
        if (k < n) for (i = k, q = p + 3; *q; ) {
            for (k = 0; *q && *q != '\\' && k < 12; ) one[k++] = *q++;
            one[k] = 0; while (*q && *q != '\\') q++; if (*q) q++;
            if (!(node[i].flags & OPEN) && !expand(i)) break;
            for (k = i + 1, end = end_of(i); k < end && (node[k].level != node[i].level + 1 || _fstrcmp(node[k].name, one)); k++) ;
            if (k >= end) break;
            i = k;
        }
    }
    select(i); show(i);
}
static int find(char *p)                        /* the node of a place, if it is there */
{
    int i; char s[MAXP]; if (IS_COMPUTER(p)) return 0; if (IS_BIN(p)) return n - 1;
    for (i = 1; i < n; i++) if (node[i].name[0] == *last(p) || node[i].level == 1) { path_of(i, s); if (!strcmp(s, p)) return i; }
    return -1;
}
void tree_changed(char *p)
{
    int i = find(p); if (i < 0) return;
    if (IS_BIN(p)) { redraw(i); return; }
    if (node[i].flags & OPEN) { sync(i); changed(0); } else { node[i].flags &= ~KNOWN; redraw(i); }
}
int tree_idle(void)                             /* is there something in the folders that are seen? */
{
    int i; char p[MAXP]; struct find_t f; unsigned r;
    for (i = top; i < n && i <= top + seen; i++) if (!(node[i].flags & KNOWN) && node[i].kind == K_FOLDER) {
        path_of(i, p); if (drive_kind(p[0] - 'A') == K_FLOPPY) { node[i].flags |= KNOWN | KIDS; redraw(i); return 1; }
        join(p, p, "*.*"); for (r = _dos_findfirst(p, ALL_FILES, &f); !r && skip(&f); r = _dos_findnext(&f)) ;
        node[i].flags = node[i].flags & ~KIDS | KNOWN | (r ? 0 : KIDS); if (!r) redraw(i); return 1;
    }
    return 0;
}

/* ---- the mouse and the keys ---- */
static int hit(POINT p, int *box)               /* on the picture or the name; box: on the + */
{
    int i = p.y / ROW + top, x; char s[40]; HDC dc; HFONT f; int w; *box = 0; if (p.y < 0 || i < 0 || i >= n) return -1;
    x = p.x - node[i].level * ROW - 2; if (x < 0) { if (x >= -13 && x < -2 && node[i].level) { *box = 1; return i; } return -1; }
    name_text(i, s); dc = GetDC(tree); f = SelectObject(dc, plain); w = LOWORD(GetTextExtent(dc, s, strlen(s))); SelectObject(dc, f); ReleaseDC(tree, dc);
    return x < w + 24 ? i : -1;
}
void tree_mark(int i) { int o = marked; if (o == i) return; marked = i; if (o >= 0) redraw(o); if (i >= 0) redraw(i); UpdateWindow(tree); }
int tree_target(POINT p, char *to)
{
    int box, i = hit(p, &box); if (box) i = -1;
    if (i >= 0 && node[i].kind == K_COMPUTER) i = -1;
    tree_mark(i); if (i < 0) return T_NONE;
    path_of(i, to); return T_PLACE;
}
void tree_rename(void) { char p[MAXP]; RECT r; if (node[sel].kind != K_FOLDER) return; show(sel); path_of(sel, p); r.left = node[sel].level * ROW + 19; r.right = r.left + 100; r.top = (sel - top) * ROW - 1; r.bottom = r.top + ROW + 2; UpdateWindow(tree); rename_here(tree, &r, p); }
static void follow(void) { char p[MAXP]; KillTimer(tree, 1); path_of(sel, p); if (strcmp(p, here) && !go(p, 1)) tree_follow(here); }
void tree_keep(void) { KillTimer(tree, 1); }
static HGLOBAL files(void)                      /* the selected folder, as it is dropped */
{
    char s[MAXP]; HGLOBAL h; char FAR *p; if (node[sel].kind != K_FOLDER) return 0;
    path_of(sel, s); OemToAnsi(s, s); if (!(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, sizeof(Drop) + MAXP + 2))) return 0;
    p = (char FAR *)GlobalLock(h); ((Drop FAR *)p)->first = sizeof(Drop); _fstrcpy(p + sizeof(Drop), s); GlobalUnlock(h); return h;
}
HGLOBAL tree_files(void) { return files(); }

static void key(WPARAM k)
{
    int to = sel, i; POINT p; char s[MAXP];
    switch (k) {
    case VK_UP: to--; break;
    case VK_DOWN: to++; break;
    case VK_PRIOR: to = max(to - seen, 0); break;
    case VK_NEXT: to = min(to + seen, n - 1); break;
    case VK_HOME: to = 0; break;
    case VK_END: to = n - 1; break;
    case VK_ADD: case VK_RIGHT: if (!(node[sel].flags & OPEN)) expand(sel); else if (k == VK_RIGHT && end_of(sel) > sel + 1) to = sel + 1; break;
    case VK_SUBTRACT: collapse(sel); break;
    case VK_LEFT: if (node[sel].flags & OPEN && sel) { collapse(sel); break; } for (i = sel; i > 0 && node[i].level >= node[sel].level; i--) ; if (node[sel].level) to = i; break;
    case VK_RETURN: follow(); if (node[sel].flags & OPEN) collapse(sel); else expand(sel); return;
    case VK_BACK: PostMessage(frame, WM_COMMAND, ID_UP, 0); return;
    case VK_F10: if (GetKeyState(VK_SHIFT) >= 0) return; follow(); path_of(sel, s); p.x = node[sel].level * ROW + 30; p.y = (sel - top) * ROW + 12; ClientToScreen(tree, &p); context(2, p); return;
    default: return;
    }
    if (to < 0 || to >= n || to == sel) return;
    select(to); show(to); SetTimer(tree, 1, 350, NULL);     /* the files follow when the keys rest */
}

LRESULT CALLBACK __export TreeProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; int i, box; POINT m = MAKEPOINT(b);
    if (dragging && GetCapture() == w && drag_message(msg, a, b)) return 0;
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &p); paint(p.hdc, &p.rcPaint); EndPaint(w, &p); return 0;
    case WM_SIZE: if (n) bar(); InvalidateRect(w, NULL, FALSE); return 0;
    case WM_VSCROLL:
        rename_stop(); i = max(seen - 1, 1);
        switch (a) { case SB_LINEUP: scroll_to(top - 1); break; case SB_LINEDOWN: scroll_to(top + 1); break; case SB_PAGEUP: scroll_to(top - i); break; case SB_PAGEDOWN: scroll_to(top + i); break; case SB_THUMBPOSITION: case SB_THUMBTRACK: scroll_to(LOWORD(b)); break; }
        return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: focus = msg == WM_SETFOCUS; if (focus) in_tree = 1; if (n) redraw(sel); status(); return 0;
    case WM_KEYDOWN: if (!busy) key(a); return 0;
    case WM_CHAR: if (a > ' ' && !busy) { char c[2], o[2], s[MAXP]; c[0] = (char)a; c[1] = 0; AnsiUpper(c); AnsiToOem(c, o); if (c[0] != '+' && c[0] != '-') for (i = 1; i < n; i++) { int k = (sel + i) % n; name_text(k, s); AnsiUpper(s); if (s[0] == c[0]) { select(k); show(k); SetTimer(tree, 1, 350, NULL); break; } } } return 0;
    case WM_TIMER: if (a == 1 && !busy) follow(); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        SetFocus(w); i = hit(m, &box); if (i < 0) return 0;
        if (box) { if (msg == WM_LBUTTONDOWN) { if (node[i].flags & OPEN) { collapse(i); if (sel == i) follow(); } else expand(i); } return 0; }
        select(i); UpdateWindow(w); from = m; if (msg == WM_LBUTTONDOWN) { pressed = 1; SetCapture(w); } else follow();
        return 0;
    case WM_MOUSEMOVE:
        if (pressed && (abs(m.x - from.x) > 5 || abs(m.y - from.y) > 5)) { HGLOBAL h; pressed = 0; ReleaseCapture(); h = files(); if (h) drag_begin(w, h); }
        return 0;
    case WM_LBUTTONUP: if (pressed) { pressed = 0; ReleaseCapture(); follow(); } return 0;
    case WM_LBUTTONDBLCLK: i = hit(m, &box); if (i >= 0 && i == sel) { if (node[i].flags & OPEN) collapse(i); else expand(i); } return 0;
    case WM_RBUTTONUP: i = hit(m, &box); if (i >= 0 && i == sel && !box) { ClientToScreen(w, &m); context(2, m); } return 0;
    case WM_DROPFILES: { char to[MAXP]; POINT q; DragQueryPoint((HDROP)a, &q); i = tree_target(q, to); tree_mark(-1); dropped((HGLOBAL)a, i, to); return 0; }
    }
    return DefWindowProc(w, msg, a, b);
}

BOOL tree_open(HINSTANCE before)
{
    WNDCLASS c; static u16 d[8] = { 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA };
    memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.lpfnWndProc = (WNDPROC)TreeProc; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "VelaTree";
    if (!before && !RegisterClass(&c)) return FALSE;
    dot_map = CreateBitmap(8, 8, 1, 1, d); dots = CreatePatternBrush(dot_map);
    tree = CreateWindow("VelaTree", "", WS_CHILD | WS_VSCROLL | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, 10, 10, frame, (HMENU)1, inst, NULL); if (!tree) return FALSE;
    DragAcceptFiles(tree, TRUE); return TRUE;
}
void tree_close(void) { if (mem) { GlobalUnlock(mem); GlobalFree(mem); } if (dots) DeleteObject(dots); if (dot_map) DeleteObject(dot_map); }
