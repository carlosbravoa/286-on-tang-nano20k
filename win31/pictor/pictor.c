/* pictor.c - a paint program for Windows 3.1 on a 286: the window, the mouse, the menu
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   The window shows points of 216 colours that view.c makes from the layers.  They are made in strips of 16 rows, when
   they are painted: old[] says from where to where each strip is out of date.  If a key or a button comes meanwhile,
   the rest waits: so the program answers at once also while a large picture is being drawn. */
#include "paint.h"
#include <commdlg.h>
#include <shellapi.h>
#include <dos.h>
#include <stdio.h>
#include "file.h"
#include "pictor.h"

HINSTANCE inst; HWND frame, canvas, tools, side, status; HPALETTE hpal; u8 palettes;
u8 fg[3], bg[3] = { 255, 255, 255 }, tool, tolerance = 32, filled, round_, to_none, mirror, modified;
Setting set[TOOLS]; struct dib_ bi;
static HMENU menu; static HACCEL accel; static int lang = ENGLISH; static u8 panels = 1;
static char path[100];                          /* of the picture, or nothing */

char *text(int id) { static char b[260]; b[0] = 0; LoadString(inst, lang + id, b, sizeof b); return b; }

/* ---- memory: some of it stays for the rest of Windows ---- */
#define SPARE 250000L
u32 memleft(void) { u32 n = GetFreeSpace(0); return n > SPARE ? n - SPARE : 0; }
void FAR *mem_get(u16 size)
{
    HGLOBAL h; void FAR *p; u32 n = size == 65535u ? 65536L : size;
    if (memleft() < n || !(h = GlobalAlloc(GMEM_MOVEABLE, n))) return NULL;
    p = GlobalLock(h); if (!p) GlobalFree(h);
    return p;
}
void mem_free(void FAR *p) { HGLOBAL h = (HGLOBAL)LOWORD(GlobalHandle(FP_SEG(p))); GlobalUnlock(h); GlobalFree(h); }

/* ---- the file: on the disk, or a picture from the clipboard with a header of a BMP file before it ---- */
static HFILE file = HFILE_ERROR; u32 file_size; static u8 __huge *memo; static u32 memo_at; static u8 memo_head[14];
u16 file_read(u8 *to, u16 n)
{
    u16 i;
    if (!memo) { n = _lread(file, to, n); return n == (u16)HFILE_ERROR ? 0 : n; }
    if (memo_at >= file_size) return 0; if (file_size - memo_at < n) n = (u16)(file_size - memo_at);
    for (i = 0; i < n; i++, memo_at++) to[i] = memo_at < 14 ? memo_head[(u16)memo_at] : memo[memo_at - 14];
    return n;
}
u16 file_write(u8 *p, u16 n) { u16 k = _lwrite(file, (LPCSTR)p, n); return k == (u16)HFILE_ERROR ? 0 : k; }
void file_seek(u32 to) { if (memo) memo_at = to; else _llseek(file, to, 0); }

/* ---- the line below ---- */
static char said[100];
void say(const char *s) { if (strcmp(s, said)) { strncpy(said, s, sizeof said - 1); InvalidateRect(status, NULL, TRUE); UpdateWindow(status); } }
int working(u16 at, u16 of)                     /* a line that grows; Esc stops */
{
    static DWORD last; static int was; RECT r; HDC dc; HBRUSH b; int n;
    if (at < 2) was = 0;
    if (GetTickCount() - last < 150) return 0;
    last = GetTickCount(); if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) return 1;
    GetClientRect(status, &r); n = (int)((u32)MIN(at, of) * (r.right - 8) / of); dc = GetDC(status);
    if (n < was) { SetRect(&r, 4, 4, r.right - 4, r.bottom - 4); FillRect(dc, &r, GetStockObject(LTGRAY_BRUSH)); }
    b = CreateSolidBrush(RGB(0, 0, 128)); SetRect(&r, 4, 5, 4 + n, below_h - 4); FillRect(dc, &r, b); DeleteObject(b); ReleaseDC(status, dc); was = n; return 0;
}
static HCURSOR busy(void) { if (said[0]) { said[0] = 0; InvalidateRect(status, NULL, TRUE); UpdateWindow(status); } return SetCursor(LoadCursor(NULL, IDC_WAIT)); }
static void ready(HCURSOR c) { SetCursor(c); InvalidateRect(status, NULL, TRUE); }

/* ---- colours: the 216, and two greys ---- */
static struct { WORD v, n; PALETTEENTRY e[218]; } lp;
static void make_colours(void)
{
    u16 i;
    lp.v = 0x300; lp.n = 218;
    for (i = 0; i < 218; i++) {
        BYTE r = (BYTE)(i / 36 * 51), g = (BYTE)(i / 6 % 6 * 51), b = (BYTE)(i % 6 * 51);
        if (i == OUTSIDE) r = g = b = 128; if (i == DARKER) r = g = b = 96;
        lp.e[i].peRed = r; lp.e[i].peGreen = g; lp.e[i].peBlue = b; lp.e[i].peFlags = 0;
        if (palettes) bi.c[i] = i; else if (i < 256) { RGBQUAD *q = (RGBQUAD *)bi.c + i; q->rgbRed = r; q->rgbGreen = g; q->rgbBlue = b; q->rgbReserved = 0; }
    }
    bi.h.biSize = sizeof bi.h; bi.h.biPlanes = 1; bi.h.biBitCount = 8; bi.h.biCompression = BI_RGB;
    if (palettes) hpal = CreatePalette((LOGPALETTE FAR *)&lp);
}
HPALETTE colours_on(HDC dc) { HPALETTE o; if (!hpal) return NULL; o = SelectPalette(dc, hpal, FALSE); RealizePalette(dc); return o; }
void colours_off(HDC dc, HPALETTE o) { if (o) SelectPalette(dc, o, FALSE); }
int colours_again(HWND w)
{
    HDC dc; HPALETTE o; int n; if (!hpal) return 0;
    dc = GetDC(w); o = SelectPalette(dc, hpal, FALSE); n = RealizePalette(dc); SelectPalette(dc, o, FALSE); ReleaseDC(w, dc);
    if (n) { InvalidateRect(canvas, NULL, FALSE); InvalidateRect(side, NULL, FALSE); } return n;
}

/* ---- the picture in its window ---- */
#define STRIP 16
#define STRIPS 64
static struct { int a, b; } old[STRIPS];
static void out_of_date(int x0, int y0, int x1, int y1)         /* in the window */
{
    int s; if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > (int)vw) x1 = vw; if (y1 > (int)vh) y1 = vh; if (x0 >= x1 || y0 >= y1) return;
    for (s = y0 / STRIP; s <= (y1 - 1) / STRIP; s++) if (old[s].a >= old[s].b) { old[s].a = x0; old[s].b = x1; } else { old[s].a = MIN(old[s].a, x0); old[s].b = MAX(old[s].b, x1); }
}
static void blit(HDC dc, int x0, int y0, int x1, int y1)
{
    int y, n, first; if (x1 > (int)vw) x1 = vw; if (y1 > (int)vh) y1 = vh; if (x0 >= x1) return;
    for (y = y0; y < y1; y += n) {              /* each block by itself, and only its rows */
        n = MIN(y1 - y, (int)vrpb - y % (int)vrpb); first = vrpb - y % vrpb - n; bi.h.biWidth = vstride; bi.h.biHeight = n; bi.h.biSizeImage = 0;
        SetDIBitsToDevice(dc, x0, y, x1 - x0, n, x0, 0, 0, n, vb[y / vrpb] + (u16)first * vstride, (BITMAPINFO *)&bi, palettes ? DIB_PAL_COLORS : DIB_RGB_COLORS);
    }
}
static void paint(HWND w)
{
    PAINTSTRUCT ps; HPALETTE o; RECT r, c; int s, y0, y1; HDC dc;
    over_hide(); dc = BeginPaint(w, &ps); r = ps.rcPaint; o = colours_on(dc); c.left = c.right = 0;
    for (s = r.top / STRIP; s * STRIP < MIN(r.bottom, (int)vh); s++) {
        if (old[s].a < old[s].b) { view_draw(old[s].a, s * STRIP, old[s].b, s * STRIP + STRIP); old[s].a = old[s].b = 0; }
        y0 = MAX(r.top, s * STRIP); y1 = MIN(r.bottom, s * STRIP + STRIP); blit(dc, r.left, y0, r.right, y1);
        if (y1 < r.bottom && HIWORD(GetQueueStatus(QS_KEY | QS_MOUSEBUTTON))) { SetRect(&c, r.left, y1, r.right, r.bottom); break; }
    }
    if (r.right > (int)vw || r.bottom > (int)vh) { RECT q; SetRect(&q, vw, 0, 4000, 4000); FillRect(dc, &q, GetStockObject(GRAY_BRUSH)); SetRect(&q, 0, vh, 4000, 4000); FillRect(dc, &q, GetStockObject(GRAY_BRUSH)); }
    colours_off(dc, o); EndPaint(w, &ps); if (c.left < c.right) InvalidateRect(w, &c, FALSE);
}
static void to_window(int x0, int y0, int x1, int y1, RECT *r)  /* points of the picture: all that they touch */
{
    if (zoom > 0) { r->left = x0 * zoom - vx; r->top = y0 * zoom - vy; r->right = x1 * zoom - vx; r->bottom = y1 * zoom - vy; }
    else { r->left = x0 / -zoom - vx; r->top = y0 / -zoom - vy; r->right = (x1 - 1) / -zoom + 1 - vx; r->bottom = (y1 - 1) / -zoom + 1 - vy; }
    r->left = MAX(r->left, 0); r->top = MAX(r->top, 0); r->right = MIN(r->right, (int)vw); r->bottom = MIN(r->bottom, (int)vh);
}
static void show_at_once(void)                  /* while a stroke is made */
{
    RECT r; HDC dc; HPALETTE o; if (dx0 >= dx1) return;
    to_window(dx0, dy0, dx1, dy1, &r); dirty_none(); if (r.left >= r.right || r.top >= r.bottom) return;
    over_hide(); view_draw(r.left, r.top, r.right, r.bottom); dc = GetDC(canvas); o = colours_on(dc); blit(dc, r.left, r.top, r.right, r.bottom); colours_off(dc, o); ReleaseDC(canvas, dc);
}
static void show_rect(int x0, int y0, int x1, int y1) { RECT r; if (x0 >= x1 || y0 >= y1) return; to_window(x0 - 1, y0 - 1, x1 + 1, y1 + 1, &r); out_of_date(r.left, r.top, r.right, r.bottom); over_hide(); if (r.left < r.right && r.top < r.bottom) InvalidateRect(canvas, &r, FALSE); }
void show_part(void) { show_rect(dx0, dy0, dx1, dy1); dirty_none(); }

