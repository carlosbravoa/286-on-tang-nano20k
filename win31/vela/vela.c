/* vela.c - a taskbar, a Start menu and a desktop for Windows 3.1 on a 286
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Runs beside Program Manager, as any program.  Minimised windows are put just below the screen, where Windows takes
   them for visible; the taskbar shows them.  All state is asked of Windows again whenever something happens. */
#include "vela.h"
#include <stdlib.h>
#include <shellapi.h>
#include <commdlg.h>
#include <direct.h>
#include "res.h"

HINSTANCE inst; HWND bar, root; HFONT plain, bold; int cx_screen, cy_screen;
#define HIGH 28
#define START_W 58
#define MAX_WIN 32
typedef struct { HWND h; int slot; char text[64]; u8 seen; } Win;
static Win win[MAX_WIN]; static int nwin, start_down, sunk /* hidden */, tray_w = 60; static HWND active, last_active; static char now[24];
static int lang = ENGLISH; static u8 used[MAX_WIN];
static HINSTANCE dll; static VELAHOOK hook; static HBRUSH dither;
static BOOL (WINAPI *get_place)(HWND, WINDOWPLACEMENT FAR *), (WINAPI *set_place)(HWND, const WINDOWPLACEMENT FAR *);     /* early versions of 3.1 do not have them */ static char ini[] = "VELA.INI", last_run[128];

char *text(int id) { static char b[3][120]; static int k; k = (k + 1) % 3; b[k][0] = 0; LoadString(inst, lang + id, b[k], sizeof b[0]); return b[k]; }
void copy(char FAR *to, char FAR *from, int most) { while (--most > 0 && *from) *to++ = *from++; *to = 0; }

/* ---- drawing ---- */
static void line(HDC dc, int x, int y, int w, int h, int gray) { SelectObject(dc, GetStockObject(gray)); PatBlt(dc, x, y, w, h, PATCOPY); }
void draw_box(HDC dc, int x, int y, int w, int h, int down)
{
    line(dc, x, y, w, 1, down ? BLACK_BRUSH : WHITE_BRUSH); line(dc, x, y, 1, h, down ? BLACK_BRUSH : WHITE_BRUSH);
    line(dc, x, y + h - 1, w, 1, down ? WHITE_BRUSH : BLACK_BRUSH); line(dc, x + w - 1, y, 1, h, down ? WHITE_BRUSH : BLACK_BRUSH);
    if (down) { line(dc, x + 1, y + 1, w - 2, 1, GRAY_BRUSH); line(dc, x + 1, y + 1, 1, h - 2, GRAY_BRUSH); }
    else { line(dc, x + 1, y + h - 2, w - 2, 1, GRAY_BRUSH); line(dc, x + w - 2, y + 1, 1, h - 2, GRAY_BRUSH); }
}
void draw_text(HDC dc, char FAR *s, int x, int y, int w)
{
    int n = lstrlen(s), dots;
    if (LOWORD(GetTextExtent(dc, s, n)) <= w) { TextOut(dc, x, y, s, n); return; }
    dots = LOWORD(GetTextExtent(dc, "...", 3));
    while (n && (int)LOWORD(GetTextExtent(dc, s, n)) + dots > w) n--;
    TextOut(dc, x, y, s, n); TextOut(dc, x + LOWORD(GetTextExtent(dc, s, n)), y, "...", 3);
}

static int button_width(void) { int room = cx_screen - START_W - 8 - tray_w - 6, w = nwin ? room / nwin : 0; return w > 150 ? 150 : w; }
static void place(int i, RECT *r) { int w = button_width(); r->left = START_W + 8 + i * w; r->right = r->left + w - 3; r->top = 4; r->bottom = HIGH - 2; }
static void place_tray(RECT *r) { r->right = cx_screen - 2; r->left = r->right - tray_w; r->top = 4; r->bottom = HIGH - 2; }
static void redraw(int i) { RECT r; place(i, &r); InvalidateRect(bar, &r, FALSE); }

static void draw_button(HDC dc, int i)
{
    RECT r; int down = win[i].h == active, w, h; place(i, &r); w = r.right - r.left; h = r.bottom - r.top;
    if (w < 6) return;
    SetTextColor(dc, RGB(192, 192, 192)); SetBkColor(dc, 0xFFFFFFL);       /* the colours of the pattern */
    FillRect(dc, &r, down ? dither : GetStockObject(LTGRAY_BRUSH)); SetTextColor(dc, 0); draw_box(dc, r.left, r.top, w, h, down);
    if (w > 24) icon_draw(dc, SLOT_WIN + win[i].slot, r.left + 4 + down, r.top + 3 + down);
    SelectObject(dc, down ? bold : plain);
    if (w > 40) draw_text(dc, win[i].text, r.left + 23 + down, r.top + 4 + down, w - 28);
}

