/* panel.c - the tools on the left; colours, options and layers on the right
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "paint.h"
#include <commdlg.h>
#include "pictor.h"

int left_w = 56, right_w = 136, below_h = 18;
static HBITMAP faces; static u8 FAR *pbuf;                      /* 128 x 80 points for what is not a plain colour */
static HFONT font;
#define GREY RGB(192, 192, 192)
#define DARK RGB(128, 128, 128)
#define WHITE RGB(255, 255, 255)

/* ---- small things ---- */
static void box(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r; SetRect(&r, x, y, x + w, y + h); SetBkColor(dc, c); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL); }
static void edge(HDC dc, int x, int y, int w, int h, u8 in)     /* a frame that stands out, or goes in */
{
    COLORREF a = in ? DARK : WHITE, b = in ? WHITE : DARK;
    box(dc, x, y, w - 1, 1, a); box(dc, x, y, 1, h - 1, a); box(dc, x, y + h - 1, w, 1, b); box(dc, x + w - 1, y, 1, h, b);
}
static void words(HDC dc, int x, int y, int w, int h, const char *s, COLORREF c, COLORREF back)
{
    RECT r; SetRect(&r, x, y, x + w, y + h); SetTextColor(dc, c); SetBkColor(dc, back); ExtTextOut(dc, x + 2, y + (h - 13) / 2, ETO_OPAQUE | ETO_CLIPPED, &r, s, lstrlen(s), NULL);
}
static void face(HDC dc, int x, int y, u8 i)
{
    HDC m = CreateCompatibleDC(dc); HBITMAP old = SelectObject(m, faces); BitBlt(dc, x, y, 20, 20, m, i * 20, 0, SRCCOPY); SelectObject(m, old); DeleteDC(m);
}
static void button(HDC dc, int x, int y, int w, u8 i, u8 in) { box(dc, x, y, w, 24, GREY); edge(dc, x, y, w, 24, in); face(dc, x + (w - 20) / 2 + in, y + 2 + in, i); }

static void points(HDC dc, int x, int y, int w, int h)          /* pbuf: the last row first */
{
    bi.h.biWidth = (w + 3) & ~3; bi.h.biHeight = h; bi.h.biSizeImage = 0;
    SetDIBitsToDevice(dc, x, y, w, h, 0, 0, 0, h, pbuf, (BITMAPINFO *)&bi, palettes ? DIB_PAL_COLORS : DIB_RGB_COLORS);
}
static void swatch(HDC dc, int x, int y, int w, int h, const u8 *c)
{
    int i; for (i = 0; i < w; i++) memcpy(line + i * 3, c, 3);
    for (i = 0; i < h; i++) dither_row(line, pbuf + (h - 1 - i) * ((w + 3) & ~3), w, x, y + i); points(dc, x, y, w, h);
}

/* ---- colours: hue 0 to 1535, the rest 0 to 255 ---- */
static u16 hue; static u8 sat, val = 0;
static void pure(u16 h, u8 *c)
{
    u8 f = (u8)h, k = h >> 8; static const u8 hi[6] = { 0, 1, 1, 2, 2, 0 }, mid[6] = { 1, 0, 2, 1, 0, 2 };
    c[0] = c[1] = c[2] = 0; c[hi[k]] = 255; c[mid[k]] = k & 1 ? 255 - f : f;
}
static void mix(u16 h, u8 s, u8 v, u8 *c) { u8 i; pure(h, c); for (i = 0; i < 3; i++) c[i] = mul[(u16)v << 8 | (u8)(255 - mul[(u16)s << 8 | (u8)(255 - c[i])])]; }
static void unmix(const u8 *c)                  /* fg to hue, sat, val; what a grey does not say stays */
{
    u8 hi = MAX(c[0], MAX(c[1], c[2])), lo = MIN(c[0], MIN(c[1], c[2])), d = hi - lo; i16 h;
    val = hi; if (!hi) return; sat = (u8)(d * 255u / hi); if (!d) return;
    if (hi == c[0]) h = (i16)(((i32)c[1] - c[2]) * 256 / d); else if (hi == c[1]) h = 512 + (i16)(((i32)c[2] - c[0]) * 256 / d); else h = 1024 + (i16)(((i32)c[0] - c[1]) * 256 / d);
    if (h < 0) h += 1536; hue = h > 1535 ? 1535 : h;
}