static void bars(void)
{
    static u8 inside; int w = zoom > 0 ? doc.w * zoom : doc.w / -zoom, h = zoom > 0 ? doc.h * zoom : doc.h / -zoom; if (inside) return;
    inside = 1; SetScrollRange(canvas, SB_HORZ, 0, MAX(1, w - (int)vw), FALSE); SetScrollPos(canvas, SB_HORZ, MAX(0, vx), TRUE); SetScrollRange(canvas, SB_VERT, 0, MAX(1, h - (int)vh), FALSE); SetScrollPos(canvas, SB_VERT, MAX(0, vy), TRUE); inside = 0;
}
static void title(void)
{
    static char was[150]; char b[150], z[12], *n = path, *p; for (p = path; *p; p++) if (*p == '\\' || *p == ':') n = p + 1;
    wsprintf(z, zoom > 0 ? "%d00%%" : "1:%d", zoom > 0 ? zoom : -zoom); wsprintf(b, "Pictor - %s%s  (%u x %u, %s)", (LPSTR)(*n ? n : text(T_NONAME)), (LPSTR)(modified ? " *" : ""), doc.w, doc.h, (LPSTR)z);
    if (strcmp(b, was)) { strcpy(was, b); SetWindowText(frame, b); }
}
void show_all(void) { over_hide(); view_fix(); out_of_date(0, 0, vw, vh); InvalidateRect(canvas, NULL, FALSE); bars(); title(); panel_layers(); }
static void changed_here(void) { modified = 1; show_part(); title(); }                  /* after a step that says where */

static void set_zoom(i16 z, int x, int y)       /* what is at x, y of the window stays there */
{
    i16 dx, dy; int wx, wy; if (z == zoom) return;
    to_doc(x, y, &dx, &dy); zoom = z; vx = vy = 0; to_view(dx >> 4, dy >> 4, &wx, &wy); vx = wx - x; vy = wy - y; show_all();
}
static const i16 steps[] = { -8, -4, -3, -2, 1, 2, 3, 4, 6, 8, 12, 16 };
static void zoom_by(int d, int x, int y) { int i; for (i = 0; steps[i] != zoom; i++) ; i += d; if (i >= 0 && i < 12) set_zoom(steps[i], x, y); }
static void zoom_fit(void) { int i; for (i = 4; i && (steps[i] > 0 ? doc.w > vw || doc.h > vh : doc.w / -steps[i] > vw || doc.h / -steps[i] > vh); i--) ; zoom = steps[i]; vx = vy = 0; show_all(); }

static void pan(int dx, int dy)                 /* so far to the right and down in the picture; by 8, for the pattern of the colours */
{
    i16 x = vx, y = vy; int mx, my; RECT r; dx = dx / 8 * 8; dy = dy / 8 * 8;
    vx += dx; vy += dy; view_fix(); mx = x - vx; my = y - vy;
    if ((mx & 7) || (my & 7)) { vx = x - (mx = mx / 8 * 8); vy = y - (my = my / 8 * 8); }                  /* at the edges */
    if (!mx && !my) return;
    over_hide(); UpdateWindow(canvas); view_shift(mx, my); if (abs(mx) >= (int)vw || abs(my) >= (int)vh) { show_all(); return; }
    if (mx > 0) out_of_date(0, 0, mx, vh); else out_of_date(vw + mx, 0, vw, vh); if (my > 0) out_of_date(0, 0, vw, my); else out_of_date(0, vh + my, vw, vh);
    { int s; for (s = 0; s < STRIPS && s * STRIP < (int)vh; s++) if (old[s].b - old[s].a > (int)vw) old[s].b = vw; }
    SetRect(&r, 0, 0, vw, vh); ScrollWindow(canvas, mx, my, &r, &r); bars(); UpdateWindow(canvas);
}

/* ---- lines over the picture, drawn twice to take them away ---- */
static u8 over_on, dragging, cancelled; static int mx = -100, my = -100;                /* the mouse */
static int ax, ay, bx, by_, pan_x, pan_y;       /* what is being drawn, in points of the picture */
static i16 FAR *las; static u16 nlas; static i16 last_x = -1, last_y;
static void corner(int x, int y, int *wx, int *wy) { to_view(x, y, wx, wy); }
static int ring;                                /* the outline of the brush that is seen: it has to go as it came */
static void over_draw(void)
{
    HDC dc = GetDC(canvas); HPEN p; HBRUSH b; int x0, y0, x1, y1, t = tool; u16 i; IntersectClipRect(dc, 0, 0, vw, vh);
    SetROP2(dc, R2_NOT); p = SelectObject(dc, GetStockObject(BLACK_PEN)); b = SelectObject(dc, GetStockObject(NULL_BRUSH));
    if (!dragging) { int d = ring, r = d / 2; if (d > 4) Ellipse(dc, mx - r, my - r, mx - r + d + 1, my - r + d + 1); }
    else if (t == LASSO) { for (i = 0; i < nlas; i++) { corner(las[2 * i], las[2 * i + 1], &x0, &y0); if (i) LineTo(dc, x0, y0); else MoveTo(dc, x0, y0); } }
    else if (t == LINE || t == GRADIENT) { corner(ax, ay, &x0, &y0); corner(bx, by_, &x1, &y1); if (zoom > 1) { x0 += zoom / 2; y0 += zoom / 2; x1 += zoom / 2; y1 += zoom / 2; } MoveTo(dc, x0, y0); LineTo(dc, x1, y1); }
    else {
        int a = MIN(ax, bx), c = MIN(ay, by_), e = MAX(ax, bx) + 1, f = MAX(ay, by_) + 1;
        if (t == MOVE) { sel_box(&a, &c, &e, &f); a += bx - ax; e += bx - ax; c += by_ - ay; f += by_ - ay; }
        corner(a, c, &x0, &y0); corner(e, f, &x1, &y1); if (x1 <= x0) x1 = x0 + 1; if (y1 <= y0) y1 = y0 + 1;
        if (t == ELLIPSE || t == SEL_ELLIPSE) Ellipse(dc, x0, y0, x1 + 1, y1 + 1); else Rectangle(dc, x0, y0, x1 + 1, y1 + 1);
    }
    SelectObject(dc, p); SelectObject(dc, b); ReleaseDC(canvas, dc);
}
void over_hide(void) { if (over_on) { over_on = 0; over_draw(); } }
static void over_show(void) { if (!over_on) { ring = zoom > 0 ? set[tool].size * zoom : set[tool].size / -zoom; over_draw(); over_on = 1; } }