static void paint(HDC dc, RECT *what)
{
    RECT r, x; int i; char *s; HFONT f = SelectObject(dc, plain);
    FillRect(dc, what, GetStockObject(LTGRAY_BRUSH)); line(dc, 0, 1, cx_screen, 1, WHITE_BRUSH);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, 0);
    if (what->left < 2 + START_W) {
        draw_box(dc, 2, 4, START_W, HIGH - 6, start_down); icon_draw(dc, ART_LOGO, 6 + start_down, 7 + start_down);
        SelectObject(dc, bold); s = text(S_START); TextOut(dc, 25 + start_down, 8 + start_down, s, strlen(s));
    }
    for (i = 0; i < nwin; i++) { place(i, &r); if (IntersectRect(&x, &r, what)) draw_button(dc, i); }
    place_tray(&r);
    if (IntersectRect(&x, &r, what)) {
        line(dc, r.left, r.top, tray_w, 1, GRAY_BRUSH); line(dc, r.left, r.top, 1, r.bottom - r.top, GRAY_BRUSH);
        line(dc, r.left, r.bottom - 1, tray_w, 1, WHITE_BRUSH); line(dc, r.right - 1, r.top, 1, r.bottom - r.top, WHITE_BRUSH);
        SelectObject(dc, plain); i = LOWORD(GetTextExtent(dc, now, strlen(now))); TextOut(dc, r.left + (tray_w - i) / 2, r.top + 4, now, strlen(now));
    }
    SelectObject(dc, f);
}

/* ---- the windows ---- */
static int listed(HWND h) { return h != bar && IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && GetWindowTextLength(h); }