/* ---- the panel, from above: the square of colours, the hues, the two colours, some more; options; layers ---- */
#define SQ_X 5
#define SQ_Y 5
#define SQ_W 126
#define SQ_H 64
#define HUE_Y 72
#define TWO_Y 86
#define MORE_Y 108
#define OPT_Y 132
#define ROW 17
#define LAY_Y 222
static const u8 more[28][3] = {
    { 0, 0, 0 }, { 85, 85, 85 }, { 128, 0, 0 }, { 128, 64, 0 }, { 128, 128, 0 }, { 0, 100, 0 }, { 0, 128, 128 }, { 0, 0, 128 }, { 75, 0, 130 }, { 128, 0, 128 }, { 90, 50, 20 }, { 170, 110, 60 }, { 70, 90, 110 }, { 40, 60, 40 },
    { 255, 255, 255 }, { 170, 170, 170 }, { 255, 0, 0 }, { 255, 140, 0 }, { 255, 255, 0 }, { 0, 220, 0 }, { 0, 255, 255 }, { 0, 80, 255 }, { 150, 90, 255 }, { 255, 0, 255 }, { 240, 200, 160 }, { 255, 182, 193 }, { 160, 200, 240 }, { 170, 220, 140 } };

static void draw_colour(HDC dc, u8 all)
{
    int x, y; u8 c[3], i; char b[16];
    if (all) {
        for (y = 0; y < SQ_H; y++) {            /* paler to the left, darker down */
            u8 v = (u8)(255 - y * 255 / (SQ_H - 1)); u8 *o = line; pure(hue, c);
            for (x = 0; x < SQ_W; x++) { u8 s = (u8)(x * 255 / (SQ_W - 1)); for (i = 0; i < 3; i++) *o++ = mul[(u16)v << 8 | (u8)(255 - mul[(u16)s << 8 | (u8)(255 - c[i])])]; }
            dither_row(line, pbuf + (SQ_H - 1 - y) * 128, SQ_W, SQ_X, SQ_Y + y);
        }
        points(dc, SQ_X, SQ_Y, SQ_W, SQ_H); edge(dc, SQ_X - 1, SQ_Y - 1, SQ_W + 2, SQ_H + 2, 1);
        for (x = 0; x < SQ_W; x++) pure((u16)((u32)x * 1535 / (SQ_W - 1)), line + x * 3);
        for (y = 0; y < 10; y++) dither_row(line, pbuf + (9 - y) * 128, SQ_W, SQ_X, HUE_Y + y);
        points(dc, SQ_X, HUE_Y, SQ_W, 10); edge(dc, SQ_X - 1, HUE_Y - 1, SQ_W + 2, 12, 1);
        for (i = 0; i < 28; i++) swatch(dc, SQ_X + i % 14 * 9, MORE_Y + i / 14 * 10, 8, 9, more[i]);
        x = SQ_X + (int)((u32)hue * (SQ_W - 1) / 1535); PatBlt(dc, x, HUE_Y, 1, 10, DSTINVERT);
        x = SQ_X + sat / 2; y = SQ_Y + (255 - val) / 4; if (y > SQ_Y + SQ_H - 3) y = SQ_Y + SQ_H - 3; if (x > SQ_X + SQ_W - 3) x = SQ_X + SQ_W - 3; PatBlt(dc, x, y, 3, 1, DSTINVERT); PatBlt(dc, x + 1, y, 1, 3, DSTINVERT);
    }
    swatch(dc, SQ_X, TWO_Y, 34, 18, fg); edge(dc, SQ_X - 1, TWO_Y - 1, 36, 20, 1); swatch(dc, SQ_X + 40, TWO_Y, 34, 18, bg); edge(dc, SQ_X + 39, TWO_Y - 1, 36, 20, 1);
    wsprintf(b, "%02X%02X%02X", fg[0], fg[1], fg[2]); words(dc, SQ_X + 78, TWO_Y, 50, 18, b, 0, GREY);
}

/* ---- options: which a tool has ---- */
enum { O_SIZE, O_HARD, O_OP, O_TOL, O_FILLED, O_ROUND, O_NONE, O_MIRROR, OPTIONS };
#define B(o) (1 << (o))
static const u8 has[TOOLS] = { B(O_SIZE) | B(O_HARD) | B(O_OP) | B(O_MIRROR), B(O_SIZE) | B(O_OP) | B(O_MIRROR), B(O_SIZE) | B(O_HARD) | B(O_OP) | B(O_MIRROR), B(O_SIZE) | B(O_HARD) | B(O_OP) | B(O_MIRROR), B(O_OP) | B(O_TOL), B(O_OP) | B(O_ROUND) | B(O_NONE),
    B(O_SIZE) | B(O_HARD) | B(O_OP), B(O_SIZE) | B(O_OP) | B(O_FILLED), B(O_SIZE) | B(O_OP) | B(O_FILLED), B(O_OP), 0, 0, 0, 0, B(O_TOL), 0, 0, 0 };