/* ---- the mouse on the picture ---- */
static u8 stroke_, space, sel_how; static int timer; static char hint[80];
static u8 is_brush(u8 t) { return t <= ERASER; }
static void the_brush(Brush *b, u8 t)
{
    b->size = set[t].size; b->hard = t == PENCIL ? 255 : set[t].hard; b->op = set[t].op; b->flow = 0;
    if (t == RECTANGLE || t == ELLIPSE) b->hard = 230;
    if (t == AIR) { b->flow = (u8)(set[t].op / 5 + 1); b->op = 255; }
}
static void after(void)                         /* something may not have had enough memory */
{
    if (no_memory == 1) { no_memory = 0; over_hide(); MessageBox(frame, text(T_MEMORY), "Pictor", MB_OK | MB_ICONEXCLAMATION); } no_memory = 0;
}
static void pick(int x, int y) { i16 dx, dy; to_doc(x, y, &dx, &dy); dx >>= 4; dy >>= 4; if (dx < 0 || dy < 0 || dx >= (int)doc.w || dy >= (int)doc.h) return; point(dx, dy, fg); panel_colour(); }
static void straight(void)                      /* with Shift: as wide as high, or by 45 degrees */
{
    int dx = bx - ax, dy = by_ - ay, m = MAX(abs(dx), abs(dy)); if (GetKeyState(VK_SHIFT) >= 0) return;
    if (tool == LINE || tool == GRADIENT) { if (abs(dx) * 2 < abs(dy)) dx = 0; else if (abs(dy) * 2 < abs(dx)) dy = 0; else { dx = dx < 0 ? -m : m; dy = dy < 0 ? -m : m; } }
    else if (tool == RECTANGLE || tool == ELLIPSE || (sel_how == S_NEW && (tool == SEL_RECT || tool == SEL_ELLIPSE))) { dx = dx < 0 ? -m : m; dy = dy < 0 ? -m : m; }
    bx = ax + dx; by_ = ay + dy;
}
static void sel_changed(int a, int c, int e, int f)     /* what was selected was between them */
{
    int x0, y0, x1, y1; if (!sel_box(&x0, &y0, &x1, &y1)) { x0 = a; y0 = c; x1 = e; y1 = f; } else if (e > a) { x0 = MIN(x0, a); y0 = MIN(y0, c); x1 = MAX(x1, e); y1 = MAX(y1, f); }
    show_rect(x0 - 8, y0 - 8, x1 + 8, y1 + 8); after();
}
static void write_text(int x, int y);

static void mouse_down(int x, int y, u8 right)
{
    i16 dx, dy; Brush b; u8 c[3]; HCURSOR h; int q[4];
    if (dragging || stroke_) return;
    SetFocus(frame); over_hide(); cancelled = 0; to_doc(x, y, &dx, &dy); mx = x; my = y;
    if (space || tool == HAND) { dragging = 2; pan_x = x; pan_y = y; SetCapture(canvas); return; }
    if (tool == ZOOM) { zoom_by(right || GetKeyState(VK_SHIFT) < 0 ? -1 : 1, x, y); return; }
    if (right || tool == PICK) { pick(x, y); return; }
    sel_how = GetKeyState(VK_CONTROL) < 0 ? S_TAKE : GetKeyState(VK_SHIFT) < 0 ? S_ADD : S_NEW;
    if (is_brush(tool)) {
        if (!doc.p[CUR_SLOT].vis) { MessageBeep(0); return; }
        the_brush(&b, tool); dirty_none(); memcpy(c, fg, 3);
        if (GetKeyState(VK_SHIFT) < 0 && last_x >= 0) { stroke_begin(&b, c, tool == ERASER, mirror, last_x, last_y); stroke_line(dx, dy); } else stroke_begin(&b, c, tool == ERASER, mirror, dx, dy);
        stroke_ = 1; last_x = MAX(0, dx); last_y = dy; show_at_once(); SetCapture(canvas); if (tool == AIR) timer = SetTimer(canvas, 1, 55, NULL); return;
    }
    dx >>= 4; dy >>= 4; ax = bx = dx; ay = by_ = dy;
    switch (tool) {
    case FILL: case WAND:
        if (dx < 0 || dy < 0 || dx >= (int)doc.w || dy >= (int)doc.h) return;
        h = busy(); if (tool == FILL) { fill_at(dx, dy, fg, set[FILL].op, tolerance); changed_here(); } else { if (!sel_box(q, q + 1, q + 2, q + 3)) q[2] = q[0]; sel_like(dx, dy, tolerance, sel_how); sel_changed(q[0], q[1], q[2], q[3]); } ready(h); after(); return;
    case TEXT: write_text(dx, dy); return;
    case LASSO: if (!las && !(las = (i16 FAR *)mem_get(8000))) return; nlas = 1; las[0] = dx; las[1] = dy;
    }
    dragging = 1; SetCapture(canvas); over_show();
}

static void mouse_move(int x, int y)
{
    i16 dx, dy; MSG m; char b[80];
    if (x == mx && y == my && !stroke_) return;
    if (dragging == 2) { int a = pan_x - x, c = pan_y - y; if (abs(a) >= 8 || abs(c) >= 8) { pan(a, c); pan_x = x + a % 8; pan_y = y + c % 8; } mx = x; my = y; return; }
    if (!stroke_) over_hide();
    mx = x; my = y; to_doc(x, y, &dx, &dy);
    if (stroke_) { stroke_to(dx, dy); last_x = MAX(0, dx); last_y = dy; if (!PeekMessage(&m, canvas, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_NOREMOVE) || dx1 - dx0 > 150 || dy1 - dy0 > 150) show_at_once(); return; }
    dx >>= 4; dy >>= 4;
    if (dragging) {
        if (tool == LASSO) { if (nlas < 1999 && (dx != las[2 * nlas - 2] || dy != las[2 * nlas - 1])) { las[2 * nlas] = dx; las[2 * nlas + 1] = dy; nlas++; } } else { bx = dx; by_ = dy; straight(); }
        over_show(); wsprintf(b, tool == LASSO || tool == GRADIENT || tool == LINE || tool == MOVE ? "%d, %d" : "%d x %d", abs(bx - ax) + (tool != MOVE && tool != LINE), abs(by_ - ay) + (tool != MOVE && tool != LINE)); if (tool != LASSO) say(b);
    } else { if (is_brush(tool) || tool == LINE) over_show(); wsprintf(b, "%d, %d    %s", dx, dy, (LPSTR)hint); say(b); }
}

static void mouse_up(void)
{
    Brush b; HCURSOR h; int q[4]; u8 t = tool, was = dragging;
    if (stroke_) { stroke_ = 0; if (timer) { KillTimer(canvas, 1); timer = 0; } ReleaseCapture(); stroke_end(); show_at_once(); modified = 1; title(); after(); return; }
    if (!dragging) return;
    over_hide(); dragging = 0; ReleaseCapture(); if (was == 2 || cancelled) return;
    if (ax == bx && ay == by_ && t != LASSO) { if (t >= SEL_RECT && t <= SEL_ELLIPSE && sel_on) { sel_box(q, q + 1, q + 2, q + 3); sel_none(); sel_changed(q[0], q[1], q[2], q[3]); return; } if (t != LINE && t != RECTANGLE) return; }
    h = busy();
    if (t >= SEL_RECT && t <= LASSO) {
        if (!sel_box(q, q + 1, q + 2, q + 3)) q[2] = q[0];
        if (t == SEL_RECT) sel_rect(ax, ay, bx, by_, sel_how); else if (t == SEL_ELLIPSE) sel_ellipse(ax, ay, bx, by_, sel_how); else sel_lasso(las, nlas, sel_how);
        sel_changed(q[0], q[1], q[2], q[3]); ready(h); return;
    }
    dirty_none(); the_brush(&b, t);
    switch (t) {
    case LINE: stroke_begin(&b, fg, 0, 0, ax * 16 + 8, ay * 16 + 8); stroke_line(bx * 16 + 8, by_ * 16 + 8); stroke_end(); break;
    case RECTANGLE: if (filled) fill_rect(ax, ay, bx, by_, fg, b.op); else outline(0, ax, ay, bx, by_, &b, fg); break;
    case ELLIPSE: if (filled) fill_ellipse(ax, ay, bx, by_, fg, b.op); else outline(1, ax, ay, bx, by_, &b, fg); break;
    case GRADIENT: gradient(ax, ay, bx, by_, round_, fg, to_none ? NULL : bg, set[GRADIENT].op); break;
    case MOVE: move_by(bx - ax, by_ - ay); dirty(0, 0, doc.w, doc.h); break;
    }
    ready(h); changed_here(); after();
}
static void escape(void)                        /* gives up what is being dragged */
{
    if (stroke_) { stroke_ = 0; if (timer) { KillTimer(canvas, 1); timer = 0; } ReleaseCapture(); stroke_end(); undo(); dirty(0, 0, doc.w, doc.h); show_part(); }
    else if (dragging) { over_hide(); cancelled = 1; dragging = 0; ReleaseCapture(); }
}

