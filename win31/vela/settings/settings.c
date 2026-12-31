/* settings.c - VELASET.EXE: background, colours, language and the taskbar in one window
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   VELASET [page]: b background, c colours, g general.  Wallpaper, pattern and colours are kept where Control Panel keeps them
   (WIN.INI, and CONTROL.INI for the schemes), so that both show the same. */
#include "../common.h"
#include "../boot.h"
#include "../velahook.h"
#include <commdlg.h>
#include <direct.h>
#include <dos.h>
#include <stdlib.h>
#include "res.h"
#define PAGES 3
#define NCOLOR 21

static char ini[] = "VELA.INI", control[] = "CONTROL.INI", desktop[] = "Desktop", schemes[] = "color schemes";
static HWND dlg; static int page, early, ncolor = NCOLOR, filling; static HBRUSH grey;
static int new_back, new_colors, new_docs;      /* there is something to apply */

static int say(char *what, int kind) { return MessageBox(dlg, what, "Vela", kind); }
static void cannot(int id, char *what) { static char msg[200]; wsprintf(msg, text(id), (LPSTR)what); say(msg, MB_OK | MB_ICONEXCLAMATION); }
static HWND item(int id) { return GetDlgItem(dlg, id); }
static LONG tell(int id, UINT msg, WPARAM a, LPARAM b) { return SendDlgItemMessage(dlg, id, msg, a, b); }
static void area(int id, RECT *r) { GetWindowRect(item(id), r); ScreenToClient(dlg, (POINT *)&r->left); ScreenToClient(dlg, (POINT *)&r->right); }
static void again(int id) { RECT r; area(id, &r); InvalidateRect(dlg, &r, FALSE); }
static void can_apply(void) { EnableWindow(item(ID_APPLY), TRUE); }
static void box(HDC dc, int x, int y, int w, int h, COLORREF c) { RECT r; if (w <= 0 || h <= 0) return; SetRect(&r, x, y, x + w, y + h); SetBkColor(dc, c); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); }

/* ---- the background ---- */
static char wall[80], none[24]; static u8 bits[8]; static int has_bits, tiled;
static HBITMAP small_wall; static int small_x, small_y, small_w, small_h;       /* the wallpaper as it is on the little screen */

static int is_none(char *s) { return !s[0] || s[0] == '(' ; }
static void get_bits(char *s) { int i; char *p = s; has_bits = 0; for (i = 0; i < 8; i++) { while (*p == ' ') p++; if (*p < '0' || *p > '9') return; bits[i] = (u8)atoi(p); while (*p >= '0' && *p <= '9') p++; } has_bits = 1; }

/* The file is read line by line, and only the points that are seen: a whole one can have some 100 KB. */
static void make_small(int w, int h)            /* the little screen has w x h points */
{
    static BITMAPFILEHEADER f; static struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } i; static u8 line[4100]; OFSTRUCT o; HFILE d; HDC dc, sc; HBITMAP was; int cx = GetSystemMetrics(SM_CXSCREEN), cy = GetSystemMetrics(SM_CYSCREEN), y, x, n, x0, y0, last = -1; long size;
    if (small_wall) { DeleteObject(small_wall); small_wall = 0; }
    if (is_none(wall)) return;
    if ((d = OpenFile(wall, &o, OF_READ)) == HFILE_ERROR) return;
    if (_lread(d, &f, sizeof f) != sizeof f || f.bfType != 0x4D42 || _lread(d, &i.h, sizeof i.h) != sizeof i.h || i.h.biSize != sizeof i.h || i.h.biCompression || i.h.biBitCount > 8 && i.h.biBitCount != 24 || i.h.biWidth < 1 || i.h.biHeight < 1 || i.h.biHeight > 4000 || (size = (i.h.biWidth * i.h.biBitCount + 31) / 32 * 4) > sizeof line) { _lclose(d); return; }
    n = i.h.biBitCount > 8 ? 0 : i.h.biClrUsed && i.h.biClrUsed <= 256 ? (int)i.h.biClrUsed : 1 << i.h.biBitCount; memset(i.c, 0, sizeof i.c); if (n) _lread(d, i.c, n * sizeof(RGBQUAD));
    x0 = tiled ? 0 : (cx - (int)i.h.biWidth) / 2; y0 = tiled ? 0 : (cy - (int)i.h.biHeight) / 2;
    small_x = x0 > 0 ? (int)((long)x0 * w / cx) : 0; small_y = y0 > 0 ? (int)((long)y0 * h / cy) : 0; small_w = w - 2 * small_x; small_h = h - 2 * small_y; if (small_w < 1) small_w = 1; if (small_h < 1) small_h = 1;
    sc = GetDC(dlg); dc = CreateCompatibleDC(sc); small_wall = CreateCompatibleBitmap(sc, small_w, small_h); ReleaseDC(dlg, sc); if (!small_wall) { DeleteDC(dc); _lclose(d); return; }
    was = SelectObject(dc, small_wall); size = (size + 3) & ~3L;
    for (y = 0; y < small_h; y++) {
        int from = (int)(((long)(y + small_y) * cy / h - y0) % i.h.biHeight); if (from < 0) from = 0;
        if (from != last) { _llseek(d, f.bfOffBits + (i.h.biHeight - 1 - from) * size, 0); if (_lread(d, line, (int)size) != (int)size) memset(line, 0, (int)size); last = from; }
        for (x = 0; x < small_w; x++) {
            int at = (int)(((long)(x + small_x) * cx / w - x0) % i.h.biWidth); COLORREF c; RGBQUAD *q; u8 *p; if (at < 0) at = 0;
            if (i.h.biBitCount == 24) { p = line + at * 3; c = RGB(p[2], p[1], p[0]); }
            else { n = i.h.biBitCount == 8 ? line[at] : i.h.biBitCount == 4 ? at & 1 ? line[at / 2] & 15 : line[at / 2] >> 4 : line[at / 8] >> (7 - at % 8) & 1; q = &i.c[n]; c = RGB(q->rgbRed, q->rgbGreen, q->rgbBlue); }
            SetPixel(dc, x, y, c);
        }
    }
    SelectObject(dc, was); DeleteDC(dc); _lclose(d);
}

