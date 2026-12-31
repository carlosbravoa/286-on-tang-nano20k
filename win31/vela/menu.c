/* menu.c - menus that follow the mouse without a button, with pictures, and submenus that open by themselves
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Those of Windows 3.1 do not.  Each open menu is a window; the first one has the mouse, whatever is under it. */
#include "vela.h"
#include "res.h"
#define DEEP 4
#define WAIT 250                                /* ms until a submenu opens */
#define BANNER 22

#define NAME_W 44
#define NAME_H 18
static HBITMAP name;                            /* "Vela", standing up */
static Menu lev[DEEP]; static int opened[DEEP];         /* the item whose submenu is the next level */
static int depth, chosen, done; int menu_right; static HWND owner;

void menu_add(Menu *m, char FAR *s, int icon, int id, int flags)
{
    Item *i;
    if (m->n == MAX_ITEMS) return;
    i = &m->item[m->n++]; copy(i->text, s, MAX_TEXT); i->icon = icon; i->id = id; i->flags = flags;
}

static void place(Menu *m, int i, RECT *r)      /* of an item, in its window */
{
    int k, y = 3, first = i / m->per * m->per;
    for (k = first; k < i; k++) y += m->item[k].flags & M_LINE ? 8 : m->row;
    r->left = 3 + m->banner + i / m->per * m->colw; r->right = r->left + m->colw; r->top = y;
    r->bottom = y + (m->item[i].flags & M_LINE ? 8 : m->row);
}

static void draw_item(HDC dc, Menu *m, int i)
{
    RECT r; Item *t = &m->item[i]; int on = i == m->sel, x, y, k;
    place(m, i, &r);
    if (t->flags & M_LINE) {
        FillRect(dc, &r, GetStockObject(LTGRAY_BRUSH));
        SelectObject(dc, GetStockObject(GRAY_BRUSH)); PatBlt(dc, r.left + 2, r.top + 3, m->colw - 4, 1, PATCOPY);
        PatBlt(dc, r.left + 2, r.top + 4, m->colw - 4, 1, WHITENESS); return;
    }
    SetBkColor(dc, on ? GetSysColor(COLOR_HIGHLIGHT) : RGB(192, 192, 192));
    SetTextColor(dc, t->flags & M_GREY ? RGB(128, 128, 128) : on ? GetSysColor(COLOR_HIGHLIGHTTEXT) : 0);
    y = r.top + (m->row - 13) / 2;
    ExtTextOut(dc, r.left + 26, y, ETO_OPAQUE | ETO_CLIPPED, &r, t->text, strlen(t->text), NULL);
    if (t->icon >= 0) icon_draw(dc, t->icon, r.left + 5, r.top + (m->row - 16) / 2);
    SelectObject(dc, GetStockObject(on ? WHITE_BRUSH : BLACK_BRUSH));
    if (t->flags & M_MARK) for (k = 0; k < 7; k++) PatBlt(dc, r.left + 9 + k, r.top + m->row / 2 + (k < 3 ? k - 1 : 3 - k), 1, 3, PATCOPY);
    if (t->flags & M_SUB) for (x = r.right - 11, k = 0; k < 4; k++) PatBlt(dc, x + k, r.top + m->row / 2 - 3 + k, 1, 7 - 2 * k, PATCOPY);
}

static void paint(HWND w, HDC dc)
{
    RECT r; Menu *m = &lev[0]; int i; HFONT f;
    while (m < &lev[depth] && m->win != w) m++;
    if (m == &lev[depth]) return;
    GetClientRect(w, &r); draw_box(dc, 0, 0, r.right, r.bottom, 0);
    f = SelectObject(dc, plain);
    if (m->banner) {
        RECT b; HBRUSH blue = CreateSolidBrush(RGB(0, 0, 128)); b.left = 3; b.top = 3; b.right = 3 + BANNER - 2; b.bottom = r.bottom - 3;
        FillRect(dc, &b, blue); DeleteObject(blue);
        if (name) { HDC mem = CreateCompatibleDC(dc); HBITMAP old = SelectObject(mem, name); SetTextColor(dc, RGB(0, 0, 128)); SetBkColor(dc, 0xFFFFFFL); BitBlt(dc, 4, r.bottom - 6 - NAME_W, NAME_H, NAME_W, mem, 0, 0, SRCCOPY); SelectObject(mem, old); DeleteDC(mem); }
    }
    for (i = 0; i < m->n; i++) draw_item(dc, m, i);
    SelectObject(dc, f);
}