void choose_tool(u8 t)
{
    if (stroke_ || dragging) return;
    over_hide(); tool = t; panel_tools(); panel_options(); strncpy(hint, text(T_TOOL + t), sizeof hint - 1); say(hint);
}

/* ---- dialogs ---- */
static int asked[3], low[3], high[3]; static u8 nasked, paper_, keep_; static char typed[400]; static LOGFONT look; static u8 look_set;
static int dialog(int id, DLGPROC f) { FARPROC p = MakeProcInstance((FARPROC)f, inst); int r; over_hide(); r = DialogBox(inst, MAKEINTRESOURCE(lang + id), frame, (DLGPROC)p); FreeProcInstance(p); UpdateWindow(frame); return r; }
static void centre(HWND d) { RECT r, f; GetWindowRect(d, &r); GetWindowRect(frame, &f); SetWindowPos(d, NULL, MAX(0, (f.left + f.right - r.right + r.left) / 2), MAX(0, (f.top + f.bottom - r.bottom + r.top) / 3), 0, 0, SWP_NOSIZE | SWP_NOZORDER); }
BOOL FAR PASCAL __export dlg_bars(HWND d, UINT m, WPARAM w, LPARAM l)   /* up to three scroll bars; also About */
{
    int i, v; HWND b;
    switch (m) {
    case WM_INITDIALOG: centre(d); for (i = 0; i < (int)nasked; i++) { SetScrollRange(GetDlgItem(d, I_FIRST + i), SB_CTL, low[i], high[i], FALSE); SetScrollPos(GetDlgItem(d, I_FIRST + i), SB_CTL, asked[i], TRUE); SetDlgItemInt(d, I_SAYS + i, asked[i], TRUE); } return TRUE;
    case WM_HSCROLL:
        b = (HWND)HIWORD(l); i = GetDlgCtrlID(b) - I_FIRST; if (i < 0 || i >= (int)nasked) return FALSE; v = asked[i];
        switch (w) { case SB_LINEUP: v--; break; case SB_LINEDOWN: v++; break; case SB_PAGEUP: v -= (high[i] - low[i]) / 10 + 1; break; case SB_PAGEDOWN: v += (high[i] - low[i]) / 10 + 1; break; case SB_THUMBTRACK: case SB_THUMBPOSITION: v = (int)LOWORD(l); break; case SB_TOP: v = low[i]; break; case SB_BOTTOM: v = high[i]; }
        v = MAX(low[i], MIN(v, high[i])); if (v != asked[i]) { asked[i] = v; SetScrollPos(b, SB_CTL, v, TRUE); SetDlgItemInt(d, I_SAYS + i, v, TRUE); } return TRUE;
    case WM_COMMAND: if (w == IDOK || w == IDCANCEL) { EndDialog(d, w == IDOK); return TRUE; }
    }
    return FALSE;
}
BOOL FAR PASCAL __export dlg_size(HWND d, UINT m, WPARAM w, LPARAM l)   /* width and height: a new picture, or another size */
{
    static u8 inside; int i; BOOL ok; UINT v;
    switch (m) {
    case WM_INITDIALOG: centre(d); inside = 1; for (i = 0; i < 2; i++) SetDlgItemInt(d, I_FIRST + i, asked[i], FALSE); inside = 0; if (GetDlgItem(d, I_WHITE)) CheckRadioButton(d, I_WHITE, I_CLEAR, I_WHITE + paper_); if (GetDlgItem(d, I_KEEP)) CheckDlgButton(d, I_KEEP, keep_); return TRUE;
    case WM_COMMAND:
        if ((w == I_FIRST || w == I_FIRST + 1) && HIWORD(l) == EN_CHANGE && !inside && GetDlgItem(d, I_KEEP) && IsDlgButtonChecked(d, I_KEEP)) {
            v = GetDlgItemInt(d, w, &ok, FALSE); if (ok && v && v <= MAX_W) { inside = 1; SetDlgItemInt(d, w == I_FIRST ? I_FIRST + 1 : I_FIRST, (UINT)MAX(1, w == I_FIRST ? ((u32)v * doc.h + doc.w / 2) / doc.w : ((u32)v * doc.w + doc.h / 2) / doc.h), FALSE); inside = 0; }
        }
        if (w == IDOK) {
            for (i = 0; i < 2; i++) { v = GetDlgItemInt(d, I_FIRST + i, &ok, FALSE); if (!ok || !v || v > MAX_W) { MessageBeep(0); SetFocus(GetDlgItem(d, I_FIRST + i)); SendDlgItemMessage(d, I_FIRST + i, EM_SETSEL, 0, MAKELONG(0, -1)); return TRUE; } asked[i] = v; }
            for (i = 0; i < 3; i++) if (GetDlgItem(d, I_WHITE + i) && IsDlgButtonChecked(d, I_WHITE + i)) paper_ = (u8)i;
            if (GetDlgItem(d, I_KEEP)) keep_ = IsDlgButtonChecked(d, I_KEEP) != 0; EndDialog(d, 1); return TRUE;
        }
        if (w == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}
BOOL FAR PASCAL __export dlg_text(HWND d, UINT m, WPARAM w, LPARAM l)   /* a text and its letters, or a name */
{
    CHOOSEFONT c; (void)l;
    switch (m) {
    case WM_INITDIALOG: centre(d); SendDlgItemMessage(d, I_FIRST, EM_LIMITTEXT, GetDlgItem(d, I_FONT) ? sizeof typed - 1 : 19, 0); SetDlgItemText(d, I_FIRST, typed); if (GetDlgItem(d, I_FONT)) SetDlgItemText(d, I_SAYS, look.lfFaceName); return TRUE;
    case WM_COMMAND:
        if (w == I_FONT) { memset(&c, 0, sizeof c); c.lStructSize = sizeof c; c.hwndOwner = d; c.lpLogFont = &look; c.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT; if (ChooseFont(&c)) SetDlgItemText(d, I_SAYS, look.lfFaceName); return TRUE; }
        if (w == IDOK) { GetDlgItemText(d, I_FIRST, typed, sizeof typed); EndDialog(d, 1); return TRUE; } if (w == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    }
    return FALSE;
}

/* ---- text: Windows draws it four times as large, in black and white; the mean of 16 points gives soft edges ---- */
static void write_text(int x, int y)
{
    static const u8 bits4[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 }; HDC dc, m; HBITMAP b, ob; HFONT f, of; LOGFONT g; u8 FAR *p; int w = 0, h, yy, j, i, n, k, lines; char *s, *e; HCURSOR c; RECT r; char name[20]; u16 st;
    if (!look_set) { memset(&look, 0, sizeof look); look.lfHeight = -40; look.lfWeight = FW_NORMAL; look.lfOutPrecision = OUT_TT_PRECIS; look.lfQuality = PROOF_QUALITY; lstrcpy(look.lfFaceName, "Arial"); look_set = 1; }
    typed[0] = 0; if (!dialog(D_TEXT, dlg_text) || !typed[0]) return;
    c = busy(); g = look; g.lfHeight *= 4; g.lfWidth *= 4; f = CreateFontIndirect(&g); dc = GetDC(canvas); m = CreateCompatibleDC(dc); ReleaseDC(canvas, dc); of = SelectObject(m, f);
    { TEXTMETRIC t; GetTextMetrics(m, &t); h = t.tmHeight; } n = h / 4;
    for (lines = 0, s = typed; *s; lines++) { for (e = s; *e && *e != '\r'; e++) ; w = MAX(w, (int)LOWORD(GetTextExtent(m, s, (int)(e - s)))); s = *e ? e + 2 : e; }
    w = MIN(w / 4 + 4, MAX((int)doc.w - x, 1)); st = (w * 4 + 15) / 16 * 2; b = CreateBitmap(w * 4, 32, 1, 1, NULL); p = (u8 FAR *)mem_get(st * 32);
    strncpy(name, typed, 19); name[19] = 0; for (i = 0; name[i]; i++) if ((u8)name[i] < 32) name[i] = 0;
    step_begin();
    if (b && p && layer_add(name) >= 0) {
        ob = SelectObject(m, b); SetBkMode(m, TRANSPARENT); SetTextColor(m, RGB(255, 255, 255)); dirty_none();        /* a device of two colours: white is 1 */
        for (yy = 0; yy < lines * n + 1 && !no_memory; yy += 8) {
            if (working(yy, lines * n + 1)) { no_memory = 2; break; }
            SetRect(&r, 0, 0, w * 4, 32); FillRect(m, &r, GetStockObject(BLACK_BRUSH));
            for (j = 0, s = typed; *s; j++) { for (e = s; *e && *e != '\r'; e++) ; if (j * n < yy + 8 && (j + 2) * n >= yy) TextOut(m, 4, (j * n - yy) * 4, s, (int)(e - s)); s = *e ? e + 2 : e; }
            GetBitmapBits(b, (LONG)st * 32, p);
            for (j = 0; j < 8; j++) { int a = y + yy + j; if (a < 0 || a >= (int)doc.h) continue;
                for (i = 0; i < w; i += k) {
                    int q, o; u8 any = 0; k = MIN(w - i, 64 - ((x + i) & 63)); if (x + i < 0) { k = MIN(k, -(x + i)); continue; } if (x + i >= (int)doc.w) break;
                    for (o = 0; o < k; o++) { u8 FAR *z = p + (u16)j * 4 * st + ((i + o) >> 1); u8 v = 0; for (q = 0; q < 4; q++, z += st) v += bits4[(i + o) & 1 ? *z & 15 : *z >> 4]; cov[o] = v ? mul[(u16)set[TEXT].op << 8 | (u8)(v * 16 - 1)] : 0; any |= v; }
                    if (any) paint_row(CUR_SLOT, a, x + i, k, fg, 0);
                }
            }
        }
        dirty(x, y, x + w, y + lines * n + 1); SelectObject(m, ob);
    } else if (!no_memory) no_memory = 1;
    if (no_memory) step_cancel(); else step_end();
    if (p) mem_free(p); SelectObject(m, of); DeleteObject(f); if (b) DeleteObject(b); DeleteDC(m); ready(c); if (!no_memory) changed_here(); panel_layers(); after();
}

/* ---- the clipboard: other programs get a DIB, when they ask for it ---- */
static u8 own;
static HGLOBAL as_dib(void)                     /* 24 bits, over white */
{
    u32 st = ((u32)clip_w * 3 + 3) & ~3ul; HGLOBAL h; u8 __huge *p; BITMAPINFOHEADER FAR *b; u16 x, y, n, i; HCURSOR c;
    if (!clip || !(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, st * clip_h + 40))) return NULL;
    c = busy(); p = (u8 __huge *)GlobalLock(h); b = (BITMAPINFOHEADER FAR *)p; b->biSize = 40; b->biWidth = clip_w; b->biHeight = clip_h; b->biPlanes = 1; b->biBitCount = 24; b->biSizeImage = st * clip_h;
    for (y = 0; y < clip_h; y++) {
        u8 __huge *o = p + 40 + (u32)(clip_h - 1 - y) * st;
        for (x = 0; x < clip_w; x += n) { Tile t = clip[T_AT(x, y)]; u8 FAR *s = t + ((y & 63) << 8); n = MIN(TS, clip_w - x); for (i = 0; i < n; i++, o += 3, s += 4) if (t) { u8 a = 255 - s[3]; o[0] = s[2] + a; o[1] = s[1] + a; o[2] = s[0] + a; } else o[0] = o[1] = o[2] = 255; }
    }
    GlobalUnlock(h); ready(c); return h;
}
static HBITMAP as_bitmap(void)                  /* for older programs: in the colours of the screen */
{
    HGLOBAL h = as_dib(); BITMAPINFOHEADER FAR *b; HDC dc; HPALETTE o; HBITMAP m; if (!h) return NULL;
    b = (BITMAPINFOHEADER FAR *)GlobalLock(h); dc = GetDC(frame); o = colours_on(dc); m = CreateDIBitmap(dc, b, CBM_INIT, (u8 FAR *)b + 40, (BITMAPINFO FAR *)b, DIB_RGB_COLORS); colours_off(dc, o); ReleaseDC(frame, dc); GlobalUnlock(h); GlobalFree(h); return m;
}
static void give(u16 kind)                      /* the clipboard is open */
{
    HANDLE h = kind == CF_DIB ? (HANDLE)as_dib() : kind == CF_BITMAP ? (HANDLE)as_bitmap() : kind == CF_PALETTE && hpal ? (HANDLE)CreatePalette((LOGPALETTE FAR *)&lp) : NULL; if (h) SetClipboardData(kind, h);
}
static HGLOBAL from_bitmap(HBITMAP m, HPALETTE p)       /* a DIB of 256 colours */
{
    BITMAP b; HGLOBAL h, raw = NULL; BITMAPINFOHEADER FAR *d; HDC dc; HPALETTE o = NULL; int ok = 0, y; u32 st; u8 __huge *q;
    if (!GetObject(m, sizeof b, &b)) return NULL; st = (u32)b.bmWidth + 3 & ~3ul; h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, st * b.bmHeight + 1064); if (!h) return NULL;
    d = (BITMAPINFOHEADER FAR *)GlobalLock(h); d->biSize = 40; d->biWidth = b.bmWidth; d->biHeight = b.bmHeight; d->biPlanes = 1; d->biBitCount = 8;
    dc = GetDC(frame); if (p) { o = SelectPalette(dc, p, FALSE); RealizePalette(dc); }
    if (palettes && b.bmBitsPixel == 8 && b.bmPlanes == 1) {    /* its points are numbers of the colours of the screen as they are now */
        PALETTEENTRY FAR *e = (PALETTEENTRY FAR *)((u8 FAR *)d + 40); GetSystemPaletteEntries(dc, 0, 256, e); for (y = 0; y < 256; y++) { u8 r = e[y].peRed; e[y].peRed = e[y].peBlue; e[y].peBlue = r; e[y].peFlags = 0; }
        if ((raw = GlobalAlloc(GMEM_MOVEABLE, (u32)b.bmWidthBytes * b.bmHeight)) != NULL) {
            q = (u8 __huge *)GlobalLock(raw); ok = GetBitmapBits(m, (LONG)b.bmWidthBytes * b.bmHeight, q) != 0;
            for (y = 0; y < b.bmHeight; y++) { u8 __huge *t = (u8 __huge *)d + 1064 + st * (b.bmHeight - 1 - y), __huge *f = q + (u32)y * b.bmWidthBytes; int x; for (x = 0; x < b.bmWidth; x++) *t++ = *f++; }
            GlobalUnlock(raw); GlobalFree(raw);
        }
    } else ok = GetDIBits(dc, m, 0, b.bmHeight, (u8 FAR *)d + 1064, (BITMAPINFO FAR *)d, DIB_RGB_COLORS);
    if (p) SelectPalette(dc, o, FALSE); ReleaseDC(frame, dc); d->biCompression = BI_RGB; d->biClrUsed = 256; GlobalUnlock(h); if (!ok) { GlobalFree(h); return NULL; } return h;
}
static void copy(u8 all)
{
    HCURSOR h = busy(); if (!copy_sel(all)) { ready(h); no_memory = 1; after(); return; }
    if (OpenClipboard(frame)) { EmptyClipboard(); SetClipboardData(CF_DIB, NULL); SetClipboardData(CF_BITMAP, NULL); if (hpal) SetClipboardData(CF_PALETTE, NULL); CloseClipboard(); own = 1; } ready(h);
}
static u8 save_first(void);
static void paste(void)
{
    HGLOBAL h, made = NULL; int x = (zoom > 0 ? (vx + (int)vw / 2) / zoom : (vx + (int)vw / 2) * -zoom), y = (zoom > 0 ? (vy + (int)vh / 2) / zoom : (vy + (int)vh / 2) * -zoom), e; HCURSOR c; BITMAPINFOHEADER FAR *b; u32 at;
    c = busy();
    if (own && clip) { x = MAX(0, MIN(x - (int)clip_w / 2, (int)doc.w - (int)clip_w)); y = MAX(0, MIN(y - (int)clip_h / 2, (int)doc.h - (int)clip_h)); if (!paste_at(x, y, text(T_PASTED)) && !no_memory) no_memory = 1; }
    else if (OpenClipboard(frame)) {
        h = GetClipboardData(CF_DIB); if (!h) { HBITMAP m = GetClipboardData(CF_BITMAP); if (m) h = made = from_bitmap(m, GetClipboardData(CF_PALETTE)); }
        if (!h) { CloseClipboard(); ready(c); say(text(T_NOTHING)); return; }
        b = (BITMAPINFOHEADER FAR *)GlobalLock(h); at = b->biSize + 14; if (b->biBitCount <= 8) at += (u32)(b->biClrUsed ? (u16)b->biClrUsed : 1u << b->biBitCount) * 4;
        memset(memo_head, 0, 14); memo_head[0] = 'B'; memo_head[1] = 'M'; memcpy(memo_head + 10, &at, 4);
        memo = (u8 __huge *)b; memo_at = 0; file_size = GlobalSize(h) + 14; e = load_layer(); memo = NULL; GlobalUnlock(h); if (made) GlobalFree(made); CloseClipboard(); no_memory = 0; if (!e) { strncpy(doc.p[CUR_SLOT].name, text(T_PASTED), 19); } if (e) { ready(c); if (e != 6) MessageBox(frame, text(T_ERROR + e), "Pictor", MB_OK | MB_ICONEXCLAMATION); return; }
    }
    ready(c); modified = 1; if (tool != MOVE) choose_tool(MOVE); show_all(); after();
}

/* ---- files ---- */
static char *extension(char *p) { char *e = NULL; for (; *p; p++) if (*p == '.') e = p; else if (*p == '\\') e = NULL; return e; }
static void open_as(char *name, u8 layer)
{
    int e; HCURSOR h; u8 none;
    h = busy(); file = _lopen(name, OF_READ | OF_SHARE_DENY_WRITE); if (file == HFILE_ERROR) e = 1;
    else { file_size = _llseek(file, 0, 2); _llseek(file, 0, 0); e = layer ? load_layer() : load_new(); _lclose(file); file = HFILE_ERROR; }
    ready(h); no_memory = 0; none = !layer && !load_w;
    if (!layer && e != 1 && !none) { strcpy(path, name); modified = 0; last_x = -1; zoom_fit(); } else if (layer && !e) { modified = 1; show_all(); }
    if (e && e != 6) MessageBox(frame, text(T_ERROR + e), "Pictor", MB_OK | MB_ICONEXCLAMATION);
}
static u8 ask_name(char *name, u8 save)
{
    static char filter[160]; OPENFILENAME o; char *p; memset(&o, 0, sizeof o);
    lstrcpy(filter, text(save ? T_SAVES : T_OPENS)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
    o.lStructSize = sizeof o; o.hwndOwner = frame; o.lpstrFilter = filter; o.nFilterIndex = 1; o.lpstrFile = name; o.nMaxFile = 100; o.Flags = OFN_HIDEREADONLY | (save ? OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST);
    if (save) { p = extension(name); o.nFilterIndex = p && !lstrcmpi(p, ".PNG") ? 2 : p && !lstrcmpi(p, ".BMP") ? 3 : 1; }
    over_hide(); if (!(save ? GetSaveFileName(&o) : GetOpenFileName(&o))) return 0;
    AnsiUpper(name); if (!save) return 1;
    p = extension(name); if (!p || (strcmp(p, ".ORA") && strcmp(p, ".PNG") && strcmp(p, ".BMP"))) { if (p) *p = 0; strcat(name, o.nFilterIndex == 2 ? ".PNG" : o.nFilterIndex == 3 ? ".BMP" : ".ORA"); }
    { OFSTRUCT f; char b[260]; if (OpenFile(name, &f, OF_EXIST) != HFILE_ERROR) { wsprintf(b, text(T_EXISTS), (LPSTR)name); if (MessageBox(frame, b, "Pictor", MB_YESNO | MB_ICONQUESTION) != IDYES) return 0; } } return 1;
}
static u8 save(u8 as)                           /* first into another file, so that the old one is lost only when the new one is whole */
{
    char name[110], other[110], *p; int e; HCURSOR h; u8 kind;
    if (stroke_ || dragging) return 0;
    strcpy(name, path); p = extension(name); if (p && strcmp(p, ".ORA") && strcmp(p, ".PNG") && strcmp(p, ".BMP")) { strcpy(p, doc.n > 1 ? ".ORA" : ".PNG"); as = 1; }
    if (as || !*name) { if (!ask_name(name, 1)) return 0; } UpdateWindow(frame);
    p = extension(name); kind = !strcmp(p, ".PNG") ? AS_PNG : !strcmp(p, ".BMP") ? AS_BMP : AS_ORA; strcpy(other, name); strcpy(extension(other), ".$$$");
    h = busy(); file = _lcreat(other, 0); e = 1; if (file != HFILE_ERROR) { e = save_as(kind); if (_lclose(file) == HFILE_ERROR && !e) e = 1; file = HFILE_ERROR; }
    if (!e) { remove(name); if (rename(other, name)) e = 1; } else remove(other);
    ready(h); no_memory = 0; if (e) { if (e != 6) MessageBox(frame, text(e == 1 ? T_ERROR + 7 : T_ERROR + 3), "Pictor", MB_OK | MB_ICONEXCLAMATION); return 0; }
    strcpy(path, name); modified = 0; title(); if (kind != AS_ORA && doc.n > 1) say(text(T_FLAT)); return 1;
}
static u8 save_first(void)                      /* 0: do not go on */
{
    int r; if (!modified) return 1;
    over_hide(); r = MessageBox(frame, text(T_CHANGED), "Pictor", MB_YESNOCANCEL | MB_ICONQUESTION); return r == IDNO || (r == IDYES && save(0));
}
static void first_name(void) { char b[40]; wsprintf(b, text(T_LAYER), 1); b[19] = 0; strcpy(doc.p[CUR_SLOT].name, b); }
static void new_picture(u16 w, u16 h) { u8 w_ = 255; if (paper_ == 1) doc_new(w, h, 1, bg[0], bg[1], bg[2]); else doc_new(w, h, paper_ == 0, w_, w_, w_); first_name(); path[0] = 0; modified = 0; last_x = -1; zoom_fit(); }

/* ---- commands ---- */
static void colours(u8 kind, const u8 *t, const i16 *m) { HCURSOR h = busy(); adjust(kind, t, m); ready(h); modified = 1; show_all(); after(); }
static u8 t[768];                               /* new values of red, green, blue */
static void bright(void)
{
    int i, v; nasked = 2; low[0] = low[1] = -100; high[0] = high[1] = 100; asked[0] = asked[1] = 0; if (!dialog(D_BRIGHT, dlg_bars) || (!asked[0] && !asked[1])) return;
    for (i = 0; i < 256; i++) { i32 c = asked[1] < 0 ? 100 + asked[1] : 100 + asked[1] * 3; v = (int)((i - 128) * c / 100) + 128 + (int)(asked[0] * 255l / 200); t[i] = t[i + 256] = t[i + 512] = (u8)MAX(0, MIN(v, 255)); }
    colours(A_TABLE, t, NULL);
}
static void hue_(int turn, int strong, int light)       /* turned around grey; 9 parts in 256 */
{
    static i16 m[9]; static const i16 lum[3] = { 77, 150, 29 }; static const i16 c12[13] = { 256, 222, 128, 0, -128, -222, -256, -222, -128, 0, 128, 222, 256 }; i16 i, j, k, a = (turn + 360) % 360, c, s, f = a % 30; i32 v, u; i16 r[9];
    k = a / 30; c = c12[k] + (c12[k + 1] - c12[k]) * f / 30; k = (k + 9) % 12; s = c12[k] + (c12[k + 1] - c12[k]) * f / 30;     /* the sine is the cosine 90 degrees before */
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { v = (i32)(256 - c) * 85 / 256; if (i == j) v += c; else v += (i32)((j - i + 3) % 3 == 1 ? -s : s) * 148 / 256; r[i * 3 + j] = (i16)v; }
    for (i = 0; i < 3; i++) for (j = 0; j < 3; j++) { u = 0; for (k = 0; k < 3; k++) u += (i32)r[i * 3 + k] * ((k == j ? (i32)strong * 256 / 100 : 0) + (i32)lum[j] * (100 - strong) / 100) / 256; m[i * 3 + j] = (i16)(u * light / 100); }
    colours(A_MATRIX, NULL, m);
}
static void turn(u8 kind, u16 w, u16 h, int x, int y) { HCURSOR c = busy(); int ok = transform(kind, w, h, x, y); ready(c); if (ok) modified = 1; last_x = -1; show_all(); after(); }
static void look_again(void) { u16 x0, y0, x1, y1; touched_area(&x0, &y0, &x1, &y1); modified = 1; if (x0 == 0 && x1 == doc.w && y0 == 0 && y1 == doc.h) show_all(); else { show_rect(x0, y0, x1, y1); title(); panel_layers(); } }
static void swap_layers(int d) { int a = doc.cur, b = a + d; u8 s; if (b < 0 || b >= (int)doc.n) return; step_begin(); s = doc.order[a]; doc.order[a] = doc.order[b]; doc.order[b] = s; doc.cur = (u8)b; step_end(); modified = 1; show_all(); }

static void language(void)
{
    HMENU o = menu; lang = lang == ENGLISH ? SPANISH : ENGLISH; menu = LoadMenu(inst, MAKEINTRESOURCE(lang)); SetMenu(frame, menu); DestroyMenu(o); CheckMenuItem(menu, V_PANELS, panels ? MF_CHECKED : MF_UNCHECKED);
    WritePrivateProfileString("Pictor", "Language", lang == SPANISH ? "es" : "en", "PICTOR.INI"); choose_tool(tool); InvalidateRect(side, NULL, FALSE); title();
}
static void panels_on(u8 on) { RECT r; panels = on; left_w = on ? 56 : 0; right_w = on ? 136 : 0; CheckMenuItem(menu, V_PANELS, on ? MF_CHECKED : MF_UNCHECKED); over_hide(); GetClientRect(frame, &r); panel_place(r.right, r.bottom); }

void command(u16 id)
{
    char b[110]; int x0, y0, x1, y1, i; u8 c; HCURSOR h; static const i16 sepia[9] = { 101, 197, 48, 89, 176, 43, 70, 137, 34 };
    if (stroke_ || (dragging && id != K_TOOL)) return;
    if (id >= K_TOOL && id < K_TOOL + TOOLS) { choose_tool((u8)(id - K_TOOL)); return; }
    if (id >= K_STRENGTH && id < K_STRENGTH + 10) { i = id - K_STRENGTH; set[tool].op = (u8)(i ? i * 255 / 10 : 255); panel_options(); return; }
    over_hide();
    switch (id) {
    case M_NEW: if (!save_first()) break; asked[0] = doc.w; asked[1] = doc.h; if (dialog(D_NEW, dlg_size)) new_picture(asked[0], asked[1]); break;
    case M_OPEN: if (!save_first()) break; b[0] = 0; if (ask_name(b, 0)) { UpdateWindow(frame); open_as(b, 0); } break;
    case M_ADD: b[0] = 0; if (ask_name(b, 0)) { UpdateWindow(frame); open_as(b, 1); } break;
    case M_SAVE: save(0); break;
    case M_SAVEAS: save(1); break;
    case M_EXIT: SendMessage(frame, WM_CLOSE, 0, 0); break;
    case M_UNDO: if (undo()) look_again(); else MessageBeep(0); break;
    case M_REDO: if (redo()) look_again(); else MessageBeep(0); break;
    case M_CUT: case M_COPY: copy(0); if (id == M_COPY) break;
    case M_CLEAR: h = busy(); clear_layer(); ready(h); sel_box(&x0, &y0, &x1, &y1); dirty_none(); dirty(x0, y0, x1, y1); changed_here(); after(); break;
    case M_COPYALL: copy(1); break;
    case M_PASTE: paste(); break;
    case M_ALL: sel_rect(0, 0, doc.w - 1, doc.h - 1, S_NEW); sel_changed(0, 0, doc.w, doc.h); break;
    case M_NONE: if (sel_on) { sel_box(&x0, &y0, &x1, &y1); sel_none(); sel_changed(x0, y0, x1, y1); } break;
    case M_INVERTSEL: sel_invert(); sel_changed(0, 0, doc.w, doc.h); break;
    case M_SCALE: asked[0] = doc.w; asked[1] = doc.h; keep_ = 1; if (dialog(D_SIZE, dlg_size) && (asked[0] != (int)doc.w || asked[1] != (int)doc.h)) { turn(T_SCALE, asked[0], asked[1], 0, 0); } break;
    case M_CANVAS: asked[0] = doc.w; asked[1] = doc.h; keep_ = 0; if (dialog(D_SIZE, dlg_size)) turn(T_SHIFT, asked[0], asked[1], -((asked[0] - (int)doc.w) / 2), -((asked[1] - (int)doc.h) / 2)); break;
    case M_CROP: if (sel_box(&x0, &y0, &x1, &y1)) turn(T_SHIFT, x1 - x0, y1 - y0, x0, y0); else MessageBeep(0); break;
    case M_FLIPH: turn(T_FLIP_H, doc.w, doc.h, 0, 0); break;
    case M_FLIPV: turn(T_FLIP_V, doc.w, doc.h, 0, 0); break;
    case M_HALF: turn(T_HALF, doc.w, doc.h, 0, 0); break;
    case M_RIGHT: turn(T_RIGHT, doc.h, doc.w, 0, 0); break;
    case M_LEFT: turn(T_LEFT, doc.h, doc.w, 0, 0); break;
    case L_NEW: wsprintf(b, text(T_LAYER), doc.n + 1); b[19] = 0; step_begin(); if (layer_add(b) < 0) { step_cancel(); MessageBeep(0); } else { step_end(); modified = 1; title(); } panel_layers(); after(); break;
    case L_TWICE: strncpy(b, doc.p[CUR_SLOT].name, 19); b[19] = 0; h = busy(); step_begin(); c = CUR_SLOT;
        if (layer_add(b) < 0) { step_cancel(); MessageBeep(0); } else { u16 t; Tile p; doc.p[CUR_SLOT].op = doc.p[c].op; doc.p[CUR_SLOT].mode = doc.p[c].mode; for (t = 0; t < NT && !no_memory; t++) if (grid[c][t] && (p = touch(CUR_SLOT, t)) != NULL) fmemcpy(p, grid[c][t], TILE_BYTES); if (no_memory) step_cancel(); else step_end(); modified = 1; }
        ready(h); show_all(); after(); break;
    case L_DELETE: if (doc.n < 2) { MessageBeep(0); break; } step_begin(); layer_remove(doc.cur); step_end(); modified = 1; show_all(); after(); break;
    case L_UP: swap_layers(1); break;
    case L_DOWN: swap_layers(-1); break;
    case L_MERGE: if (!doc.cur) { MessageBeep(0); break; } h = busy(); merge_down(); ready(h); modified = 1; show_all(); after(); break;
    case L_NAME: strcpy(typed, doc.p[CUR_SLOT].name); if (dialog(D_NAME, dlg_text) && typed[0]) { step_begin(); memset(doc.p[CUR_SLOT].name, 0, 20); strncpy(doc.p[CUR_SLOT].name, typed, 19); step_end(); modified = 1; title(); panel_layers(); } break;
    case A_BRIGHT: bright(); break;
    case A_HUE: nasked = 3; low[0] = -180; high[0] = 180; asked[0] = 0; low[1] = 0; high[1] = 200; asked[1] = 100; low[2] = 0; high[2] = 200; asked[2] = 100; if (dialog(D_HUE, dlg_bars)) hue_(asked[0], asked[1], asked[2]); break;
    case A_INVERT: { for (i = 0; i < 768; i++) t[i] = (u8)(255 - (i & 255)); colours(A_TABLE, t, NULL); break; }
    case A_GREY: hue_(0, 0, 100); break;
    case A_SEPIA: colours(A_MATRIX, NULL, sepia); break;
    case A_BLUR: nasked = 1; low[0] = 1; high[0] = 8; asked[0] = 2; if (!dialog(D_BLUR, dlg_bars)) break; /* and on */
    case A_SHARPEN: h = busy(); blur((u8)(id == A_BLUR ? asked[0] : 1), id == A_SHARPEN); ready(h); modified = 1; show_all(); after(); break;
    case V_LARGER: zoom_by(1, vw / 2, vh / 2); break;
    case V_SMALLER: zoom_by(-1, vw / 2, vh / 2); break;
    case V_ACTUAL: set_zoom(1, vw / 2, vh / 2); break;
    case V_FIT: zoom_fit(); break;
    case V_PANELS: panels_on(!panels); break;
    case H_LANGUAGE: language(); break;
    case H_KEYS: strcpy((char *)t, text(T_KEYS)); strcat((char *)t, text(T_KEYS + 1)); MessageBox(frame, (char *)t, "Pictor", MB_OK); break;
    case H_ABOUT: nasked = 0; dialog(D_ABOUT, dlg_bars); break;
    case K_LESS: case K_MORE: i = set[tool].size; i += (id == K_MORE ? 1 : -1) * (i > 39 ? 5 : i > 15 ? 2 : 1); set[tool].size = (u8)MAX(1, MIN(i, MAX_SIZE)); panel_options(); break;
    case K_SWAP: memcpy(b, fg, 3); memcpy(fg, bg, 3); memcpy(bg, b, 3); panel_colour(); break;
    case K_PLAIN: memset(fg, 0, 3); memset(bg, 255, 3); panel_colour(); break;
    }
}

/* ---- windows ---- */
LRESULT FAR PASCAL __export canvasproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    int x = (int)LOWORD(l), y = (int)HIWORD(l), n; RECT r;
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: paint(w); return 0;
    case WM_SIZE:
        over_hide(); GetClientRect(w, &r); if (!r.right || !r.bottom || (r.right == (int)vw && r.bottom == (int)vh)) return 0;
        n = view_size(r.right, r.bottom); no_memory = !n; if (n && doc.w) { view_fix(); out_of_date(0, 0, vw, vh); InvalidateRect(w, NULL, FALSE); bars(); } return 0;
    case WM_LBUTTONDOWN: mouse_down(x, y, 0); return 0;
    case WM_RBUTTONDOWN: mouse_down(x, y, 1); return 0;
    case WM_MOUSEMOVE: if (!stroke_ && !dragging && (p & MK_RBUTTON) && tool != ZOOM) { pick(x, y); return 0; } mouse_move(x, y); return 0;
    case WM_LBUTTONUP: mouse_up(); return 0;
    case WM_TIMER: if (stroke_) { stroke_more(); show_at_once(); } return 0;
    case WM_HSCROLL: case WM_VSCROLL:
        n = m == WM_HSCROLL ? vw : vh; x = 0; switch (p) { case SB_LINEUP: x = -24; break; case SB_LINEDOWN: x = 24; break; case SB_PAGEUP: x = -n * 3 / 4; break; case SB_PAGEDOWN: x = n * 3 / 4; break; case SB_THUMBPOSITION: x = (int)LOWORD(l) - (m == WM_HSCROLL ? vx : vy); if (abs(x) < 8) x = 0; break; }
        if (m == WM_HSCROLL) pan(x, 0); else pan(0, x); return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(NULL, tool == HAND || space ? IDC_SIZE : tool == ZOOM ? IDC_UPARROW : tool == TEXT ? IDC_IBEAM : IDC_CROSS)); return 1; }
    }
    return DefWindowProc(w, m, p, l);
}
LRESULT FAR PASCAL __export statusproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; HFONT f; RECT r;
    if (m == WM_PAINT) { BeginPaint(w, &ps); f = SelectObject(ps.hdc, GetStockObject(ANSI_VAR_FONT)); SetBkMode(ps.hdc, TRANSPARENT); TextOut(ps.hdc, 6, 3, said, lstrlen(said)); SelectObject(ps.hdc, f); GetClientRect(w, &r); PatBlt(ps.hdc, 0, 0, r.right, 1, WHITENESS); EndPaint(w, &ps); return 0; }
    return DefWindowProc(w, m, p, l);
}
LRESULT FAR PASCAL __export frameproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    static char b[100]; int d;
    switch (m) {
    case WM_COMMAND: command(p); return 0;
    case WM_SIZE: if (p != SIZE_MINIMIZED && canvas) panel_place(LOWORD(l), HIWORD(l)); return 0;
    case WM_KEYDOWN:
        if (p == VK_SPACE && !space) { space = 1; if (!stroke_ && !dragging) over_hide(); }
        else if (p == VK_ESCAPE) escape();
        else if (p >= VK_LEFT && p <= VK_DOWN && !stroke_ && !dragging) {
            d = GetKeyState(VK_SHIFT) < 0 ? 8 : 1; if (tool == MOVE) { HCURSOR c = busy(); over_hide(); move_by(p == VK_LEFT ? -d : p == VK_RIGHT ? d : 0, p == VK_UP ? -d : p == VK_DOWN ? d : 0); ready(c); modified = 1; show_all(); after(); }
            else pan(p == VK_LEFT ? -48 : p == VK_RIGHT ? 48 : 0, p == VK_UP ? -48 : p == VK_DOWN ? 48 : 0);
        }
        return 0;
    case WM_KEYUP: if (p == VK_SPACE) space = 0; return 0;
    case WM_INITMENU: EnableMenuItem(menu, M_UNDO, can_undo() ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, M_REDO, can_redo() ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, M_CROP, sel_on ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, M_NONE, sel_on ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, L_MERGE, doc.cur ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, L_DELETE, doc.n > 1 ? MF_ENABLED : MF_GRAYED); EnableMenuItem(menu, M_PASTE, IsClipboardFormatAvailable(CF_DIB) || IsClipboardFormatAvailable(CF_BITMAP) ? MF_ENABLED : MF_GRAYED); return 0;
    case WM_QUERYNEWPALETTE: return colours_again(w);
    case WM_PALETTECHANGED: if ((HWND)p != w && (HWND)p != canvas && (HWND)p != side) colours_again(w); return 0;
    case WM_DESTROYCLIPBOARD: own = 0; return 0;
    case WM_RENDERFORMAT: give(p); return 0;
    case WM_RENDERALLFORMATS: if (own && OpenClipboard(w)) { EmptyClipboard(); give(CF_DIB); give(CF_BITMAP); give(CF_PALETTE); CloseClipboard(); } return 0;
    case WM_DROPFILES: DragQueryFile((HDROP)p, 0, b, sizeof b); DragFinish((HDROP)p); AnsiUpper(b); if (save_first()) open_as(b, 0); return 0;
    case WM_QUERYENDSESSION: return save_first();
    case WM_CLOSE: if (stroke_ || dragging || !save_first()) return 0; break;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, m, p, l);
}