static void monitor_area(RECT *r) { area(ID_MONITOR, r); r->left += 10; r->right -= 10; r->top += 8; r->bottom -= 22; }
static void look_wall(void) { RECT r; HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT)); monitor_area(&r); make_small(r.right - r.left, r.bottom - r.top); SetCursor(old); again(ID_MONITOR); }
static void paint_monitor(HDC dc)
{
    RECT a, r; HBRUSH b, was; HBITMAP m; HDC from; int i, w; static u16 turned[8]; COLORREF back = GetSysColor(COLOR_BACKGROUND);
    area(ID_MONITOR, &a); monitor_area(&r); w = a.right - a.left;
    box(dc, a.left, a.top, w, r.bottom + 8 - a.top, RGB(192, 192, 192)); draw_box(dc, a.left, a.top, w, r.bottom + 8 - a.top, 0); draw_box(dc, r.left - 2, r.top - 2, r.right - r.left + 4, r.bottom - r.top + 4, 1);
    box(dc, r.right - 6, r.bottom + 4, 5, 2, RGB(0, 255, 0));
    box(dc, a.left + w / 2 - 14, r.bottom + 8, 28, 5, RGB(128, 128, 128)); box(dc, a.left + w / 2 - 30, r.bottom + 13, 60, 7, RGB(192, 192, 192)); draw_box(dc, a.left + w / 2 - 30, r.bottom + 13, 60, 7, 0);
    if (has_bits) {                             /* where a bit is 1 the pattern has the colour of text */
        for (i = 0; i < 8; i++) turned[i] = (u8)~bits[i];
        m = CreateBitmap(8, 8, 1, 1, turned); b = CreatePatternBrush(m); SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT)); SetBkColor(dc, back); UnrealizeObject(b); SetBrushOrg(dc, r.left & 7, r.top & 7);
        was = SelectObject(dc, b); PatBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, PATCOPY); SelectObject(dc, was); DeleteObject(b); DeleteObject(m);
    } else box(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, back);
    if (small_wall) { from = CreateCompatibleDC(dc); m = SelectObject(from, small_wall); BitBlt(dc, r.left + small_x, r.top + small_y, small_w, small_h, from, 0, 0, SRCCOPY); SelectObject(from, m); DeleteDC(from); }
}