LRESULT CALLBACK __export MenuProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p;
    if (msg == WM_PAINT) { BeginPaint(w, &p); paint(w, p.hdc); EndPaint(w, &p); return 0; }
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    return DefWindowProc(w, msg, a, b);
}

static void close_to(int n) { while (depth > n) { HWND w = lev[--depth].win; lev[depth].win = 0; DestroyWindow(w); } }

static void select(Menu *m, int i)
{
    HDC dc; int old = m->sel; HFONT f;
    if (i == old) return;
    m->sel = i; dc = GetDC(m->win); f = SelectObject(dc, plain);
    if (old >= 0) draw_item(dc, m, old);
    if (i >= 0) draw_item(dc, m, i);
    SelectObject(dc, f); ReleaseDC(m->win, dc);
}

static void open(int id, int x, int y, int right)       /* right: of a menu whose left side is there; -1: x, y is the lower left corner, -2: the upper */
{
    Menu *m; int i, h, hmax = 0, wide = 0, most; HDC dc; HFONT f;
    if (depth == DEEP) return;
    m = &lev[depth]; memset(m, 0, sizeof *m); m->sel = -1; fill_menu(m, id);
    if (!m->n) menu_add(m, text(1), -1, 0, M_GREY);
    m->banner = depth || right >= 0 || id ? 0 : BANNER; m->row = m->banner ? 26 : 20;
    dc = GetDC(NULL); f = SelectObject(dc, plain);
    for (i = 0; i < m->n; i++) { int t = LOWORD(GetTextExtent(dc, m->item[i].text, strlen(m->item[i].text))); if (t > wide) wide = t; }
    SelectObject(dc, f); ReleaseDC(NULL, dc);
    m->colw = wide + 48; most = (cy_screen - 20) / m->row; m->cols = (m->n + most - 1) / most; m->per = (m->n + m->cols - 1) / m->cols;
    for (h = i = 0; i < m->n; i++) { if (i % m->per == 0) h = 0; h += m->item[i].flags & M_LINE ? 8 : m->row; if (h > hmax) hmax = h; }
    m->w = m->cols * m->colw + 6 + m->banner; m->h = hmax + 6;
    if (right == -1) y -= m->h;
    if (x + m->w > cx_screen) x = right > 0 ? right - m->w : cx_screen - m->w;
    if (y + m->h > cy_screen) y = right == -2 && y >= m->h ? y - m->h : cy_screen - m->h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    m->r.left = x; m->r.top = y; m->r.right = x + m->w; m->r.bottom = y + m->h;
    m->win = CreateWindowEx(WS_EX_TOPMOST, "VelaMenu", "", WS_POPUP, x, y, m->w, m->h, owner, NULL, inst, NULL);
    if (!m->win) return;
    depth++; SetWindowPos(m->win, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); UpdateWindow(m->win);
}

static void open_sub(int n)                     /* that of the selected item of level n */
{
    Menu *m = &lev[n]; RECT r;
    if (m->sel < 0 || !(m->item[m->sel].flags & M_SUB)) { close_to(n + 1); return; }
    if (depth > n + 1 && opened[n] == m->sel) return;
    close_to(n + 1); opened[n] = m->sel; place(m, m->sel, &r); open(m->item[m->sel].id, m->r.left + r.right - 1, m->r.top + r.top - 3, m->r.left + r.left + 4);
}