int PASCAL WinMain(HINSTANCE h, HINSTANCE before, LPSTR line_, int how)
{
    WNDCLASS c; MSG m; HDC dc; char b[100], *q; int x, y; u8 i; static const u8 sizes[TOOLS] = { 12, 1, 30, 24, 1, 1, 3, 3, 3 };
    inst = h; GetPrivateProfileString("Pictor", "Language", "en", b, 8, "PICTOR.INI"); if (!lstrcmpi(b, "es")) lang = SPANISH;
    dc = GetDC(NULL); palettes = (GetDeviceCaps(dc, RASTERCAPS) & RC_PALETTE) != 0; i = !palettes && GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES) < 8 ? 2 : 6; ReleaseDC(NULL, dc);
    dirty_none(); if (!doc_init() || !brush_init() || !view_init(i) || !panel_init(before)) { MessageBox(NULL, text(T_MEMORY), "Pictor", MB_OK | MB_ICONSTOP); return 1; }
    make_colours(); for (i = 0; i < TOOLS; i++) { set[i].size = sizes[i] ? sizes[i] : 1; set[i].hard = i == BRUSH ? 150 : i == AIR ? 0 : 200; set[i].op = i == AIR ? 128 : 255; }
    if (!before) {
        memset(&c, 0, sizeof c); c.hInstance = h; c.hIcon = LoadIcon(h, MAKEINTRESOURCE(1)); c.lpfnWndProc = frameproc; c.lpszClassName = "Pictor"; c.hCursor = LoadCursor(NULL, IDC_ARROW); if (!RegisterClass(&c)) return 1;
        c.hIcon = NULL; c.lpfnWndProc = canvasproc; c.lpszClassName = "PictorCanvas"; c.hCursor = NULL; if (!RegisterClass(&c)) return 1;
        c.lpfnWndProc = statusproc; c.lpszClassName = "PictorStatus"; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = GetStockObject(LTGRAY_BRUSH); if (!RegisterClass(&c)) return 1;
    }
    menu = LoadMenu(h, MAKEINTRESOURCE(lang)); accel = LoadAccelerators(h, MAKEINTRESOURCE(1)); x = GetSystemMetrics(SM_CXSCREEN); y = GetSystemMetrics(SM_CYSCREEN);
    frame = CreateWindow("Pictor", "Pictor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x / 32, y / 32, x - x / 16, y - y / 16, NULL, menu, h, NULL); if (!frame) return 1;
#define CHILD(name, style) CreateWindow(name, "", WS_CHILD | WS_VISIBLE | (style), 0, 0, 0, 0, frame, NULL, h, NULL)
    if (!doc_new(MIN(1024, x) - 240, MIN(768, y) - 120, 1, 255, 255, 255)) return 1;
    first_name();
    tools = CHILD("PictorTools", 0); side = CHILD("PictorSide", 0); status = CHILD("PictorStatus", 0); canvas = CHILD("PictorCanvas", WS_HSCROLL | WS_VSCROLL);
    DragAcceptFiles(frame, TRUE); ShowWindow(frame, how == SW_SHOWNORMAL ? SW_SHOWMAXIMIZED : how); panels_on(1); choose_tool(BRUSH); title(); UpdateWindow(frame);
    for (i = 0; *line_ && i < 99; line_++) if (*line_ != ' ' && *line_ != '"') b[i++] = *line_; b[i] = 0; q = b; if (*q) { AnsiUpper(q); open_as(q, 0); }
    while (GetMessage(&m, NULL, 0, 0)) if (!TranslateAccelerator(frame, accel, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
    if (hpal) DeleteObject(hpal);
    return m.wParam;                            /* Windows takes back the memory of a program that ends */
}
