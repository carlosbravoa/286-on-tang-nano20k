/* print.c - paper, and how it will be.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "folio.h"
#include "file.h"
#include <commdlg.h>

/* ---- pieces of a page on any device ---- */
static HDC dc_; static int dx_, dy_; static u16 mul_x, mul_y, per; static u8 exact;     /* twips * mul / per; exact: letters where they are on paper, else words */
static HFONT hf; static Look hl; static u8 hset;
#define TX(t) ((int)((long)(t) * mul_x / per) + dx_)
#define TY(t) ((int)((long)(t) * mul_y / per) + dy_)
static void out(const u8 FAR *s, u16 n, Look l, const i16 *x, i16 y)
{
    static int d[MAXLINE + 4]; u16 i, k; LOGFONT f; Look key = l; COLOUR(key) = 0; if (!hset || key != hl) {
        HFONT o = hf; memset(&f, 0, sizeof f); f.lfHeight = -MAX(1, (int)((long)small_size(l) * 10 * mul_y / per)); f.lfWeight = FLAGS(l) & BOLD ? 700 : 400; f.lfItalic = (FLAGS(l) & ITALIC) != 0; f.lfUnderline = (FLAGS(l) & UNDER) != 0; f.lfStrikeOut = (FLAGS(l) & STRIKE) != 0; strcpy(f.lfFaceName, fonts[FONT(l)]); f.lfCharSet = !strcmp(f.lfFaceName, "Symbol") || !strcmp(f.lfFaceName, "Wingdings") ? SYMBOL_CHARSET : ANSI_CHARSET; f.lfOutPrecision = OUT_TT_PRECIS;
        hf = CreateFontIndirect(&f); SelectObject(dc_, hf); if (o) DeleteObject(o); hl = key; hset = 1; }
    SetTextColor(dc_, COLOUR(l) ? colours[COLOUR(l)] : RGB(0, 0, 0)); y = TY(y - RAISE(l));
    if (exact) { for (i = 0; i < n; i++) d[i] = TX(x[i + 1]) - TX(x[i]); ExtTextOut(dc_, TX(x[0]), y, 0, NULL, (LPCSTR)s, n, d); return; }
    for (i = 0; i < n; i = k) { for (k = i; k < n && s[k] == 32; k++) ; if (k == n) return; i = k; while (k < n && s[k] != 32) k++; ExtTextOut(dc_, TX(x[i]), y, 0, NULL, (LPCSTR)(s + i), k - i, NULL); }
}
static void begin(HDC dc) { dc_ = dc; hset = 0; hf = NULL; SetTextAlign(dc, TA_BASELINE | TA_LEFT); SetBkMode(dc, TRANSPARENT); }
static void end(void) { SelectObject(dc_, GetStockObject(SYSTEM_FONT)); if (hf) DeleteObject(hf); hf = NULL; hset = 0; }

