/* bar.c - the bar with styles, fonts and buttons; the ruler; the line below.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "folio.h"
#include "file.h"

static HWND styles, fontlist, sizes; static HFONT small_; u8 inches; static HBITMAP pictures;
#define BUTTONS 13
static const struct { int id; u8 pic, gap; } but[BUTTONS] = { { M_OPEN, 0, 0 }, { M_SAVE, 1, 0 }, { F_BOLD, 2, 6 }, { F_ITALIC, 3, 0 }, { F_UNDER, 4, 0 }, { F_ALIGN, 5, 6 }, { F_ALIGN + 1, 6, 0 }, { F_ALIGN + 2, 7, 0 }, { F_ALIGN + 3, 8, 0 }, { F_BULLET, 9, 6 }, { F_NUMBER, 10, 0 }, { F_OUT, 11, 0 }, { F_IN, 12, 0 } };
static int but_x[BUTTONS]; static u16 down; static int pressed = -1;
#define BW 21
static int button_at(int x, int y) { int i; if (y < 3 || y >= 24) return -1; for (i = 0; i < BUTTONS; i++) if (x >= but_x[i] && x < but_x[i] + BW) return i; return -1; }
static void edge(HDC dc, int a, int b, int c, int d, u8 in)
{
    HPEN w = GetStockObject(WHITE_PEN), g = CreatePen(PS_SOLID, 1, GetSysColor(COLOR_BTNSHADOW)), o = SelectObject(dc, in ? g : w); MoveTo(dc, a, d - 1); LineTo(dc, a, b); LineTo(dc, c - 1, b); SelectObject(dc, in ? w : g); LineTo(dc, c - 1, d - 1); LineTo(dc, a - 1, d - 1); SelectObject(dc, o); DeleteObject(g);
}
static void button(HDC dc, int i)
{
    HDC m = CreateCompatibleDC(dc); HBITMAP o = SelectObject(m, pictures); RECT r; u8 in = (down >> i & 1) || i == pressed; HBRUSH b; COLORREF t, k; SetRect(&r, but_x[i], 3, but_x[i] + BW, 24);
    b = CreateSolidBrush(down >> i & 1 ? RGB(255, 255, 255) : GetSysColor(COLOR_BTNFACE)); FillRect(dc, &r, b); DeleteObject(b); t = SetTextColor(dc, RGB(0, 0, 0)); k = SetBkColor(dc, down >> i & 1 ? RGB(255, 255, 255) : GetSysColor(COLOR_BTNFACE));
    BitBlt(dc, r.left + 2 + in, r.top + 2 + in, 16, 16, m, but[i].pic * 16, 0, SRCCOPY); SetTextColor(dc, t); SetBkColor(dc, k); edge(dc, r.left, r.top, r.right, r.bottom, in); SelectObject(m, o); DeleteDC(m);
}
int FAR PASCAL __export each_font(const LOGFONT FAR *f, const TEXTMETRIC FAR *t, int type, LPARAM all)
{
    if (f->lfFaceName[0] && ((type & TRUETYPE_FONTTYPE) || all)) SendMessage(fontlist, CB_ADDSTRING, 0, (LPARAM)(LPSTR)f->lfFaceName); (void)t; return 1;
}
typedef int (FAR PASCAL *Families)(HDC, LPCSTR, FARPROC, LPSTR);
static void list_fonts(LPSTR all)
{
    HDC dc = GetDC(bar); FARPROC p = MakeProcInstance((FARPROC)each_font, inst); Families f = (Families)GetProcAddress(GetModuleHandle("GDI"), "EnumFontFamilies"); SendMessage(fontlist, CB_RESETCONTENT, 0, 0); if (f) f(dc, NULL, p, all); else EnumFonts(dc, NULL, (OLDFONTENUMPROC)p, all); FreeProcInstance(p); ReleaseDC(bar, dc);     /* the first Windows 3.1 does not have it */
}
void bar_fonts(void) { list_fonts(NULL); if ((int)SendMessage(fontlist, CB_GETCOUNT, 0, 0) < 2) list_fonts((LPSTR)1); }
void bar_language(void) { u8 i; SendMessage(styles, CB_RESETCONTENT, 0, 0); for (i = 0; i < STYLES; i++) SendMessage(styles, CB_ADDSTRING, 0, (LPARAM)(LPSTR)text(T_STYLE + i)); InvalidateRect(ruler, NULL, TRUE); InvalidateRect(status, NULL, TRUE); }
void bar_create(void)
{
    static const char *const z[] = { "8", "9", "10", "11", "12", "14", "16", "18", "20", "24", "28", "36", "48", "72" }; int i, x = 298; HDC dc = GetDC(NULL); small_ = CreateFont(-11, 0, 0, 0, 400, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif"); ReleaseDC(NULL, dc); pictures = LoadBitmap(inst, MAKEINTRESOURCE(1));
    styles = CreateWindow("combobox", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL, 4, 3, 96, 160, bar, (HMENU)C_STYLE, inst, NULL); fontlist = CreateWindow("combobox", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL, 104, 3, 138, 220, bar, (HMENU)C_FONT, inst, NULL); sizes = CreateWindow("combobox", "", WS_CHILD | WS_VISIBLE | CBS_DROPDOWN | WS_VSCROLL | CBS_AUTOHSCROLL, 246, 3, 48, 200, bar, (HMENU)C_SIZE, inst, NULL);
    SendMessage(styles, WM_SETFONT, (WPARAM)small_, 0); SendMessage(fontlist, WM_SETFONT, (WPARAM)small_, 0); SendMessage(sizes, WM_SETFONT, (WPARAM)small_, 0); for (i = 0; i < 14; i++) SendMessage(sizes, CB_ADDSTRING, 0, (LPARAM)(LPSTR)z[i]); for (i = 0; i < BUTTONS; i++) { x += but[i].gap; but_x[i] = x; x += BW; } bar_fonts(); bar_language();
}
static void size_text(char *b, u8 s) { wsprintf(b, s & 1 ? "%d.5" : "%d", s / 2); }
static u8 taking;                               /* the lists are being set by us */
static void take_size(void)
{
    char b[12]; int v; int n = (int)SendMessage(sizes, CB_GETCURSEL, 0, 0); if (taking) return; if (n >= 0) SendMessage(sizes, CB_GETLBTEXT, n, (LPARAM)(LPSTR)b); else GetWindowText(sizes, b, 11); v = atoi(b) * 2 + (strstr(b, ".5") || strstr(b, ",5") ? 1 : 0); if (v >= 8 && v <= 254) set_look(0xFF00, (Look)v << 8);
}
long FAR PASCAL __export bar_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    PAINTSTRUCT ps; int i; HDC dc; char n[34];
    switch (m) {
    case WM_PAINT: dc = BeginPaint(w, &ps); for (i = 0; i < BUTTONS; i++) button(dc, i); EndPaint(w, &ps); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: i = button_at(LOWORD(b), HIWORD(b)); if (i >= 0) { pressed = i; dc = GetDC(w); button(dc, i); ReleaseDC(w, dc); SetCapture(w); } return 0;
    case WM_LBUTTONUP: if (pressed >= 0) { i = pressed; pressed = -1; ReleaseCapture(); dc = GetDC(w); button(dc, i); ReleaseDC(w, dc); if (button_at(LOWORD(b), HIWORD(b)) == i) command(but[i].id); } return 0;
    case WM_COMMAND:
        if (taking) return 0;
        if (HIWORD(b) == CBN_SELCHANGE && !SendMessage((HWND)LOWORD(b), CB_GETDROPPEDSTATE, 0, 0)) goto chosen;
        if (HIWORD(b) == CBN_CLOSEUP) {
chosen:     i = (int)SendMessage((HWND)LOWORD(b), CB_GETCURSEL, 0, 0); if (i >= 0) { if (a == C_STYLE) set_style((u8)i); else if (a == C_FONT) { SendMessage(fontlist, CB_GETLBTEXT, i, (LPARAM)(LPSTR)n); set_look(0xFF, font_of(n)); } else take_size(); } SetFocus(paper);
        } return 0;
    }
    return DefWindowProc(w, m, a, b);
}
u8 bar_key(MSG *m)                              /* Enter and Esc in the lists */
{
    HWND f = GetFocus(); if (m->message != WM_KEYDOWN || !(GetParent(f) == bar || GetParent(f) == sizes)) return 0;
    if (m->wParam == VK_RETURN) { SendMessage(GetParent(f) == sizes ? sizes : f, CB_SHOWDROPDOWN, FALSE, 0); if (GetParent(f) == sizes) take_size(); SetFocus(paper); return 1; } if (m->wParam == VK_ESCAPE || m->wParam == VK_TAB) { SetFocus(paper); return 1; } return 0;
}