static char FAR *keys_of(char *section, char *file, HGLOBAL *mem)       /* the names in a section, one after the other */
{
    char FAR *p; *mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 8000); if (!*mem) return 0;
    p = GlobalLock(*mem); GetPrivateProfileString(section, NULL, "", p, 7990, file); return p;
}
static int find(int id, char *s)                /* an early 3.1 has no LB_FINDSTRINGEXACT and no CB_FINDSTRINGEXACT */
{
    static char v[128]; int combo = id != ID_WALLS, i, n = (int)tell(id, combo ? CB_GETCOUNT : LB_GETCOUNT, 0, 0);
    for (i = 0; i < n; i++) if (tell(id, combo ? CB_GETLBTEXTLEN : LB_GETTEXTLEN, i, 0) < sizeof v) { tell(id, combo ? CB_GETLBTEXT : LB_GETTEXT, i, (LPARAM)(LPSTR)v); if (!lstrcmpi(v, s)) return i; }
    return -1;
}
static void choose_wall(char *s) { int i = find(ID_WALLS, s); if (i < 0) i = (int)tell(ID_WALLS, LB_ADDSTRING, 0, (LPARAM)(LPSTR)s); tell(ID_WALLS, LB_SETCURSEL, i, 0); }
static void back_open(void)
{
    static char s[128], v[64], now[64]; struct find_t f; HGLOBAL mem; char FAR *p, FAR *k; int i;
    strcpy(none, text(S_NONE)); p = keys_of("Patterns", control, &mem);
    GetProfileString(desktop, "Pattern", "", now, sizeof now); get_bits(now);
    tell(ID_PATTERNS, CB_ADDSTRING, 0, (LPARAM)(LPSTR)none); tell(ID_PATTERNS, CB_SETCURSEL, 0, 0);
    if (p) for (k = p; *k; k += lstrlen(k) + 1) {
        GetPrivateProfileString("Patterns", k, "", v, sizeof v, control);
        if (*k == '(') { copy(none, k, sizeof none); continue; }        /* "(None)" in the language of Windows, that Windows itself looks for */
        i = (int)tell(ID_PATTERNS, CB_ADDSTRING, 0, (LPARAM)k); if (has_bits && !strcmp(v, now)) tell(ID_PATTERNS, CB_SETCURSEL, i, 0);
    }
    if (p) { GlobalUnlock(mem); GlobalFree(mem); }
    tell(ID_WALLS, LB_ADDSTRING, 0, (LPARAM)(LPSTR)text(S_NONE)); GetWindowsDirectory(s, 100); if (s[strlen(s) - 1] != '\\') strcat(s, "\\"); strcat(s, "*.BMP"); AnsiToOem(s, s);
    if (!_dos_findfirst(s, _A_NORMAL | _A_RDONLY, &f)) do { OemToAnsi(f.name, f.name); AnsiLower(f.name); tell(ID_WALLS, LB_ADDSTRING, 0, (LPARAM)(LPSTR)f.name); } while (!_dos_findnext(&f));
    GetProfileString(desktop, "Wallpaper", "", wall, sizeof wall); AnsiLower(wall); if (is_none(wall)) strcpy(wall, ""), tell(ID_WALLS, LB_SETCURSEL, 0, 0); else choose_wall(wall);
    tiled = GetProfileInt(desktop, "TileWallpaper", 1) & 1; CheckRadioButton(dlg, ID_CENTER, ID_TILE, tiled ? ID_TILE : ID_CENTER);
}
static BOOL back_apply(void)
{
    static char s[64], k[64]; int i, ok = 1; HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (has_bits) { i = (int)tell(ID_PATTERNS, CB_GETCURSEL, 0, 0); tell(ID_PATTERNS, CB_GETLBTEXT, i, (LPARAM)(LPSTR)k); wsprintf(s, "%d %d %d %d %d %d %d %d", bits[0], bits[1], bits[2], bits[3], bits[4], bits[5], bits[6], bits[7]); } else strcpy(s, none);
    if (!WriteProfileString(desktop, "TileWallpaper", tiled ? "1" : "0")) { SetCursor(old); cannot(S_NO_WRITE, "WIN.INI"); return FALSE; }
    WriteProfileString(desktop, "Pattern", s); SystemParametersInfo(SPI_SETDESKPATTERN, 0, has_bits ? (LPVOID)(LPSTR)s : NULL, 0);
    strcpy(k, wall[0] ? wall : none); WriteProfileString(desktop, "Wallpaper", k);
    if (!SystemParametersInfo(SPI_SETDESKWALLPAPER, 0, (LPVOID)(LPSTR)k, 0) && wall[0]) ok = 0;
    SendMessage(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM)(LPSTR)desktop); SetCursor(old);
    if (!ok) { cannot(S_NO_PICTURE, wall); return FALSE; }
    return TRUE;
}
static void browse(void)
{
    static OPENFILENAME o; static char name[80], filter[60]; char *p; memset(&o, 0, sizeof o); name[0] = 0; strcpy(filter, text(S_FILTER)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
    o.lStructSize = sizeof o; o.hwndOwner = dlg; o.lpstrFilter = filter; o.lpstrFile = name; o.nMaxFile = sizeof name; o.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST;
    if (!GetOpenFileName(&o)) return;
    AnsiLower(name); strcpy(wall, name); choose_wall(name); look_wall(); new_back = 1; can_apply();
}

/* ---- the colours, in the order of CONTROL.INI ---- */
enum { BACK, WORK, WINDOW, WTEXT, MENU, MTEXT, TITLE, OFF_TITLE, TTEXT, BORDER, OFF_BORDER, FRAME, SCROLL, FACE, SHADOW, BTEXT, GTEXT, CHOSEN, CTEXT, OFF_TTEXT, LIGHT };
static int which[NCOLOR] = { COLOR_BACKGROUND, COLOR_APPWORKSPACE, COLOR_WINDOW, COLOR_WINDOWTEXT, COLOR_MENU, COLOR_MENUTEXT, COLOR_ACTIVECAPTION, COLOR_INACTIVECAPTION, COLOR_CAPTIONTEXT, COLOR_ACTIVEBORDER, COLOR_INACTIVEBORDER,
    COLOR_WINDOWFRAME, COLOR_SCROLLBAR, COLOR_BTNFACE, COLOR_BTNSHADOW, COLOR_BTNTEXT, COLOR_GRAYTEXT, COLOR_HIGHLIGHT, COLOR_HIGHLIGHTTEXT, COLOR_INACTIVECAPTIONTEXT, 20 };
static char *names[NCOLOR] = { "Background", "AppWorkspace", "Window", "WindowText", "Menu", "MenuText", "ActiveTitle", "InactiveTitle", "TitleText", "ActiveBorder", "InactiveBorder", "WindowFrame", "Scrollbar", "ButtonFace", "ButtonShadow", "ButtonText", "GrayText", "Hilight", "HilightText", "InactiveTitleText", "ButtonHilight" };
#define L_GREY 0xC0C0C0L
#define D_GREY 0x808080L
#define WHITE 0xFFFFFFL
static COLORREF color[NCOLOR], fixed[2][NCOLOR] = {
    { 0x808000L, D_GREY, WHITE, 0, L_GREY, 0, 0x800000L, D_GREY, WHITE, L_GREY, L_GREY, 0, L_GREY, L_GREY, D_GREY, 0, D_GREY, 0x800000L, WHITE, L_GREY, WHITE },        /* Vela */
    { L_GREY, WHITE, WHITE, 0, WHITE, 0, 0x800000L, WHITE, WHITE, L_GREY, L_GREY, 0, L_GREY, L_GREY, D_GREY, 0, L_GREY, 0x800000L, WHITE, 0, WHITE } };                    /* Windows */

#define SPOTS 40
static struct { RECT r; int c; } spot[SPOTS]; static int spots;       /* what is where in the picture */
static void part(HDC dc, int x, int y, int w, int h, int c) { box(dc, x, y, w, h, color[c]); if (spots < SPOTS) { SetRect(&spot[spots].r, x, y, x + w, y + h); spot[spots++].c = c; } }
static void word(HDC dc, int x, int y, int id, int c, int back, HFONT f)
{
    char *s = text(id); DWORD e; SelectObject(dc, f); SetTextColor(dc, color[c]); SetBkColor(dc, color[back]); TextOut(dc, x, y, s, strlen(s)); e = GetTextExtent(dc, s, strlen(s));
    if (spots < SPOTS) { SetRect(&spot[spots].r, x, y, x + LOWORD(e), y + HIWORD(e)); spot[spots++].c = c; }
}
static void little_window(HDC dc, int x, int y, int w, int h, int on)
{
    part(dc, x, y, w, h, FRAME); part(dc, x + 1, y + 1, w - 2, h - 2, on ? BORDER : OFF_BORDER); part(dc, x + 4, y + 4, w - 8, h - 8, FRAME);
    part(dc, x + 5, y + 5, w - 10, 17, on ? TITLE : OFF_TITLE); word(dc, x + 12, y + 7, on ? S_ACTIVE : S_INACTIVE, on ? TTEXT : OFF_TTEXT, on ? TITLE : OFF_TITLE, bold);
}
static void paint_scene(HDC dc)
{
    RECT a; HBITMAP m, was; HDC to; HFONT f; int w, h, x, y, k; area(ID_SCENE, &a); w = a.right - a.left; h = a.bottom - a.top; spots = 0;
    to = CreateCompatibleDC(dc); m = CreateCompatibleBitmap(dc, w, h); if (!m) { DeleteDC(to); return; } was = SelectObject(to, m); f = SelectObject(to, plain);
    part(to, 0, 0, w, h, BACK);
    little_window(to, 10, 8, w - 90, h - 40, 0); part(to, 15, 31, w - 100, h - 68, WORK);
    x = 34; y = 34; k = w - 60; little_window(to, x, y, k, h - y - 8, 1);
    part(to, x + 5, y + 23, k - 10, 18, MENU); word(to, x + 12, y + 25, S_MENU, MTEXT, MENU, bold); part(to, x + 60, y + 23, 66, 18, CHOSEN); word(to, x + 66, y + 25, S_CHOSEN, CTEXT, CHOSEN, bold);
    word(to, x + 136, y + 25, S_MENU, GTEXT, MENU, bold);
    part(to, x + 5, y + 41, k - 10, 1, FRAME); part(to, x + 5, y + 42, k - 27, h - y - 55, WINDOW); word(to, x + 12, y + 50, S_TEXT, WTEXT, WINDOW, plain);
    part(to, x + k - 22, y + 42, 1, h - y - 55, FRAME); part(to, x + k - 21, y + 42, 16, h - y - 55, SCROLL);
    x += k - 120; y += 48; part(to, x, y, 84, 24, FRAME); part(to, x + 1, y + 1, 82, 22, FACE); part(to, x + 1, y + 1, 82, 2, LIGHT); part(to, x + 1, y + 1, 2, 22, LIGHT); part(to, x + 1, y + 21, 82, 2, SHADOW); part(to, x + 81, y + 1, 2, 22, SHADOW);
    word(to, x + 22, y + 5, S_BUTTON, BTEXT, FACE, bold);
    BitBlt(dc, a.left, a.top, w, h, to, 0, 0, SRCCOPY); SelectObject(to, f); SelectObject(to, was); DeleteObject(m); DeleteDC(to); draw_box(dc, a.left - 2, a.top - 2, w + 4, h + 4, 1);
}
static int part_now(void) { int i = (int)tell(ID_PARTS, CB_GETCURSEL, 0, 0); return i < 0 ? 0 : i; }
static void paint_sample(HDC dc) { RECT r; area(ID_SAMPLE, &r); box(dc, r.left + 2, r.top + 2, r.right - r.left - 4, r.bottom - r.top - 4, color[part_now()]); draw_box(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, 1); }

static void colors_open(void)
{
    static char name[64]; HGLOBAL mem; char FAR *p, FAR *k; int i;
    for (i = 0; i < ncolor; i++) { color[i] = GetSysColor(which[i]); tell(ID_PARTS, CB_ADDSTRING, 0, (LPARAM)(LPSTR)text(S_COLOR + i)); }
    if (ncolor < NCOLOR) color[LIGHT] = WHITE;
    tell(ID_PARTS, CB_SETCURSEL, 0, 0);
    for (i = S_NOW; i <= S_DEFAULT; i++) tell(ID_SCHEMES, CB_ADDSTRING, 0, (LPARAM)(LPSTR)text(i));
    if ((p = keys_of(schemes, control, &mem)) != 0) { for (k = p; *k; k += lstrlen(k) + 1) tell(ID_SCHEMES, CB_ADDSTRING, 0, (LPARAM)k); GlobalUnlock(mem); GlobalFree(mem); }
    GetPrivateProfileString("current", schemes, "", name, sizeof name, control); i = name[0] ? find(ID_SCHEMES, name) : -1; tell(ID_SCHEMES, CB_SETCURSEL, 0, 0);
    if (i > 0) { int n; static COLORREF now[NCOLOR]; memcpy(now, color, sizeof now); tell(ID_SCHEMES, CB_SETCURSEL, i, 0); SendMessage(dlg, WM_COMMAND, ID_SCHEMES, MAKELPARAM(0, CBN_SELCHANGE)); for (n = 0; n < ncolor && color[n] == now[n]; n++) ; if (n < ncolor) { memcpy(color, now, sizeof now); tell(ID_SCHEMES, CB_SETCURSEL, 0, 0); } new_colors = 0; }
}
static void scheme(void)                        /* the one that was chosen */
{
    static char name[64], v[256]; int i = (int)tell(ID_SCHEMES, CB_GETCURSEL, 0, 0), k; char *p = v;
    if (i < 0) return;
    if (i == 0) for (k = 0; k < ncolor; k++) color[k] = GetSysColor(which[k]);
    else if (i < 3) memcpy(color, fixed[i - 1], sizeof color);
    else {
        tell(ID_SCHEMES, CB_GETLBTEXT, i, (LPARAM)(LPSTR)name); GetPrivateProfileString(schemes, name, "", v, sizeof v, control);
        for (k = 0; k < NCOLOR; k++) { color[k] = k < LIGHT ? fixed[1][k] : WHITE; if (*p) { color[k] = strtoul(p, &p, 16) & 0xFFFFFFL; while (*p && *p++ != ',') ; } }       /* some have more bits than a colour, and some fewer colours */
    }
    new_colors = 1; again(ID_SCENE); again(ID_SAMPLE);
}
static BOOL colors_apply(void)
{
    static char s[16], name[64]; int i, ok = 1; HCURSOR old = SetCursor(LoadCursor(NULL, IDC_WAIT));
    for (i = 0; i < ncolor && ok; i++) { wsprintf(s, "%d %d %d", GetRValue(color[i]), GetGValue(color[i]), GetBValue(color[i])); ok = WriteProfileString("colors", names[i], s); }
    i = (int)tell(ID_SCHEMES, CB_GETCURSEL, 0, 0); name[0] = 0; if (i > 0) tell(ID_SCHEMES, CB_GETLBTEXT, i, (LPARAM)(LPSTR)name); WritePrivateProfileString("current", schemes, name, control);
    SetSysColors(ncolor, which, color); SendMessage(HWND_BROADCAST, WM_WININICHANGE, 0, (LPARAM)(LPSTR)"colors"); SetCursor(old);
    if (!ok) cannot(S_NO_WRITE, "WIN.INI");
    return ok;
}
static void change_color(void)
{
    static CHOOSECOLOR c; static COLORREF own[16]; int i = part_now(); if (!own[0]) for (i = 0; i < 16; i++) own[i] = WHITE;
    i = part_now(); memset(&c, 0, sizeof c); c.lStructSize = sizeof c; c.hwndOwner = dlg; c.rgbResult = color[i]; c.lpCustColors = own; c.Flags = CC_RGBINIT;
    if (ChooseColor(&c)) { color[i] = c.rgbResult; tell(ID_SCHEMES, CB_SETCURSEL, 0, 0); new_colors = 1; can_apply(); again(ID_SCENE); again(ID_SAMPLE); }
}

/* ---- the rest ---- */
static void general_open(void)
{
    static char s[80]; CheckRadioButton(dlg, ID_ENGLISH, ID_SPANISH, lang == SPANISH ? ID_SPANISH : ID_ENGLISH); CheckDlgButton(dlg, ID_CLOCK, GetPrivateProfileInt("Vela", "Clock", 1, ini) != 0); CheckDlgButton(dlg, ID_SHELL, shell_on());
    CheckDlgButton(dlg, ID_LOOK, has_look() && look_on()); documents_dir(s); tell(ID_DOCS, EM_LIMITTEXT, 64, 0); SetDlgItemText(dlg, ID_DOCS, s);
}
static BOOL make_folder(char *s)                /* and those it is in */
{
    static char d[80]; char *p; unsigned a; AnsiToOem(s, d); if (strlen(d) < 3 || d[1] != ':' || d[2] != '\\') return FALSE;
    for (p = d + 3; ; p++) if (!*p || *p == '\\') { char c = *p; *p = 0; if (p > d + 3 && _dos_getfileattr(d, &a) && mkdir(d)) return FALSE; if (!(*p = c)) break; }
    return strlen(d) == 3 || !_dos_getfileattr(d, &a) && a & _A_SUBDIR;
}
static int look_changed;
static BOOL general_apply(void)
{
    static char s[80]; HWND v; int on = IsDlgButtonChecked(dlg, ID_LOOK), n;
    if (new_docs) { GetDlgItemText(dlg, ID_DOCS, s, 66); AnsiUpper(s); n = strlen(s); if (n > 3 && s[n - 1] == '\\') s[n - 1] = 0; if (!make_folder(s)) { cannot(S_NO_FOLDER, s); SetFocus(item(ID_DOCS)); return FALSE; } WritePrivateProfileString("Vela", "Documents", s, ini); SetDlgItemText(dlg, ID_DOCS, s); new_docs = 0; }
    if (!WritePrivateProfileString("Vela", "Language", IsDlgButtonChecked(dlg, ID_SPANISH) ? "es" : "en", ini)) { cannot(S_NO_WRITE, ini); return FALSE; }
    WritePrivateProfileString("Vela", "Clock", IsDlgButtonChecked(dlg, ID_CLOCK) ? "1" : "0", ini);
    n = IsDlgButtonChecked(dlg, ID_SHELL); if (n != shell_on() && !shell_set(n)) { cannot(S_NO_WRITE, "SYSTEM.INI"); return FALSE; }
    if (has_look() && on != look_on()) { if (!look_set(on)) { cannot(S_NO_WRITE, "SYSTEM.INI"); return FALSE; } look_changed = 1; }
    if ((v = FindWindow("VelaBar", NULL)) != 0) PostMessage(v, WM_VELA, V_SETTINGS, 0);
    return TRUE;
}

/* ---- the window ---- */
static void show_page(int to)
{
    HWND h; int id, on; page = to;
    for (h = GetWindow(dlg, GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) {
        id = GetDlgCtrlID(h); if (id < 100 || id >= 100 + PAGES * PAGE_ID) continue;
        on = (id - 100) / PAGE_ID == page && id != ID_MONITOR && id != ID_SCENE && id != ID_SAMPLE;     /* these are painted here */
        EnableWindow(h, on && (id != ID_LOOK || has_look())); ShowWindow(h, on ? SW_SHOWNA : SW_HIDE);
    }
    if (page == 0 && !small_wall && wall[0]) look_wall();
    InvalidateRect(dlg, NULL, TRUE);
}
static void draw_tab(DRAWITEMSTRUCT FAR *d)
{
    int on = d->CtlID - ID_TAB == page, w = d->rcItem.right, h = d->rcItem.bottom, top = on ? 0 : 3; static char s[24]; RECT r;
    box(d->hDC, 0, 0, w, h, RGB(192, 192, 192)); paint_line(d->hDC, 2, top, w - 4, 1, WHITE_BRUSH); paint_line(d->hDC, 0, top + 2, 1, h, WHITE_BRUSH); paint_line(d->hDC, 1, top + 1, 1, 1, WHITE_BRUSH);
    paint_line(d->hDC, w - 1, top + 2, 1, h, BLACK_BRUSH); paint_line(d->hDC, w - 2, top + 1, 1, h, GRAY_BRUSH);
    if (!on) paint_line(d->hDC, 0, h - 1, w, 1, WHITE_BRUSH);
    SelectObject(d->hDC, plain); SetTextColor(d->hDC, 0); SetBkMode(d->hDC, TRANSPARENT); GetWindowText(d->hwndItem, s, sizeof s); SetRect(&r, 2, top, w - 2, h); DrawText(d->hDC, s, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (d->itemState & ODS_FOCUS) { SetRect(&r, 5, top + 4, w - 5, h - 3); SetTextColor(d->hDC, 0); SetBkColor(d->hDC, WHITE); DrawFocusRect(d->hDC, &r); }
}
static void paint_window(HDC dc)
{
    RECT a, b; HFONT f = SelectObject(dc, plain); area(ID_TAB, &a); area(IDOK, &b); GetClientRect(dlg, &b); b.top = a.bottom; area(IDOK, &a); a.bottom = a.top - 8; b.left = 8; b.right -= 8;
    paint_line(dc, b.left, b.top, 1, a.bottom - b.top, WHITE_BRUSH); paint_line(dc, b.right - 1, b.top - 1, 1, a.bottom - b.top + 1, BLACK_BRUSH); paint_line(dc, b.right - 2, b.top, 1, a.bottom - b.top - 1, GRAY_BRUSH);
    paint_line(dc, b.left, a.bottom - 1, b.right - b.left, 1, BLACK_BRUSH); paint_line(dc, b.left + 1, a.bottom - 2, b.right - b.left - 2, 1, GRAY_BRUSH); area(ID_TAB + PAGES - 1, &a); paint_line(dc, a.right, b.top - 1, b.right - a.right - 1, 1, WHITE_BRUSH);
    if (page == 0) paint_monitor(dc);
    if (page == 1) { paint_scene(dc); paint_sample(dc); }
    SelectObject(dc, f);
}
static BOOL apply(void)
{
    if (new_back && !back_apply()) return FALSE;
    new_back = 0; if (new_colors && !colors_apply()) return FALSE;
    new_colors = 0; if (!general_apply()) return FALSE;
    EnableWindow(item(ID_APPLY), FALSE); return TRUE;
}
static void finish(void)
{
    if (look_changed) { look_changed = 0; if (early) say(text(S_LOOK_LATER), MB_OK | MB_ICONINFORMATION); else if (say(text(S_LOOK_ASK), MB_YESNO | MB_ICONQUESTION) == IDYES) { ExitWindows(EW_RESTARTWINDOWS, 0); } }
}

BOOL CALLBACK __export MainProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    PAINTSTRUCT p; RECT r, a; POINT at; int i; static char s[64];
    switch (msg) {
    case WM_INITDIALOG:
        dlg = d; filling = 1; GetWindowRect(d, &r); i = GetSystemMetrics(SM_CYSCREEN) - 28; SetWindowPos(d, NULL, (GetSystemMetrics(SM_CXSCREEN) - r.right + r.left) / 2, max((i - r.bottom + r.top) / 2, 0), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        back_open(); colors_open(); general_open(); show_page(page); EnableWindow(item(ID_APPLY), FALSE); filling = 0; SetFocus(item(ID_TAB + page)); return FALSE;
    case WM_ERASEBKGND: GetClientRect(d, &r); FillRect((HDC)w, &r, grey); return TRUE;
    case WM_CTLCOLOR: if (HIWORD(l) == CTLCOLOR_DLG || HIWORD(l) == CTLCOLOR_STATIC || HIWORD(l) == CTLCOLOR_BTN) { SetBkColor((HDC)w, RGB(192, 192, 192)); SetTextColor((HDC)w, 0); return (BOOL)grey; } return FALSE;
    case WM_PAINT: BeginPaint(d, &p); paint_window(p.hdc); EndPaint(d, &p); return TRUE;
    case WM_QUERYDRAGICON: return (BOOL)LoadIcon(inst, "VELA");       /* for the taskbar */
    case WM_DRAWITEM: draw_tab((DRAWITEMSTRUCT FAR *)l); return TRUE;
    case WM_SYSCOLORCHANGE: InvalidateRect(d, NULL, TRUE); return TRUE;
    case WM_LBUTTONDOWN:                        /* on a part of the picture: its colour */
        if (page != 1) return FALSE;
        area(ID_SCENE, &a); at.x = LOWORD(l) - a.left; at.y = HIWORD(l) - a.top;
        for (i = spots - 1; i >= 0 && !PtInRect(&spot[i].r, at); i--) ;
        if (i >= 0 && spot[i].c < ncolor) { tell(ID_PARTS, CB_SETCURSEL, spot[i].c, 0); again(ID_SAMPLE); } return TRUE;
    case WM_COMMAND:
        if (w >= ID_TAB && w < ID_TAB + PAGES) { if ((HIWORD(l) == BN_CLICKED || HIWORD(l) == BN_DOUBLECLICKED) && (int)w - ID_TAB != page) show_page(w - ID_TAB); return TRUE; }
        if (filling && w != ID_SCHEMES) return FALSE;
        switch (w) {
        case ID_WALLS:
            if (HIWORD(l) != LBN_SELCHANGE) return TRUE;
            i = (int)tell(ID_WALLS, LB_GETCURSEL, 0, 0); tell(ID_WALLS, LB_GETTEXT, i, (LPARAM)(LPSTR)wall); if (is_none(wall)) wall[0] = 0; look_wall(); new_back = 1; can_apply(); return TRUE;
        case ID_PATTERNS:
            if (HIWORD(l) != CBN_SELCHANGE) return TRUE;
            i = (int)tell(ID_PATTERNS, CB_GETCURSEL, 0, 0); has_bits = 0; if (i > 0) { static char v[64]; tell(ID_PATTERNS, CB_GETLBTEXT, i, (LPARAM)(LPSTR)s); GetPrivateProfileString("Patterns", s, "", v, sizeof v, control); get_bits(v); }
            again(ID_MONITOR); new_back = 1; can_apply(); return TRUE;
        case ID_CENTER: case ID_TILE: i = IsDlgButtonChecked(d, ID_TILE); if (i != tiled) { tiled = i; if (wall[0]) look_wall(); new_back = 1; can_apply(); } return TRUE;
        case ID_BROWSE: browse(); return TRUE;
        case ID_SCHEMES: if (HIWORD(l) == CBN_SELCHANGE) { scheme(); if (!filling) can_apply(); } return TRUE;
        case ID_PARTS: if (HIWORD(l) == CBN_SELCHANGE) again(ID_SAMPLE); return TRUE;
        case ID_COLOR: change_color(); return TRUE;
        case ID_DOCS: if (HIWORD(l) == EN_CHANGE) { new_docs = 1; can_apply(); } return TRUE;
        case ID_ENGLISH: case ID_SPANISH: case ID_CLOCK: case ID_SHELL: case ID_LOOK: can_apply(); return TRUE;
        case ID_APPLY: if (apply()) SetFocus(item(IDOK)); finish(); return TRUE;
        case IDOK: if (IsWindowEnabled(item(ID_APPLY)) && !apply()) return TRUE; finish(); EndDialog(d, 1); return TRUE;
        case IDCANCEL: EndDialog(d, 0); return TRUE;
        }
    }
    return FALSE;
}

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    char s[8]; FARPROC f; inst = me;
    if (before) { HWND h = 0; char t[40]; for (h = GetWindow(GetDesktopWindow(), GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) if ((HINSTANCE)GetWindowWord(h, GWW_HINSTANCE) == before && !GetWindow(h, GW_OWNER) && GetWindowText(h, t, sizeof t)) { if (IsIconic(h)) ShowWindow(h, SW_RESTORE); BringWindowToTop(GetLastActivePopup(h)); } return 0; }
    early = !GetProcAddress(GetModuleHandle("USER"), "GetWindowPlacement"); if (early) ncolor = NCOLOR - 1;
    GetPrivateProfileString("Vela", "Language", "en", s, sizeof s, ini); if (s[0] == 'e' && s[1] == 's') lang = SPANISH;
    while (*args == ' ' || *args == '/') args++;
    page = (*args | 32) == 'c' ? 1 : (*args | 32) == 'g' ? 2 : 0;
    fonts_open(); grey = CreateSolidBrush(RGB(192, 192, 192)); f = MakeProcInstance((FARPROC)MainProc, me);
    DialogBox(me, MAKEINTRESOURCE(lang + D_MAIN), NULL, (DLGPROC)f);
    FreeProcInstance(f); if (small_wall) DeleteObject(small_wall);
    DeleteObject(grey); DeleteObject(plain); DeleteObject(bold); return 0;
}