static u8 *value(u8 o) { switch (o) { case O_SIZE: return &set[tool].size; case O_HARD: return &set[tool].hard; case O_OP: return &set[tool].op; default: return &tolerance; } }
static u8 lowest(u8 o) { return o == O_SIZE || o == O_OP; }
static u8 highest(u8 o) { return o == O_SIZE ? MAX_SIZE : o == O_TOL ? 200 : 255; }
#define BAR_X 58
#define BAR_W 48
static void slider(HDC dc, int y, const char *name, u16 v, u16 lo, u16 hi, u8 percent)
{
    char b[8]; int x = (int)((u32)(v - lo) * (BAR_W - 8) / (hi - lo));
    words(dc, 3, y, BAR_X - 4, ROW, name, 0, GREY); box(dc, BAR_X - 1, y, BAR_W + 2, ROW, GREY); edge(dc, BAR_X, y + 6, BAR_W, 4, 1); box(dc, BAR_X + x, y + 2, 8, 12, GREY); edge(dc, BAR_X + x, y + 2, 8, 12, 0);
    wsprintf(b, "%u", percent ? (u16)((v * 100ul + 127) / 255) : v); words(dc, BAR_X + BAR_W + 2, y, 26, ROW, b, 0, GREY);
}
static void draw_options(HDC dc)
{
    int y = OPT_Y; u8 o, on;
    for (o = 0; o < OPTIONS; o++) if (has[tool] & B(o)) {
        if (o <= O_TOL) slider(dc, y, text(T_SIZE + o), *value(o), lowest(o), highest(o), o == O_HARD || o == O_OP);
        else {
            on = o == O_FILLED ? filled : o == O_ROUND ? round_ : o == O_NONE ? to_none : mirror;
            box(dc, 0, y, right_w, ROW, GREY); box(dc, 6, y + 3, 11, 11, WHITE); edge(dc, 5, y + 2, 13, 13, 1);
            if (on) box(dc, 8, y + 5, 7, 7, 0);
            words(dc, 20, y, right_w - 24, ROW, text(o == O_MIRROR ? T_MIRROR + mirror : T_SIZE + o), 0, GREY);
        }
        y += ROW;
    }
    box(dc, 0, y, right_w, LAY_Y - 3 - y, GREY);
}

/* ---- layers ---- */
static int side_h; static u8 top_;              /* the highest that is shown, counted from above */
static int rows_(void) { int n = (side_h - LAY_Y - 2 * ROW - 2 - 30) / ROW; return n < 1 ? 1 : n; }
#define LIST_Y (LAY_Y + 2 * ROW + 2)
static void draw_layers(HDC dc)
{
    int y, n = rows_(), i; Props *p = doc.p + CUR_SLOT; u8 at; char *s;
    box(dc, 0, LAY_Y - 3, right_w, 1, DARK); box(dc, 0, LAY_Y - 2, right_w, 1, WHITE); box(dc, 0, LAY_Y - 1, right_w, 1, GREY);
    slider(dc, LAY_Y, text(T_LAYERS), p->op, 0, 255, 1);
    s = text(T_MODE + p->mode); box(dc, 0, LAY_Y + ROW, right_w, ROW + 2, GREY); words(dc, 6, LAY_Y + ROW + 1, right_w - 12, ROW - 2, s, 0, GREY); edge(dc, 5, LAY_Y + ROW, right_w - 10, ROW, 0);
    at = doc.n - 1 - doc.cur; if (at < top_) top_ = at; if (at >= top_ + n) top_ = (u8)(at - n + 1); if (top_ + n > doc.n) top_ = doc.n > n ? (u8)(doc.n - n) : 0;
    edge(dc, 4, LIST_Y - 1, right_w - 8, n * ROW + 2, 1);
    for (i = 0, y = LIST_Y; i < n; i++, y += ROW) {
        if (i + top_ >= doc.n) { box(dc, 5, y, right_w - 10, ROW, WHITE); continue; }
        at = doc.n - 1 - (u8)(i + top_); p = doc.p + doc.order[at];
        box(dc, 5, y, 18, ROW, WHITE);
        if (p->vis) { HBRUSH b = SelectObject(dc, GetStockObject(WHITE_BRUSH)); HPEN q = SelectObject(dc, GetStockObject(BLACK_PEN)); Ellipse(dc, 7, y + 4, 21, y + 13); SelectObject(dc, q); SelectObject(dc, b); box(dc, 12, y + 6, 4, 5, RGB(0, 0, 128)); }
        words(dc, 23, y, right_w - 28, ROW, p->name, at == doc.cur ? WHITE : 0, at == doc.cur ? RGB(0, 0, 128) : WHITE);
    }
    y = side_h - 27; box(dc, 0, LIST_Y + n * ROW + 1, right_w, side_h - LIST_Y - n * ROW - 1, GREY);
    for (i = 0; i < 6; i++) button(dc, 5 + i * 21, y, 21, TOOLS + (u8)i, 0);
}