/* ---- what is where the caret is ---- */
static Look was_l; static u8 was_s = 255; static Props was_props;
void bar_state(void)
{
    Look l = look_now(); Props p; u16 d = 0; int i, n; char b[34], c[34]; HDC dc; Pos f, e; selection(&f, &e); fmemcpy(&p, &rec(f.p)->p, sizeof p);
    if (l != was_l || was_s == 255) {
        taking = 1; if (FONT(l) != FONT(was_l) || was_s == 255) { n = (int)SendMessage(fontlist, CB_FINDSTRINGEXACT, -1, (LPARAM)(LPSTR)fonts[FONT(l)]); if (n < 0) n = (int)SendMessage(fontlist, CB_ADDSTRING, 0, (LPARAM)(LPSTR)fonts[FONT(l)]); SendMessage(fontlist, CB_SETCURSEL, n, 0); }
        if (SIZE(l) != SIZE(was_l) || was_s == 255) { size_text(b, SIZE(l)); GetWindowText(sizes, c, 33); if (strcmp(b, c)) { SendMessage(sizes, CB_SETCURSEL, -1, 0); SetWindowText(sizes, b); } } taking = 0; was_l = l;
    }
    if (p.style != was_s) { taking = 1; SendMessage(styles, CB_SETCURSEL, was_s = p.style, 0); taking = 0; }
    if (FLAGS(l) & BOLD) d |= 4; if (FLAGS(l) & ITALIC) d |= 8; if (FLAGS(l) & UNDER) d |= 16; d |= 32 << p.align; if (p.list == BULLET) d |= 512; if (p.list == NUMBER) d |= 1024;
    if (d != down) { u16 x = d ^ down; down = d; dc = GetDC(bar); for (i = 0; i < BUTTONS; i++) if (x >> i & 1) button(dc, i); ReleaseDC(bar, dc); }
    if (memcmp(&p, &was_props, sizeof p)) { was_props = p; InvalidateRect(ruler, NULL, FALSE); }
}
void bar_forget(void) { was_s = 255; }