static int hit(POINT p, int *n)                 /* level and item under a point of the screen; -1: in no menu */
{
    int k, i; RECT r;
    for (k = depth - 1; k >= 0; k--) if (PtInRect(&lev[k].r, p)) {
        *n = k; p.x -= lev[k].r.left; p.y -= lev[k].r.top;
        for (i = 0; i < lev[k].n; i++) { place(&lev[k], i, &r); if (PtInRect(&r, p)) return lev[k].item[i].flags & M_LINE ? -1 : i; }
        return -1;
    }
    *n = -1; return -1;
}

static void choose(int n)
{
    Item *t;
    if (lev[n].sel < 0) return;
    t = &lev[n].item[lev[n].sel];
    if (t->flags & M_SUB) { open_sub(n); return; }
    if (t->flags & M_GREY) return;
    chosen = t->id; done = 1;
}

static void right(int n)                        /* the right button: what can be done with it; groups have such a menu too */
{
    Item *t; if (lev[n].sel < 0) return;
    t = &lev[n].item[lev[n].sel]; if (t->flags & M_GREY || t->flags & M_SUB && t->id < ID_GROUP && t->id != ID_PROGRAMS) return;
    menu_right = 1; chosen = t->id; done = 1;
}

static void step(Menu *m, int by)
{
    int i = m->sel, k;
    if (i < 0) i = by > 0 ? -1 : m->n;
    for (k = 0; k < m->n; k++) { i += by; if (i < 0) i = m->n - 1; if (i >= m->n) i = 0; if (!(m->item[i].flags & M_LINE)) break; }
    select(m, i);
}

static void key(WPARAM k)
{
    int n = depth - 1; Menu *m = &lev[n]; int before = depth;
    switch (k) {
    case VK_DOWN: step(m, 1); break;
    case VK_UP: step(m, -1); break;
    case VK_HOME: select(m, 0); break;
    case VK_END: select(m, m->n - 1); break;
    case VK_RETURN: case VK_RIGHT:
        if (k == VK_RIGHT && (m->sel < 0 || !(m->item[m->sel].flags & M_SUB))) break;
        choose(n); if (depth > before) step(&lev[depth - 1], 1); break;
    case VK_LEFT: if (n) close_to(n); break;
    case VK_ESCAPE: if (n) close_to(n); else done = 1; break;
    case VK_F10: if (GetKeyState(VK_SHIFT) < 0) { right(n); break; }         /* fall through */
    case VK_MENU: done = 1; break;
    }
}

static void letter(WPARAM c)                    /* the next item that begins with it; the only one is chosen */
{
    int n = depth - 1, i, k, many = 0, to = -1, before = depth; Menu *m = &lev[n]; char want = (char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)c);
    if (c <= ' ') return;
    for (k = 1; k <= m->n; k++) {
        i = (m->sel + k + m->n) % m->n;
        if ((char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)m->item[i].text[0]) == want && !(m->item[i].flags & M_LINE)) { if (!many++) to = i; }
    }
    if (to < 0) return;
    select(m, to);
    if (many == 1) { choose(n); if (depth > before) step(&lev[depth - 1], 1); }
}

void menu_cancel(void) { if (depth && !done) { done = 1; PostMessage(owner, WM_NULL, 0, 0); } }