/* ---- printing ---- */
static u8 stop; static HWND abort_box;
BOOL FAR PASCAL __export abort_proc(HDC dc, int code) { MSG m; (void)dc; (void)code; while (!stop && PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) if (!abort_box || !IsDialogMessage(abort_box, &m)) { TranslateMessage(&m); DispatchMessage(&m); } return !stop; }
BOOL FAR PASCAL __export dlg_abort(HWND d, UINT m, WPARAM w, LPARAM l) { (void)l; (void)w; if (m == WM_INITDIALOG) { centre(d); return TRUE; } if (m == WM_COMMAND) { stop = 1; return TRUE; } return FALSE; }
void print_document(void)
{
    PRINTDLG p; DOCINFO d; FARPROC a, b; u16 n, from, to, c, k; char s[44]; POINT o; memset(&p, 0, sizeof p); p.lStructSize = sizeof p; p.hwndOwner = frame; p.Flags = PD_RETURNDC | PD_NOSELECTION | PD_USEDEVMODECOPIES; busy(); while (page_some(50)) ; p.nMinPage = 1; p.nMaxPage = npages; p.nFromPage = 1; p.nToPage = npages; p.nCopies = 1;
    if (!PrintDlg(&p)) { if (CommDlgExtendedError()) MessageBox(frame, text(T_NOPRINTER), "Folio", MB_OK | MB_ICONEXCLAMATION); return; } from = p.Flags & PD_PAGENUMS ? MAX(1, p.nFromPage) : 1; to = p.Flags & PD_PAGENUMS ? MIN(npages, p.nToPage) : npages;
    stop = 0; printing = 1; a = MakeProcInstance((FARPROC)abort_proc, inst); b = MakeProcInstance((FARPROC)dlg_abort, inst); EnableWindow(frame, FALSE); abort_box = CreateDialog(inst, MAKEINTRESOURCE(lang + D_ABORT), frame, (DLGPROC)b); SetAbortProc(p.hDC, (ABORTPROC)a); stamp('f', s); d.cbSize = sizeof d; d.lpszDocName = s; d.lpszOutput = NULL;
    mul_x = GetDeviceCaps(p.hDC, LOGPIXELSX); mul_y = GetDeviceCaps(p.hDC, LOGPIXELSY); per = 1440; exact = 1; o.x = o.y = 0; Escape(p.hDC, GETPRINTINGOFFSET, 0, NULL, &o); dx_ = -o.x; dy_ = -o.y; k = 0;
    if (StartDoc(p.hDC, &d) > 0) {
        for (c = 0; c < MAX(1, p.nCopies) && !stop; c++) for (n = from; n <= to && !stop; n++) { wsprintf(s, text(T_PRINTING), n, to); SetDlgItemText(abort_box, I_1, s); UpdateWindow(abort_box); if (StartPage(p.hDC) <= 0) { k = 1; goto over; } begin(p.hDC); page_out(n - 1, out); end(); if (EndPage(p.hDC) < 0) { k = 1; goto over; } }
over:   if (stop) AbortDoc(p.hDC); else if (!k) EndDoc(p.hDC); } else k = 1;
    EnableWindow(frame, TRUE); DestroyWindow(abort_box); abort_box = NULL; FreeProcInstance(a); FreeProcInstance(b); DeleteDC(p.hDC); printing = 0; if (p.hDevMode) GlobalFree(p.hDevMode); if (p.hDevNames) GlobalFree(p.hDevNames); if (k && !stop) MessageBox(frame, text(T_NOPRINTER), "Folio", MB_OK | MB_ICONEXCLAMATION);
}