/* ---- the ruler ---- */
static u8 held; static int held_x; static i8 held_tab;  /* 1 first line, 2 left, 3 right, 4 a tab */
#define RX(t) (GUTTER + PX(t) - hx)
static u16 back(int x) { long v = (long)(x + hx - GUTTER) * 1500 / zoom; u16 g = inches ? 90 : 142; if (v < 0) v = 0; v = (v + g / 2) / g * (inches ? 90 : 1417) / (inches ? 1 : 10); return (u16)MIN(v, 22000); }     /* by 1/16 inch or 1/4 cm */
static void little(HDC dc, int x, int y, int h, u8 what)        /* a mark: 1 down, 2 up; a tab: 3 left, 4 centre, 5 right */
{
    POINT p[3]; HBRUSH o = SelectObject(dc, GetStockObject(BLACK_BRUSH)); HPEN q = SelectObject(dc, GetStockObject(BLACK_PEN));
    if (what < 3) { p[0].x = x - 4; p[1].x = x + 4; p[2].x = x; p[0].y = p[1].y = what == 1 ? y : y + h; p[2].y = what == 1 ? y + h : y; Polygon(dc, p, 3); } else { PatBlt(dc, x, y, 2, h, BLACKNESS); PatBlt(dc, what == 3 ? x : what == 4 ? x - 3 : x - 5, y + h - 2, what == 4 ? 8 : 7, 2, BLACKNESS); }
    SelectObject(dc, o); SelectObject(dc, q);
}
static void draw_ruler(HDC to)
{
    RECT r; HDC dc = CreateCompatibleDC(to); HBITMAP b, o; HFONT f; int x, i, w = vw + 40; char s[6]; u16 end = TEXT_W(); Props *p = &was_props; HBRUSH g = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
    b = CreateCompatibleBitmap(to, w, RULER_H); o = SelectObject(dc, b); f = SelectObject(dc, small_); SetRect(&r, 0, 0, w, RULER_H); FillRect(dc, &r, g); SetRect(&r, RX(0), 3, RX(end) + 1, 16); FillRect(dc, &r, GetStockObject(WHITE_BRUSH)); SetBkMode(dc, TRANSPARENT); SetTextAlign(dc, TA_CENTER | TA_TOP);
    for (i = 1; ; i++) { u16 v = inches ? (u16)(i * 180) : (u16)(i * 5669ul / 20); if (v >= end) break; x = RX(v); if (inches ? i % 8 == 0 : i % 2 == 0) { wsprintf(s, "%d", inches ? i / 8 : i / 2); TextOut(dc, x, 3, s, strlen(s)); } else PatBlt(dc, x, inches && i % 4 == 0 ? 7 : 8, 1, inches && i % 4 == 0 ? 5 : 3, BLACKNESS); }
    { i16 l = p->left, a = p->left + p->first, e = end - p->right; if (held == 1) a = held_x; if (held == 2) { l = held_x; a = l + p->first; } if (held == 3) e = held_x; little(dc, RX(MAX(a, 0)), 1, 6, 1); little(dc, RX(l), 12, 6, 2); little(dc, RX(e), 12, 6, 2); }
    for (i = 0; i < (int)p->ntabs; i++) little(dc, RX(held == 4 && held_tab == i ? (u16)held_x : p->tab[i] & 0x3FFF), 9, 7, 3 + (p->tab[i] >> 14)); BitBlt(to, 0, 0, w, RULER_H, dc, 0, 0, SRCCOPY); SelectObject(dc, f); SelectObject(dc, o); DeleteDC(dc); DeleteObject(b); DeleteObject(g);
}
static u8 tab_kind; static u16 tab_was;
static void drop_tab(Props FAR *p, u16 t) { u8 i, k; for (i = 0; i < p->ntabs; i++) if (p->tab[i] == t) { for (k = i; k + 1 < p->ntabs; k++) p->tab[k] = p->tab[k + 1]; p->ntabs--; return; } }
static void f_ruler(Props FAR *p)
{
    u8 i; if (held == 1) p->first = held_x - p->left; if (held == 2) p->left = held_x; if (held == 3) p->right = TEXT_W() - held_x; if (held == 4) { drop_tab(p, tab_was); if (held_x >= 0 && p->ntabs < TABS) { u16 t = held_x | (u16)tab_kind << 14; for (i = p->ntabs++; i && (p->tab[i - 1] & 0x3FFF) > held_x; i--) p->tab[i] = p->tab[i - 1]; p->tab[i] = t; } } if (p->left + p->first < 0) p->first = -p->left;
}
long FAR PASCAL __export ruler_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    PAINTSTRUCT ps; HDC dc; int x = (int)LOWORD(b), y = (int)HIWORD(b), i; Props *p = &was_props;
    switch (m) {
    case WM_PAINT: dc = BeginPaint(w, &ps); draw_ruler(dc); EndPaint(w, &ps); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN:
        bar_state(); held = 0; for (i = p->ntabs - 1; i >= 0; i--) if (y >= 6 && abs(RX(p->tab[i] & 0x3FFF) - x) < 5) { held = 4; held_tab = (i8)i; tab_was = p->tab[i]; tab_kind = (u8)(tab_was >> 14); held_x = tab_was & 0x3FFF; break; }
        if (!held) { i16 f = p->left + p->first; if (y < 9 && abs(RX(MAX(f, 0)) - x) < 6) { held = 1; held_x = f; } else if (y >= 9 && abs(RX(p->left) - x) < 6) { held = 2; held_x = p->left; } else if (y >= 9 && abs(RX(TEXT_W() - p->right) - x) < 6) { held = 3; held_x = TEXT_W() - p->right; } else if (y >= 7 && x > GUTTER) { held = 4; held_tab = -1; tab_was = 0xFFFF; tab_kind = GetKeyState(VK_CONTROL) < 0 ? CENTRE : GetKeyState(VK_SHIFT) < 0 ? RIGHT : LEFT; held_x = back(x); } }
        if (held) SetCapture(w); return 0;
    case WM_MOUSEMOVE:
        if (!held) return 0; i = back(x); if (held == 1 || held == 2) i = MIN(i, (int)(TEXT_W() - p->right - 720)); if (held == 3) i = MAX(p->left + 720, MIN(i, (int)TEXT_W())); if (held == 4) i = y > RULER_H + 20 || y < -30 ? -1 : MIN(i, 16000); if (i != held_x) { held_x = i; dc = GetDC(w); draw_ruler(dc); ReleaseDC(w, dc); } return 0;
    case WM_LBUTTONUP: if (held) { ReleaseCapture(); if (held != 4 || held_x) set_props(f_ruler); held = 0; bar_state(); InvalidateRect(w, NULL, FALSE); } return 0;
    }
    return DefWindowProc(w, m, a, b);
}