/* ---- drawing them again ---- */
static void with(HWND w, void (*f)(HDC)) { HDC dc = GetDC(w); HPALETTE o = colours_on(dc); HFONT t = SelectObject(dc, font); f(dc); SelectObject(dc, t); colours_off(dc, o); ReleaseDC(w, dc); }
static void colour1(HDC dc) { draw_colour(dc, 1); }
static void colour0(HDC dc) { draw_colour(dc, 0); }
void panel_colour(void) { if (!fg[0] && !fg[1] && !fg[2]) val = 0; else unmix(fg); if (right_w) with(side, colour1); }
void panel_options(void) { if (right_w) with(side, draw_options); }
void panel_layers(void) { if (right_w) with(side, draw_layers); }
static void draw_tools(HDC dc) { u8 i; for (i = 0; i < TOOLS; i++) button(dc, 3 + (i & 1) * 25, 4 + (i >> 1) * 25, 24, i, i == tool); }
void panel_tools(void) { if (left_w) with(tools, draw_tools); }

/* ---- the mouse on them ---- */
static u8 held_; static char holding;           /* what is being dragged: 1 square, 2 hue, 10 and more: an option, 50: of a layer */
static u8 slide(int x, u8 lo, u8 hi) { x = MAX(0, MIN(x - BAR_X - 4, BAR_W - 8)); return (u8)(lo + (u16)((u32)x * (hi - lo) + (BAR_W - 8) / 2) / (BAR_W - 8)); }
static void drag(int x, int y)
{
    u8 v;
    if (holding == 1) { x = MAX(0, MIN(x - SQ_X, SQ_W - 1)); y = MAX(0, MIN(y - SQ_Y, SQ_H - 1)); sat = (u8)(x * 255 / (SQ_W - 1)); val = (u8)(255 - y * 255 / (SQ_H - 1)); mix(hue, sat, val, fg); with(side, colour0); }
    else if (holding == 2) { x = MAX(0, MIN(x - SQ_X, SQ_W - 1)); hue = (u16)((u32)x * 1535 / (SQ_W - 1)); if (!sat) sat = 255; if (!val) val = 255; mix(hue, sat, val, fg); with(side, colour0); }
    else if (holding == 50) { v = slide(x, 0, 255); if (v != doc.p[CUR_SLOT].op) { doc.p[CUR_SLOT].op = v; panel_layers(); } }
    else if (holding >= 10) { v = slide(x, lowest(holding - 10), highest(holding - 10)); if (v != *value(holding - 10)) { *value(holding - 10) = v; panel_options(); } }
}
static void side_down(int x, int y, u8 twice)
{
    int i, n; u8 o;
    if (y < HUE_Y - 2) holding = 1; else if (y < TWO_Y - 3) holding = 2;
    else if (y < MORE_Y - 2) {
        if (x < SQ_X + 38 && twice) {           /* any colour, by numbers */
            static COLORREF own[16]; CHOOSECOLOR c; memset(&c, 0, sizeof c); c.lStructSize = sizeof c; c.hwndOwner = frame; c.rgbResult = RGB(fg[0], fg[1], fg[2]); c.lpCustColors = own; c.Flags = CC_RGBINIT | CC_FULLOPEN;
            if (ChooseColor(&c)) { fg[0] = GetRValue(c.rgbResult); fg[1] = GetGValue(c.rgbResult); fg[2] = GetBValue(c.rgbResult); panel_colour(); }
        } else if (x >= SQ_X + 38 && x < SQ_X + 76) command(K_SWAP);
        return;
    } else if (y < OPT_Y - 3) { i = MIN(13, MAX(0, x - SQ_X) / 9) + (y >= MORE_Y + 10 ? 14 : 0); memcpy(fg, more[i], 3); panel_colour(); return; }
    else if (y < LAY_Y - 3) {
        n = (y - OPT_Y) / ROW; for (o = 0; o < OPTIONS; o++) if (has[tool] & B(o) && n-- == 0) break;
        if (o == OPTIONS) return;
        if (o <= O_TOL) holding = 10 + o;
        else { if (o == O_FILLED) filled ^= 1; else if (o == O_ROUND) round_ ^= 1; else if (o == O_NONE) to_none ^= 1; else mirror = (mirror + 1) & 3; panel_options(); return; }
    } else if (y < LAY_Y + ROW) { holding = 50; step_begin(); }
    else if (y < LIST_Y) { step_begin(); doc.p[CUR_SLOT].mode = (doc.p[CUR_SLOT].mode + 1) % MODES; step_end(); modified = 1; show_all(); return; }
    else if (y >= side_h - 27) { i = (x - 5) / 21; if (x >= 5 && i < 6) command((u16)(L_NEW + i)); return; }
    else {
        i = (y - LIST_Y) / ROW + top_; if (i >= doc.n || i >= top_ + rows_()) return;
        o = doc.n - 1 - (u8)i;
        if (x < 23) { step_begin(); doc.p[doc.order[o]].vis ^= 1; step_end(); modified = 1; show_all(); return; }
        doc.cur = o; panel_layers(); if (twice) command(L_NAME); return;
    }
    SetCapture(side); held_ = 1; drag(x, y);
}
static void side_up(void)
{
    char h = holding; if (!held_) return;
    held_ = 0; holding = 0; ReleaseCapture();
    if (h < 3) panel_colour(); else if (h == 50) { step_end(); modified = 1; show_all(); }
}