static void hide_icon(HWND h)                   /* from now on it is minimised to below the screen */
{
    WINDOWPLACEMENT p; RECT r;
    if (IsIconic(h)) {
        HWND t; GetWindowRect(h, &r);
        if (r.top >= cy_screen) return;
        SetWindowPos(h, NULL, 0, cy_screen, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        for (t = GetWindow(GetDesktopWindow(), GW_CHILD); t; t = GetWindow(t, GW_HWNDNEXT))     /* its title is a window too */
            if (GetWindow(t, GW_OWNER) == h && IsWindowVisible(t)) { GetWindowRect(t, &r); if (r.top < cy_screen) SetWindowPos(t, NULL, 0, cy_screen + 40, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
        return;
    }
    p.length = sizeof p;
    if (!get_place || !get_place(h, &p) || p.rcNormalPosition.left >= cx_screen || p.rcNormalPosition.top >= cy_screen || p.rcNormalPosition.right <= 0 || p.rcNormalPosition.bottom <= 0) return;
    p.flags = WPF_SETMINPOSITION; p.showCmd = SW_SHOWNA; p.ptMinPosition.x = 0; p.ptMinPosition.y = cy_screen;
    set_place(h, &p);
}

static void resize_big(int by)                  /* the windows that are maximised already, when Vela comes and goes */
{
    int i; RECT r;
    for (i = 0; i < nwin; i++) if (IsZoomed(win[i].h) && (GetWindowLong(win[i].h, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) {
        GetWindowRect(win[i].h, &r);
        if (by < 0 ? r.bottom >= cy_screen : r.bottom < cy_screen) SetWindowPos(win[i].h, NULL, 0, 0, r.right - r.left, r.bottom - r.top + by, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static void picture(Win *w)
{
    HICON i = (HICON)GetClassWord(w->h, GCW_HICON);
    if (!i) i = (HICON)(WORD)SendMessage(w->h, WM_QUERYDRAGICON, 0, 0);
    if (i) icon_from_handle(SLOT_WIN + w->slot, i); else icon_from_group(SLOT_WIN + w->slot, 0, 0, 0, 0);
}

BOOL CALLBACK __export each_window(HWND h, LPARAM l)
{
    int i, k; char s[64];
    if (!listed(h)) return TRUE;
    for (i = 0; i < nwin && win[i].h != h; i++) ;
    if (i == MAX_WIN) return TRUE;
    s[0] = 0; GetWindowText(h, s, sizeof s);
    if (i == nwin) {
        for (k = 0; used[k]; k++) ;
        used[k] = 1; win[i].h = h; win[i].slot = k; strcpy(win[i].text, s); win[i].seen = 1; nwin++;
        picture(&win[i]); hide_icon(h); *(int FAR *)l = 1; return TRUE;
    }
    win[i].seen = 1;
    if (IsIconic(h)) hide_icon(h);
    if (strcmp(s, win[i].text)) { strcpy(win[i].text, s); picture(&win[i]); redraw(i); }
    return TRUE;
}

static void look(void)                          /* what windows are there, and which is active */
{
    int i, k, change = 0; HWND a, o; static FARPROC each; static int busy; RECT r;
    if (busy) return;                           /* a message to another program lets others run */
    busy = 1;
    if (!each) each = MakeProcInstance((FARPROC)each_window, inst);
    for (i = 0; i < nwin; i++) win[i].seen = 0;
    EnumWindows((WNDENUMPROC)each, (LPARAM)(int FAR *)&change);
    for (i = k = 0; i < nwin; i++) if (win[i].seen) { if (k != i) win[k] = win[i]; k++; } else { used[win[i].slot] = 0; change = 1; }
    nwin = k;
    for (a = GetActiveWindow(); a && (o = GetWindow(a, GW_OWNER)) != 0; a = o) ;
    if (a && IsIconic(a)) a = 0;
    if (a == bar || a == root || a && !IsWindowVisible(a) && GetWindowTask(a) == GetCurrentTask()) a = 0;
    if (a) last_active = a;
    if (a != active) { for (i = 0; i < nwin; i++) if (win[i].h == a || win[i].h == active) redraw(i); active = a; }
    if (change) { SetRect(&r, START_W + 4, 0, cx_screen - tray_w - 4, HIGH); InvalidateRect(bar, &r, FALSE); }
    if (a) {                                    /* a program that wants the whole screen gets it */
        GetWindowRect(a, &r); i = (GetWindowLong(a, GWL_STYLE) & WS_CAPTION) != WS_CAPTION && r.left <= 0 && r.top <= 0 && r.right >= cx_screen && r.bottom >= cy_screen;
        if (i != sunk) { sunk = i; ShowWindow(bar, i ? SW_HIDE : SW_SHOWNA); }
    }
    desk_down();
    busy = 0;
}

static void show(HWND h)
{
    HWND p = GetLastActivePopup(h);
    if (IsIconic(h)) { PostMessage(h, WM_SYSCOMMAND, SC_RESTORE, 0); return; }
    BringWindowToTop(h); if (p && p != h) BringWindowToTop(p);
}

static void press(int i)
{
    HWND h = win[i].h;
    if (h == active && GetWindowLong(h, GWL_STYLE) & WS_MINIMIZEBOX && IsWindowEnabled(h)) PostMessage(h, WM_SYSCOMMAND, SC_MINIMIZE, 0); else show(h);
}

static void arrange(int how)                    /* over the screen without the taskbar */
{
    HWND h[MAX_WIN]; int i, n = 0, cols, rows, high = cy_screen - HIGH;
    for (i = 0; i < nwin; i++) if (!IsIconic(win[i].h) && GetWindowLong(win[i].h, GWL_STYLE) & WS_THICKFRAME) { if (IsZoomed(win[i].h)) ShowWindow(win[i].h, SW_SHOWNOACTIVATE); h[n++] = win[i].h; }
    if (!n) return;
    for (cols = 1; cols * cols < n; cols++) ;
    if (cols * cols > n && cols * (cols - 1) >= n) rows = cols, cols--; else rows = cols;
    for (i = 0; i < n; i++) {
        if (how == ID_CASCADE) SetWindowPos(h[i], HWND_TOP, i % 8 * 24, i % 8 * 24, cx_screen * 2 / 3, high * 2 / 3, SWP_NOACTIVATE);
        else { int c = i / rows, in = c == cols - 1 ? n - c * rows : rows, y = i % rows; SetWindowPos(h[i], NULL, cx_screen / cols * c, high / in * y, cx_screen / cols, high / in, SWP_NOACTIVATE | SWP_NOZORDER); }
    }
}

/* ---- the clock ---- */
static void tell_time(int always)
{
    static int minute = -1; int h, m, half; char sep[4], tail[8], s[24]; RECT r; unsigned char hh = 0, mm = 0;
    _asm { mov ah, 2Ch
           int 21h
           mov hh, ch
           mov mm, cl }
    h = hh; m = mm;
    if (m == minute && !always) return;
    minute = m; GetProfileString("intl", "sTime", ":", sep, sizeof sep); half = !GetProfileInt("intl", "iTime", 0); tail[0] = 0;
    if (half) { GetProfileString("intl", h < 12 ? "s1159" : "s2359", h < 12 ? "AM" : "PM", tail, sizeof tail); h = h % 12 ? h % 12 : 12; }
    wsprintf(s, "%d%s%02d%s%s", h, (LPSTR)sep, m, (LPSTR)(tail[0] ? " " : ""), (LPSTR)tail);
    strcpy(now, s); place_tray(&r); InvalidateRect(bar, &r, FALSE);
}

/* ---- programs ---- */
static void go_to(char *dir) { if (dir[0] && dir[1] == ':') _chdrive((dir[0] & 31)); if (dir[0]) chdir(dir); }

char *first_word(char FAR *s) { static char w[128]; int i; copy(w, s, sizeof w); for (i = 0; w[i] && w[i] != ' '; i++) ; w[i] = 0; return w; }

int is_program(char *p)                  /* and not a document */
{
    char *e = 0; static char *ends[] = { ".EXE", ".COM", ".BAT", ".PIF" }; int i;
    for (; *p; p++) if (*p == '.') e = p; else if (*p == '\\' || *p == ':') e = 0;
    if (!e) return 1;
    for (i = 0; i < 4; i++) if (!lstrcmpi(e, ends[i])) return 1;
    return 0;
}

void take_focus(void) { if (GetActiveWindow() != root) SetActiveWindow(root); if (GetFocus() != root) SetFocus(root); }
static int asking;                              /* a message or a dialog is there */
int say(char *what, int kind) { int r; asking++; r = MessageBox(bar, what, "Vela", kind); asking--; if (GetActiveWindow() == bar) take_focus(); return r; }

void run(char FAR *command, char FAR *dir, int how)
{
    static char file[202], where[128], msg[300]; char *p, *rest; int r;
    copy(file, command, 200); DoEnvironmentSubst(file, sizeof file); copy(where, dir, sizeof where); DoEnvironmentSubst(where, sizeof where);
    for (p = file; *p == ' '; p++) ;
    for (rest = p; *rest && *rest != ' '; rest++) ;
    if (!*p) return;
    if (*rest) *rest++ = 0; else *++rest = 0;
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (is_program(p)) {                        /* ShellExecute of early versions of 3.1 starts them minimised */
        static char home[80]; GetWindowsDirectory(home, sizeof home); go_to(home); go_to(where);
        copy(msg, p, 200); if (*rest) { strcat(msg, " "); strcat(msg, rest); }
        r = WinExec(msg, how); go_to(home);
    } else r = (int)ShellExecute(bar, NULL, p, rest, where, how);
    SetCursor(LoadCursor(NULL, IDC_ARROW));
    if (r <= 32) { wsprintf(msg, text(r == 2 || r == 3 ? S_NOT_FOUND : r == 8 || r == 0 ? S_MEMORY : r == 31 ? S_NO_PROGRAM : S_CANNOT), (LPSTR)p, r); say(msg, MB_OK | MB_ICONEXCLAMATION); }
}

void put_dialog(HWND d, int middle)      /* in the middle, or at the left just above the taskbar */
{
    RECT r; int w, h; GetWindowRect(d, &r); w = r.right - r.left; h = r.bottom - r.top;
    SetWindowPos(d, NULL, middle ? (cx_screen - w) / 2 : 8, middle ? (cy_screen - HIGH - h) / 2 : cy_screen - HIGH - h - 8, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
BOOL CALLBACK __export RunProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    OPENFILENAME o; static char name[128];
    if (msg == WM_INITDIALOG) { put_dialog(d, 0); SetDlgItemText(d, ID_LINE, last_run); SendDlgItemMessage(d, ID_LINE, EM_LIMITTEXT, sizeof last_run - 1, 0); return TRUE; }
    if (msg != WM_COMMAND) return FALSE;
    if (w == IDOK) { GetDlgItemText(d, ID_LINE, last_run, sizeof last_run); EndDialog(d, 1); return TRUE; }
    if (w == IDCANCEL) { EndDialog(d, 0); return TRUE; }
    if (w == ID_BROWSE) {
        static char filter[60]; char *p; memset(&o, 0, sizeof o); name[0] = 0; strcpy(filter, text(S_FILTER)); for (p = filter; *p; p++) if (*p == '|') *p = 0;
        o.lStructSize = sizeof o; o.hwndOwner = d; o.lpstrFilter = filter; o.lpstrFile = name; o.nMaxFile = sizeof name; o.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST;
        if (GetOpenFileName(&o)) SetDlgItemText(d, ID_LINE, name);
        return TRUE;
    }
    return FALSE;
}

BOOL CALLBACK __export OffProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    if (msg == WM_INITDIALOG) { put_dialog(d, 1); CheckRadioButton(d, ID_EXIT_WIN, ID_REBOOT, ID_EXIT_WIN);
        if (!get_place) EnableWindow(GetDlgItem(d, ID_RESTART), FALSE), EnableWindow(GetDlgItem(d, ID_REBOOT), FALSE);    /* an early 3.1 can do neither */
        return TRUE; }
    if (msg != WM_COMMAND || (w != IDOK && w != IDCANCEL)) return FALSE;
    EndDialog(d, w == IDCANCEL ? 0 : IsDlgButtonChecked(d, ID_EXIT_WIN) ? ID_EXIT_WIN : IsDlgButtonChecked(d, ID_RESTART) ? ID_RESTART : ID_REBOOT); return TRUE;
}
int dialog(int id, DLGPROC f) { FARPROC p = MakeProcInstance((FARPROC)f, inst); int r; asking++; r = DialogBox(inst, MAKEINTRESOURCE(lang + id), bar, (DLGPROC)p); asking--; FreeProcInstance(p); if (GetActiveWindow() == bar) take_focus(); return r; }

/* ---- the page of Control Panel for the desktop; early versions of 3.1 have no MAIN.CPL, and get all of Control Panel ---- */
typedef LONG (CALLBACK *APPLET)(HWND, UINT, LONG, LONG);
#define PAGE_DESKTOP 4
void background(void)
{
    static struct { int icon, name, info; LONG data; } page;
    HINSTANCE d; APPLET f; UINT old = SetErrorMode(SEM_NOOPENFILEERRORBOX); int ok = 0;
    if (asking) return;
    d = LoadLibrary("MAIN.CPL"); SetErrorMode(old);
    if (d >= HINSTANCE_ERROR) {
        f = (APPLET)GetProcAddress(d, "CPlApplet"); asking++;
        if (f && f(bar, 1, 0, 0)) { ok = f(bar, 2, 0, 0) > PAGE_DESKTOP; if (ok) { f(bar, 3, PAGE_DESKTOP, (LONG)(LPVOID)&page); f(bar, 5, PAGE_DESKTOP, page.data); f(bar, 6, PAGE_DESKTOP, page.data); } f(bar, 7, 0, 0); }        /* init, count, inquire, double click, stop, exit */
        asking--; FreeLibrary(d); if (GetActiveWindow() == bar) take_focus();
    }
    if (!ok) run("CONTROL.EXE", "", SW_SHOWNORMAL);
}

/* ---- the look: our display driver has a second set of buttons and icons, and Windows takes them from it when it starts ---- */
static int has_look(void) { HMODULE d = GetModuleHandle("DISPLAY"); return d && FindResource(d, MAKEINTRESOURCE(36754U), RT_BITMAP) != 0; }
static int look_on(void) { char b[8]; GetPrivateProfileString("286svga", "look", "", b, sizeof b, "SYSTEM.INI"); return (b[0] | 32) == 'v' && (b[1] | 32) == 'e'; }
static void switch_look(void)
{
    WritePrivateProfileString("286svga", "look", look_on() ? NULL : (LPSTR)"vela", "SYSTEM.INI");
    if (!get_place) say(text(S_LOOK_LATER), MB_OK | MB_ICONINFORMATION);        /* an early 3.1 cannot restart */
    else if (say(text(S_LOOK_ASK), MB_YESNO | MB_ICONQUESTION) == IDYES) ExitWindows(EW_RESTARTWINDOWS, 0);
}

/* ---- the menus ---- */
static HWND about;                              /* the window whose menu is open */
void fill_menu(Menu *m, int id)
{
    LONG s;
    if (id >= ID_GROUP) { group_menu(m, id - ID_GROUP); return; }
    switch (id) {
    case ID_DESK: case ID_ICONS: desk_menu(m, id); break;
    case ID_ENTRY: menu_add(m, text(S_OPEN), -1, ID_OPEN, 0); menu_add(m, text(S_TO_DESK), -1, ID_TO_DESK, 0); break;
    case 0:
        menu_add(m, text(S_PROGRAMS), ART_PROGRAMS, ID_PROGRAMS, M_SUB); menu_add(m, text(S_FILES), ART_FILES, ID_FILES, 0); menu_add(m, text(S_SETTINGS), ART_SETTINGS, ID_SETTINGS, M_SUB);
        menu_add(m, text(S_HELP), ART_HELP, ID_HELP, 0); menu_add(m, text(S_RUN), ART_RUN, ID_RUN, 0); menu_add(m, "", -1, 0, M_LINE); menu_add(m, text(S_OFF), ART_OFF, ID_OFF, 0); break;
    case ID_PROGRAMS: groups_menu(m); break;
    case ID_SETTINGS:
        menu_add(m, text(S_CONTROL), ART_SETTINGS, ID_CONTROL, 0); menu_add(m, text(S_PRINT), ART_WINDOW, ID_PRINT, 0); menu_add(m, text(S_SETUP), ART_WINDOW, ID_SETUP, 0); break;
    case ID_BAR:
        menu_add(m, text(S_CASCADE), -1, ID_CASCADE, 0); menu_add(m, text(S_TILE), -1, ID_TILE, 0); menu_add(m, text(S_ALL_DOWN), -1, ID_ALL_DOWN, 0); menu_add(m, "", -1, 0, M_LINE);
        menu_add(m, "English", -1, ID_ENGLISH, lang == ENGLISH ? M_MARK : 0); menu_add(m, "Espa\361ol", -1, ID_SPANISH, lang == SPANISH ? M_MARK : 0); menu_add(m, "", -1, 0, M_LINE);
        if (has_look()) { menu_add(m, text(S_LOOK), -1, ID_LOOK, look_on() ? M_MARK : 0); menu_add(m, "", -1, 0, M_LINE); }
        menu_add(m, text(S_QUIT), -1, ID_QUIT, 0); break;
    case ID_WINDOW:
        s = GetWindowLong(about, GWL_STYLE);
        menu_add(m, text(S_RESTORE), -1, SC_RESTORE, IsIconic(about) || IsZoomed(about) ? 0 : M_GREY); menu_add(m, text(S_MINIMIZE), -1, SC_MINIMIZE, s & WS_MINIMIZEBOX && !IsIconic(about) ? 0 : M_GREY);
        menu_add(m, text(S_MAXIMIZE), -1, SC_MAXIMIZE, s & WS_MAXIMIZEBOX && !IsZoomed(about) ? 0 : M_GREY); menu_add(m, "", -1, 0, M_LINE); menu_add(m, text(S_CLOSE), -1, SC_CLOSE, 0); break;
    }
}

static void set_lang(int to) { RECT r; lang = to; WritePrivateProfileString("Vela", "Language", to == SPANISH ? "es" : "en", ini); SetRect(&r, 0, 0, START_W + 4, HIGH); InvalidateRect(bar, &r, FALSE); desk_words(); }

static void command(int id)
{
    int i;
    if (id >= ID_ITEM && id < ID_ITEM + 40 * MAX_ITEMS) { group_run(id); return; }
    switch (id) {
    case ID_FILES: run("WINFILE.EXE", "", SW_SHOWNORMAL); break;
    case ID_CONTROL: run("CONTROL.EXE", "", SW_SHOWNORMAL); break;
    case ID_PRINT: run("PRINTMAN.EXE", "", SW_SHOWNORMAL); break;
    case ID_SETUP: run("SETUP.EXE", "", SW_SHOWNORMAL); break;
    case ID_HELP: run("WINHELP.EXE PROGMAN.HLP", "", SW_SHOWNORMAL); break;
    case ID_RUN: if (dialog(D_RUN, RunProc)) run(last_run, "", SW_SHOWNORMAL); break;
    case ID_OFF:
        i = dialog(D_OFF, OffProc);
        if (i) ExitWindows(i == ID_RESTART ? EW_RESTARTWINDOWS : i == ID_REBOOT ? EW_REBOOTSYSTEM : 0, 0);
        break;
    case ID_CASCADE: case ID_TILE: arrange(id); break;
    case ID_ALL_DOWN: for (i = 0; i < nwin; i++) if (!IsIconic(win[i].h) && GetWindowLong(win[i].h, GWL_STYLE) & WS_MINIMIZEBOX && IsWindowEnabled(win[i].h)) PostMessage(win[i].h, WM_SYSCOMMAND, SC_MINIMIZE, 0); break;
    case ID_ENGLISH: set_lang(ENGLISH); break;
    case ID_SPANISH: set_lang(SPANISH); break;
    case ID_LOOK: switch_look(); break;
    case ID_QUIT: DestroyWindow(bar); break;
    }
}

static void start_menu(void)
{
    RECT r; int id;
    if (start_down) { menu_cancel(); return; }
    if (asking) { MessageBeep(0); return; }
    SetRect(&r, 0, 0, START_W + 4, HIGH); if (sunk) { ShowWindow(bar, SW_SHOWNA); sunk = 0; }
    start_down = 1; InvalidateRect(bar, &r, FALSE); UpdateWindow(bar);
    id = menu_track(0, 2, cy_screen - HIGH + 2, 0);
    start_down = 0; InvalidateRect(bar, &r, FALSE); UpdateWindow(bar);
    if (id >= ID_ITEM && menu_right) {          /* the right button on a program: what to do with it */
        static Shortcut s; POINT p; int what; GetCursorPos(&p); what = menu_track(ID_ENTRY, p.x, p.y, 1);
        if (what == ID_TO_DESK && group_item(id, &s)) desk_add(&s);
        if (what != ID_OPEN) return;
    }
    if (id) command(id);
}

static int button_at(POINT p) { int i; RECT r; for (i = 0; i < nwin; i++) { place(i, &r); if (PtInRect(&r, p)) return i; } return -1; }

LRESULT CALLBACK __export RootProc(HWND w, UINT msg, WPARAM a, LPARAM b)       /* the keyboard */
{
    switch (msg) {
    case WM_ACTIVATE: if (!a) menu_cancel(); desk_focus(a != 0); return a ? DefWindowProc(w, msg, a, b) : 0;
    case WM_VELA: if (a == V_FOCUS && ((HWND)b == GetActiveWindow())) take_focus(); return 0;      /* another program may have it by now */
    case WM_KEYDOWN: case WM_CHAR: desk_key(msg, a); return 0;
    case WM_SYSKEYDOWN: if (a == VK_RETURN) { desk_key(WM_KEYDOWN, a); return 0; } break;
    case WM_CLOSE: if (!asking) PostMessage(bar, WM_COMMAND, ID_OFF, 0); return 0;     /* Alt+F4 with no window */
    }
    return DefWindowProc(w, msg, a, b);
}

LRESULT CALLBACK __export BarProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; int i; POINT at; MSG m;
    switch (msg) {
    case WM_PAINT: BeginPaint(w, &p); paint(p.hdc, &p.rcPaint); EndPaint(w, &p); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_ACTIVATE: if (a && !HIWORD(b)) PostMessage(root, WM_VELA, V_FOCUS, (LPARAM)(WORD)w); return 0;
    case WM_COMMAND: command(a); return 0;
    case WM_TIMER: look(); tell_time(0); return 0;
    case WM_VELA:
        if (a == V_START) { start_menu(); return 0; }
        while (PeekMessage(&m, w, WM_VELA, WM_VELA, PM_REMOVE)) if (m.wParam == V_START) { PostMessage(w, WM_VELA, V_START, 0); break; }
        look(); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        at = MAKEPOINT(b);
        if (at.x < START_W + 4) start_menu(); else if ((i = button_at(at)) >= 0) press(i);
        return 0;
    case WM_RBUTTONUP:
        at = MAKEPOINT(b); i = button_at(at); about = i >= 0 ? win[i].h : 0; if (asking) return 0;
        i = menu_track(about ? ID_WINDOW : ID_BAR, at.x, cy_screen - HIGH + 2, 0);
        if (i && !about) { command(i); if ((i == ID_CASCADE || i == ID_TILE || i == ID_ENGLISH || i == ID_SPANISH) && last_active && IsWindow(last_active) && !IsIconic(last_active)) SetActiveWindow(last_active); }     /* back to work */
        else if (i && IsWindow(about)) { if (i == SC_CLOSE || i == SC_MINIMIZE) PostMessage(about, WM_SYSCOMMAND, i, 0); else { show(about); PostMessage(about, WM_SYSCOMMAND, i, 0); } }
        return 0;
    case WM_WININICHANGE: tell_time(1); return 0;
    case WM_CLOSE: return 0;                    /* Alt+F4 while the menu is open */
    case WM_DESTROY:
        KillTimer(w, 1); hook(NULL, 0); resize_big(HIGH);
        if (get_place) for (i = 0; i < nwin; i++) if (IsWindow(win[i].h) && !IsIconic(win[i].h)) { WINDOWPLACEMENT q; q.length = sizeof q; if (get_place(win[i].h, &q)) { q.flags = 0; q.showCmd = SW_SHOWNA; q.ptMinPosition.x = q.ptMinPosition.y = -1; set_place(win[i].h, &q); } }
        ArrangeIconicWindows(GetDesktopWindow()); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, msg, a, b);
}

static int failed(int where) { char s[40]; wsprintf(s, "Vela cannot start (%d).", where); MessageBox(NULL, s, "Vela", MB_OK | MB_ICONEXCLAMATION); return 1; }

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    WNDCLASS c; MSG m; static u16 dots[8] = { 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA, 0x5555, 0xAAAA }; HBITMAP b; char s[8], *p, *cut = 0; static char path[144];
    if (before) { HWND h = FindWindow("VelaBar", NULL); if (h) PostMessage(h, WM_VELA, V_START, 0); return 0; }
    get_place = (void FAR *)GetProcAddress(GetModuleHandle("USER"), "GetWindowPlacement"); set_place = (void FAR *)GetProcAddress(GetModuleHandle("USER"), "SetWindowPlacement"); if (!set_place) get_place = 0;
    inst = me; cx_screen = GetSystemMetrics(SM_CXSCREEN); cy_screen = GetSystemMetrics(SM_CYSCREEN);
    GetPrivateProfileString("Vela", "Language", "en", s, sizeof s, ini); if (s[0] == 'e' && s[1] == 's') lang = SPANISH;
    GetModuleFileName(me, path, sizeof path - 12); for (p = path; *p; p++) if (*p == '\\') cut = p + 1;       /* Windows looks for a DLL in other places */
    if (!cut) cut = path; strcpy(cut, "VELAHOOK.DLL"); dll = LoadLibrary(path);
    if (dll < HINSTANCE_ERROR || !(hook = (VELAHOOK)GetProcAddress(dll, "HookVela"))) { MessageBox(NULL, path, "Vela", MB_OK | MB_ICONEXCLAMATION); return 1; }
    memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.lpfnWndProc = (WNDPROC)BarProc; c.hInstance = me; c.hIcon = LoadIcon(me, "VELA"); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "VelaBar";
    if (!RegisterClass(&c) || !menu_init()) return failed(1);
    c.style = 0; c.lpfnWndProc = (WNDPROC)RootProc; c.lpszClassName = "VelaRoot"; if (!RegisterClass(&c)) return failed(1);
    root = CreateWindow("VelaRoot", "Vela", WS_POPUP, 0, 0, 0, 0, NULL, NULL, me, NULL); if (!root) return failed(2);       /* Alt+Tab passes by the windows of an owner that is not seen */
    plain = CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
    bold = CreateFont(-11, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");
    b = CreateBitmap(8, 8, 1, 1, dots); dither = CreatePatternBrush(b); DeleteObject(b);
    if (!icons_open()) { MessageBox(NULL, text(S_MEMORY), "Vela", MB_OK | MB_ICONEXCLAMATION); icons_close(); return 1; }
    bar = CreateWindowEx(WS_EX_TOPMOST, "VelaBar", "Vela", WS_POPUP, 0, cy_screen - HIGH, cx_screen, HIGH, root, NULL, me, NULL);
    if (!bar) return failed(2);
    if (!desk_open(cy_screen - HIGH)) return failed(3);
    tell_time(1); look(); resize_big(-HIGH); hook(bar, HIGH); SetTimer(bar, 1, 1000, NULL);
    ShowWindow(bar, SW_SHOWNA); UpdateWindow(bar);
    while (GetMessage(&m, NULL, 0, 0)) { TranslateMessage(&m); DispatchMessage(&m); }
    desk_close(); DestroyWindow(root); FreeLibrary(dll); icons_close(); menu_close(); DeleteObject(plain); DeleteObject(bold); DeleteObject(dither);
    return 0;
}