/* ---- the line below ---- */
static char said[90]; static u32 words_, chars_; static u8 words_old = 1; static char shown[100];
void say(const char *s) { strncpy(said, s, sizeof said - 1); InvalidateRect(status, NULL, FALSE); UpdateWindow(status); }
void bar_words(void) { words_old = 1; }
u8 bar_idle(void)                               /* 1: it did something */
{
    char b[100]; u16 n; bar_state(); if (said[0] && !SELECTED) said[0] = shown[0] = 0; if (words_old && paged) { words_old = 0; count_all(&words_, &chars_); }
    n = line_page(); wsprintf(b, text(T_PAGEOF), n + 1, npages, (DWORD)words_, zoom); if (strcmp(b, shown)) { strcpy(shown, b); InvalidateRect(status, NULL, FALSE); } return 0;
}
long FAR PASCAL __export status_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    PAINTSTRUCT ps; HDC dc; RECT r; HFONT o; HBRUSH g; char *s = said[0] ? said : shown;
    switch (m) {
    case WM_PAINT: dc = BeginPaint(w, &ps); GetClientRect(w, &r); o = SelectObject(dc, small_); g = CreateSolidBrush(GetSysColor(COLOR_BTNFACE)); FillRect(dc, &r, g); DeleteObject(g); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(COLOR_BTNTEXT)); TextOut(dc, 8, 3, s, strlen(s)); edge(dc, 0, 0, r.right, r.bottom, 0); SelectObject(dc, o); EndPaint(w, &ps); return 0;
    case WM_ERASEBKGND: return 1;
    }
    return DefWindowProc(w, m, a, b);
}
u8 working(u16 at_, u16 of)                     /* a line that grows; Esc stops */
{
    static DWORD last; static int was; RECT r; HDC dc; HBRUSH b; int n; if (at_ < 2) was = 0; if (GetTickCount() - last < 200) return 0; last = GetTickCount(); if (printing != 2 && GetAsyncKeyState(VK_ESCAPE) & 0x8000) return 1;
    GetClientRect(status, &r); n = (int)(UMUL(MIN(at_, of), r.right - 8) / of); if (n <= was) return 0; dc = GetDC(status); b = CreateSolidBrush(RGB(0, 0, 128)); SetRect(&r, 4 + was, 5, 4 + n, STATUS_H - 5); FillRect(dc, &r, b); DeleteObject(b); ReleaseDC(status, dc); was = n; return 0;
}