int menu_track(int id, int x, int y, int below)
{
    HWND w = root;
    MSG m; int n, i; HWND before = GetActiveWindow(); POINT was; GetCursorPos(&was);
    if (depth) return 0;
    owner = w; chosen = done = menu_right = 0;
    SetActiveWindow(w); SetFocus(w); open(id, x, y, below ? -2 : -1);
    if (!depth) return 0;
    SetCapture(lev[0].win); SetTimer(lev[0].win, 1, WAIT, NULL);
    while (!done) {
        if (!GetMessage(&m, NULL, 0, 0)) { PostQuitMessage(m.wParam); break; }
        if (done || GetCapture() != lev[0].win) break;
        switch (m.message) {
        case WM_MOUSEMOVE: case WM_NCMOUSEMOVE:
            if (m.pt.x == was.x && m.pt.y == was.y) break;     /* Windows sends one when a window opens, too */
            was = m.pt;
            i = hit(m.pt, &n);
            if (n >= 0) { int k; for (k = 0; k < n; k++) select(&lev[k], opened[k]); select(&lev[n], i); SetTimer(lev[0].win, 1, WAIT, NULL); }
            else if (depth) { if (!(lev[depth - 1].sel >= 0 && lev[depth - 1].item[lev[depth - 1].sel].flags & M_SUB)) select(&lev[depth - 1], -1); }
            break;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_NCLBUTTONDOWN: case WM_NCRBUTTONDOWN:
            i = hit(m.pt, &n); if (n < 0) done = 1; else { select(&lev[n], i); if (i >= 0 && lev[n].item[i].flags & M_SUB) open_sub(n); }
            break;
        case WM_LBUTTONUP: i = hit(m.pt, &n); if (n >= 0 && i >= 0 && !(lev[n].item[i].flags & M_SUB)) { select(&lev[n], i); choose(n); } break;
        case WM_RBUTTONUP: i = hit(m.pt, &n); if (n >= 0 && i >= 0) { select(&lev[n], i); right(n); }
            break;
        case WM_TIMER:
            if (m.hwnd == lev[0].win) { POINT p; GetCursorPos(&p); i = hit(p, &n); if (n >= 0 && i >= 0 && i == lev[n].sel) open_sub(n); }
            else DispatchMessage(&m);
            break;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: key(m.wParam); if (m.wParam > ' ') TranslateMessage(&m); break;
        case WM_CHAR: letter(m.wParam); break;
        case WM_KEYUP: case WM_SYSKEYUP: case WM_SYSCHAR: break;
        default: DispatchMessage(&m);
        }
    }
    ReleaseCapture(); KillTimer(lev[0].win, 1); close_to(0);
    if (!chosen && before && before != w && GetActiveWindow() == w && IsWindow(before) && !IsIconic(before)) SetActiveWindow(before);
    return chosen;
}

static void turn_name(void)                     /* point by point: not every font can be written upwards */
{
    HDC from = CreateCompatibleDC(NULL), to = CreateCompatibleDC(NULL); HBITMAP flat = CreateBitmap(NAME_W, NAME_H, 1, 1, NULL), old1, old2; int x, y;
    HFONT big = CreateFont(-16, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif"), f;
    name = CreateBitmap(NAME_H, NAME_W, 1, 1, NULL);
    if (from && to && flat && name) {
        old1 = SelectObject(from, flat); old2 = SelectObject(to, name); f = SelectObject(from, big);
        PatBlt(from, 0, 0, NAME_W, NAME_H, BLACKNESS); PatBlt(to, 0, 0, NAME_H, NAME_W, BLACKNESS);
        SetTextColor(from, 0xFFFFFFL); SetBkColor(from, 0); TextOut(from, 2, -1, "Vela", 4);
        for (y = 0; y < NAME_H; y++) for (x = 0; x < NAME_W; x++) if (GetPixel(from, x, y)) SetPixel(to, y, NAME_W - 1 - x, 0xFFFFFFL);
        SelectObject(from, f); SelectObject(from, old1); SelectObject(to, old2);
    }
    if (from) DeleteDC(from);
    if (to) DeleteDC(to);
    if (flat) DeleteObject(flat);
    DeleteObject(big);
}
void menu_close(void) { if (name) DeleteObject(name); }

BOOL menu_init(void)
{
    turn_name(); {
    WNDCLASS c; memset(&c, 0, sizeof c);
    c.style = CS_SAVEBITS; c.lpfnWndProc = (WNDPROC)MenuProc; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = GetStockObject(LTGRAY_BRUSH); c.lpszClassName = "VelaMenu";
    return RegisterClass(&c); }
}