LRESULT FAR PASCAL __export sideproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; HPALETTE o; HFONT t;
    switch (m) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT:
        BeginPaint(w, &ps); o = colours_on(ps.hdc); t = SelectObject(ps.hdc, font); box(ps.hdc, 0, 0, right_w, LAY_Y - 3, GREY); box(ps.hdc, 0, LAY_Y, 5, side_h, GREY); box(ps.hdc, right_w - 5, LAY_Y, 5, side_h, GREY);
        draw_colour(ps.hdc, 1); draw_options(ps.hdc); draw_layers(ps.hdc); SelectObject(ps.hdc, t); colours_off(ps.hdc, o); EndPaint(w, &ps); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetFocus(frame); side_down((int)LOWORD(l), (int)HIWORD(l), m == WM_LBUTTONDBLCLK); return 0;
    case WM_MOUSEMOVE: if (held_) drag((int)LOWORD(l), (int)HIWORD(l)); return 0;
    case WM_LBUTTONUP: side_up(); return 0;
    }
    return DefWindowProc(w, m, p, l);
}
LRESULT FAR PASCAL __export toolproc(HWND w, UINT m, WPARAM p, LPARAM l)
{
    PAINTSTRUCT ps; RECT r; int i, x = (int)LOWORD(l), y = (int)HIWORD(l);
    switch (m) {
    case WM_ERASEBKGND: GetClientRect(w, &r); box((HDC)p, 0, 0, r.right, r.bottom, GREY); return 1;
    case WM_PAINT: BeginPaint(w, &ps); draw_tools(ps.hdc); EndPaint(w, &ps); return 0;
    case WM_LBUTTONDOWN: case WM_MOUSEMOVE:
        i = x >= 3 && y >= 4 && x < 53 ? (y - 4) / 25 * 2 + (x - 3) / 25 : TOOLS;
        if (i < TOOLS) { if (m == WM_LBUTTONDOWN) { SetFocus(frame); choose_tool((u8)i); } else say(text(T_TOOL + i)); }
        return 0;
    }
    return DefWindowProc(w, m, p, l);
}

int panel_init(HINSTANCE before)
{
    WNDCLASS c;
    if (!before) {
        memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpfnWndProc = sideproc; c.lpszClassName = "PictorSide"; if (!RegisterClass(&c)) return 0;
        c.lpfnWndProc = toolproc; c.lpszClassName = "PictorTools"; if (!RegisterClass(&c)) return 0;
    }
    faces = LoadBitmap(inst, MAKEINTRESOURCE(1)); font = GetStockObject(ANSI_VAR_FONT); return (pbuf = (u8 FAR *)mem_get(128 * 80)) != NULL && faces;
}
void panel_place(int w, int h)
{
    int y = h - below_h; side_h = y; if (left_w) MoveWindow(canvas, left_w, 0, MAX(0, w - left_w - right_w), y, TRUE);          /* first it makes room */
    MoveWindow(tools, 0, 0, left_w, y, TRUE); MoveWindow(side, w - right_w, 0, right_w, y, TRUE); MoveWindow(status, 0, y, w, below_h, TRUE); MoveWindow(canvas, left_w, 0, MAX(0, w - left_w - right_w), y, TRUE);
}