/* ---- the preview: one page, or two if there is room ---- */
static HWND pre; static u16 pre_n; static u8 near_, two;
u8 previewing(void) { return pre != NULL; }
void preview_close(void) { HWND w = pre; pre = NULL; if (w) DestroyWindow(w); arrange(); UpdateWindow(frame); SetFocus(paper); }
static void put_page(HDC dc, RECT *r, u16 n)
{
    HBRUSH b = GetStockObject(WHITE_BRUSH); RECT q = *r; OffsetRect(&q, 4, 4); FillRect(dc, &q, GetStockObject(DKGRAY_BRUSH)); FillRect(dc, r, b); FrameRect(dc, r, GetStockObject(BLACK_BRUSH)); if (n >= npages) return; mul_x = r->right - r->left; mul_y = mul_x; per = page.w; exact = 0; dx_ = r->left; dy_ = r->top; begin(dc); IntersectClipRect(dc, r->left, r->top, r->right, r->bottom); page_out(n, out); end(); SelectClipRgn(dc, NULL);
}
long FAR PASCAL __export preview_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    PAINTSTRUCT ps; HDC dc; RECT c, r; int h, v; i32 to; static int off; char s[60]; HCURSOR o;
    switch (m) {
    case WM_PAINT: dc = BeginPaint(w, &ps); GetClientRect(w, &c); FillRect(dc, &c, GetStockObject(GRAY_BRUSH)); o = SetCursor(LoadCursor(NULL, IDC_WAIT));
        if (near_) { v = c.right - 40; if (v > 900) v = 900; SetRect(&r, (c.right - v) / 2, 12 - off, (c.right + v) / 2, 12 - off + (int)(UMUL(page.h, v) / page.w)); put_page(dc, &r, pre_n); }
        else { h = c.bottom - 24; v = (int)(UMUL(page.w, h) / page.h); two = c.right >= 2 * v + 60; if (v > c.right - 40) { v = c.right - 40; h = (int)(UMUL(page.h, v) / page.w); } if (two) { h = (c.right - 2 * v) / 3; SetRect(&r, h, 10, h + v, c.bottom - 14); put_page(dc, &r, pre_n); if (pre_n + 1 < npages) { OffsetRect(&r, v + h, 0); put_page(dc, &r, pre_n + 1); } } else { SetRect(&r, (c.right - v) / 2, 10, (c.right + v) / 2, 10 + h); put_page(dc, &r, pre_n); } }
        SetCursor(o); EndPaint(w, &ps); wsprintf(s, text(T_PRINTING), pre_n + 1, npages); say(s); return 0;
    case WM_ERASEBKGND: return 1; case WM_LBUTTONDOWN: near_ ^= 1; off = 0; InvalidateRect(w, NULL, FALSE); return 0; case WM_RBUTTONDOWN: preview_close(); return 0; case WM_CHAR: if (a == 27) preview_close(); else if (a == 13 || a == 32) goto forward; return 0;
    case WM_KEYDOWN: to = pre_n; GetClientRect(w, &c); v = c.right - 40; if (v > 900) v = 900; h = (int)(UMUL(page.h, v) / page.w) + 24 - c.bottom;
        switch (a) { case VK_DOWN: if (near_ && off < h) { off = MIN(h, off + 40); InvalidateRect(w, NULL, FALSE); } return 0; case VK_UP: if (near_ && off) { off = MAX(0, off - 40); InvalidateRect(w, NULL, FALSE); } return 0;
        case VK_NEXT: case VK_RIGHT: if (a == VK_NEXT && near_ && off < h) { off = MIN(h, off + c.bottom - 40); InvalidateRect(w, NULL, FALSE); return 0; } goto forward; case VK_PRIOR: case VK_LEFT: if (a == VK_PRIOR && near_ && off) { off = MAX(0, off - c.bottom + 40); InvalidateRect(w, NULL, FALSE); return 0; } to -= two && !near_ ? 2 : 1; break; case VK_HOME: to = 0; break; case VK_END: to = npages - 1; break; default: return 0; }
        goto go;
forward: to = pre_n + (two && !near_ ? 2 : 1); if (to >= npages) return 0;
go:     if (to < 0) to = 0; off = 0; if ((u16)to != pre_n) { pre_n = (u16)to; InvalidateRect(w, NULL, FALSE); } return 0;
    }
    return DefWindowProc(w, m, a, b);
}
void preview(void)
{
    static u8 known; WNDCLASS c; RECT r; if (pre) return; busy(); while (page_some(50)) ; if (!known) { memset(&c, 0, sizeof c); c.lpfnWndProc = preview_proc; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_CROSS); c.lpszClassName = "FolioPreview"; RegisterClass(&c); known = 1; }
    pre_n = line_page(); near_ = 0; ShowWindow(paper, SW_HIDE); ShowWindow(bar, SW_HIDE); ShowWindow(ruler, SW_HIDE); GetClientRect(frame, &r); pre = CreateWindow("FolioPreview", "", WS_CHILD | WS_VISIBLE, 0, 0, r.right, r.bottom - STATUS_H, frame, NULL, inst, NULL); BringWindowToTop(pre); SetFocus(pre);
}
