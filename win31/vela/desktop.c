/* desktop.c - icons on the desktop: shortcuts to programs and documents
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   One window below all the others.  Windows paints its own wallpaper or pattern in it, as it does behind a minimised window.
   The icons stand in cells; they are kept in VELA.INI, each in a line "cell|name|command|directory|file of the icon|index".
   The command is * for the computer, *b for the recycle bin, and ends in \ if it is a folder: the windows of these are those of VELAFILE.
   This window is never the active one: that is "root", which nobody sees and which has the keyboard for it. */
#include "vela.h"
#include <shellapi.h>
#include <commdlg.h>
#include <dos.h>
#include <stdlib.h>
#include "res.h"
#define MAX_DESK 60
#define CELL_W 76
#define CELL_H 72
#define TEXT_W 72
#define BEHIND_ICON 0x27                        /* WM_ICONERASEBKGND: paint what is on the desktop here */

typedef struct { Shortcut s; int cell, lines; HICON icon; u8 sel, own /* icon to destroy */; } Desk;
static Desk FAR *it; static HGLOBAL mem; static int n, cur = -1, cols, rows; static HWND desk, under;
static int mode, ghosts, focus; static POINT from, last;       /* the mouse: */
enum { NONE, PRESSED, DRAGGING, BAND };
static char section[] = "Desktop", ini[] = "VELA.INI", computer[] = "*", bin[] = "*b"; static int bin_was;
#define CHANGED (WM_USER + 40)                  /* from VELAFILE: files have changed */

static int is_folder(char FAR *c) { int n = lstrlen(c); return n && c[n - 1] == '\\'; }
static int is_bin(Shortcut FAR *s) { return s->command[0] == '*' && s->command[1] == 'b'; }
static int bin_full(void)                       /* its list is there only when something is in it */
{
    int d; unsigned a; char p[20]; for (d = 2; d < 26; d++) if (GetDriveType(d) == DRIVE_FIXED) { wsprintf(p, "%c:\\VELABIN\\INDEX", d + 'A'); if (!_dos_getfileattr(p, &a)) return 1; }
    return 0;
}

/* ---- icons ---- */
void name_of(char FAR *to, char FAR *path)       /* C:\WINDOWS\NOTEPAD.EXE: Notepad; C:\A\LETTER.TXT: Letter.txt */
{
    char *p, *base; static char s[128];
    copy(s, path, sizeof s); for (p = base = s; *p; p++) if (*p == '\\' || *p == ':') base = p + 1;
    if (is_program(base)) for (p = base; *p; p++) if (*p == '.') { *p = 0; break; }
    AnsiLower(base); if (*base) *base = (char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)*base);
    copy(to, base, MAX_TEXT);
}

HICON icon_of(Shortcut FAR *s, u8 FAR *own)
{
    static char file[144], prog[144]; int i; HICON h;
    *own = 0;
    if (is_bin(s)) return LoadIcon(inst, (bin_was = bin_full()) != 0 ? "BINFULL" : "BIN");
    if (s->command[0] == '*') return LoadIcon(inst, "COMPUTER");
    if (is_folder(s->command) && !s->icon[0]) return LoadIcon(inst, "FOLDER");
    copy(file, s->icon[0] ? s->icon : s->command, 128); DoEnvironmentSubst(file, sizeof file);
    if (!s->icon[0]) for (i = 0; file[i]; i++) if (file[i] == ' ') file[i] = 0;
    h = ExtractIcon(inst, file, s->index);
    if ((WORD)h == 1 && !s->icon[0] && !is_program(file)) {        /* a document: that of its program */
        prog[0] = 0; h = 0; if ((WORD)FindExecutable(file, s->dir, prog) > 32 && prog[0]) h = ExtractIcon(inst, prog, 0);
        if ((WORD)h <= 1) return LoadIcon(inst, "PAGE");
    }
    if ((WORD)h > 1) { *own = 1; return h; }
    return LoadIcon(inst, is_program(file) ? "DOSPROG" : "PAGE");
}
static void drop_icon(Desk FAR *d) { if (d->icon && d->own) DestroyIcon(d->icon); d->icon = 0; }

/* ---- where they are ---- */
static void place(int cell, int *x, int *y) { *x = cell / rows * CELL_W + 2; *y = cell % rows * CELL_H + 2; }
static void area(int i, RECT *r) { place(it[i].cell, &r->left, &r->top); r->right = r->left + CELL_W; r->bottom = r->top + CELL_H; }
static int at_cell(int cell) { int i; for (i = 0; i < n; i++) if (it[i].cell == cell) return i; return -1; }
static int free_near(int c, int r)              /* the nearest cell without an icon */
{
    int k, best = -1; long d, least = 0x7FFFFFFFL;
    for (k = 0; k < cols * rows; k++) if (at_cell(k) < 0) { long x = k / rows - c, y = k % rows - r; d = x * x + y * y; if (d < least) { least = d; best = k; } }
    return best;
}
static int hit(POINT p)
{
    int i, x, y; for (i = 0; i < n; i++) {
        place(it[i].cell, &x, &y); x = p.x - x; y = p.y - y;
        if (x >= 20 && x < 56 && y >= 2 && y < 40 || x >= 2 && x < 74 && y >= 40 && y < 40 + 13 * it[i].lines) return i;
    }
    return -1;
}

/* ---- the file ---- */
static void save(int i)                         /* item i; from n on: there is none */
{
    char key[8]; static char line[420]; Desk FAR *d = &it[i];
    wsprintf(key, "%d", i + 1);
    if (i < n) wsprintf(line, "%d|%s|%s|%s|%s|%d", d->cell, (LPSTR)d->s.name, (LPSTR)d->s.command, (LPSTR)d->s.dir, (LPSTR)d->s.icon, d->s.index);
    WritePrivateProfileString(section, key, i < n ? (LPSTR)line : (LPSTR)NULL, ini);
}
static void clean(char FAR *s) { for (; *s; s++) if (*s == '|') *s = '/'; }
static int add(Shortcut FAR *s, int c, int r)   /* near that cell; -1: no room */
{
    int cell = free_near(c, r); Desk FAR *d;
    if (n == MAX_DESK || cell < 0) { MessageBeep(0); return -1; }
    d = &it[n]; _fmemset(d, 0, sizeof *d); d->s = *s; clean(d->s.name); clean(d->s.command); clean(d->s.dir); clean(d->s.icon); d->cell = cell; d->lines = 1; return n++;
}
static int number(char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }
static void save_from(int i, int before);
static void load(void)
{
    static char line[420]; static Shortcut s; char key[8], *f[6], *p; int i, k, c, saved = GetPrivateProfileInt(section, "Icons", -1, ini); static char *first[] = { "NOTEPAD.EXE", "WRITE.EXE", "PBRUSH.EXE" }, *names[] = { "Notepad", "Write", "Paintbrush" };
    for (i = 0; i < saved && i < MAX_DESK; i++) {
        wsprintf(key, "%d", i + 1); GetPrivateProfileString(section, key, "", line, sizeof line, ini);
        for (p = line, k = 0; k < 6; k++) { f[k] = p; while (*p && *p != '|') p++; if (*p) *p++ = 0; }
        if (!*f[2]) continue;
        copy(s.name, f[1], sizeof s.name); copy(s.command, f[2], sizeof s.command); copy(s.dir, f[3], sizeof s.dir); copy(s.icon, f[4], sizeof s.icon); s.index = number(f[5]);
        c = number(f[0]); add(&s, c / rows, c % rows);
    }
    if (saved >= 0) {
        if (GetPrivateProfileInt(section, "Bin", 0, ini)) return;
        memset(&s, 0, sizeof s); strcpy(s.command, bin); i = add(&s, 0, rows); if (i >= 0) save_from(i, n);        /* an older list has none */
        WritePrivateProfileString(section, "Bin", "1", ini); return;
    }
    memset(&s, 0, sizeof s); strcpy(s.command, computer); add(&s, 0, 0);        /* the first time */
    for (i = 0; i < 3; i++) {
        OFSTRUCT o; GetWindowsDirectory(line, 100); if (line[strlen(line) - 1] != '\\') strcat(line, "\\"); strcat(line, first[i]);
        if (OpenFile(line, &o, OF_EXIST) == HFILE_ERROR) continue;
        memset(&s, 0, sizeof s); strcpy(s.command, line); strcpy(s.name, names[i]); add(&s, 0, i + 1);
    }
    memset(&s, 0, sizeof s); strcpy(s.command, bin); add(&s, 0, 4); WritePrivateProfileString(section, "Bin", "1", ini);
    for (i = 0; i < n; i++) save(i);
    wsprintf(key, "%d", n); WritePrivateProfileString(section, "Icons", key, ini);
}
static void save_from(int i, int before) { char key[8]; for (; i < n || i < before; i++) save(i); wsprintf(key, "%d", n); WritePrivateProfileString(section, "Icons", key, ini); }

/* ---- drawing ---- */
static void label(HDC dc, int i)                /* one or two lines in the middle, on the colour of the desktop */
{
    Desk FAR *d = &it[i]; char s[MAX_TEXT]; int x, y, k, len, cut = 0, wide; RECT r; COLORREF back = d->sel && !focus ? RGB(128, 128, 128) : GetSysColor(d->sel ? COLOR_HIGHLIGHT : COLOR_BACKGROUND);
    copy(s, d->s.command[0] == '*' && !d->s.name[0] ? (char FAR *)text(is_bin(&d->s) ? S_BIN : S_COMPUTER) : d->s.name, sizeof s); len = strlen(s); place(d->cell, &x, &y);
    SetBkColor(dc, back); SetBkMode(dc, OPAQUE);
    SetTextColor(dc, d->sel ? focus ? GetSysColor(COLOR_HIGHLIGHTTEXT) : 0xFFFFFFL : GetRValue(back) * 3 + GetGValue(back) * 6 + GetBValue(back) > 1280 ? 0 : 0xFFFFFFL);
    d->lines = 1;
    if ((int)LOWORD(GetTextExtent(dc, s, len)) > TEXT_W) {
        for (k = 1; k < len; k++) if (s[k] == ' ' && (int)LOWORD(GetTextExtent(dc, s, k)) <= TEXT_W) cut = k;
        if (!cut) for (cut = len - 1; cut > 1 && (int)LOWORD(GetTextExtent(dc, s, cut)) > TEXT_W; cut--) ;
        d->lines = 2;
    }
    for (k = 0; k < d->lines; k++) {
        char *p = k ? s + cut : s; int c;
        while (k && *p == ' ') p++;
        c = k || !cut ? strlen(p) : cut; wide = LOWORD(GetTextExtent(dc, p, c)); if (wide > TEXT_W) wide = TEXT_W;
        r.left = x + (CELL_W - wide) / 2 - 2; r.right = r.left + wide + 4; r.top = y + 40 + 13 * k; r.bottom = r.top + 13;
        ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); if (!k && cut) p[cut] = 0; draw_text(dc, p, r.left + 2, r.top, TEXT_W); if (!k && cut) p[cut] = ' ';
    }
}
static void relabel(int i) { HDC dc = GetDC(desk); HFONT f = SelectObject(dc, plain); label(dc, i); SelectObject(dc, f); ReleaseDC(desk, dc); }
static void refresh(int i) { RECT r; area(i, &r); InvalidateRect(desk, &r, TRUE); }

static void paint(HDC dc, RECT *what)
{
    int i, x, y; RECT r, c; HFONT f = SelectObject(dc, plain);
    for (i = 0; i < n; i++) {
        area(i, &r); if (!IntersectRect(&c, &r, what)) continue;
        if (!it[i].icon) it[i].icon = icon_of(&it[i].s, &it[i].own);
        place(it[i].cell, &x, &y); DrawIcon(dc, x + 22, y + 4, it[i].icon); label(dc, i);
    }
    SelectObject(dc, f);
}

/* ---- selected ---- */
static void mark(int i, int on) { if (it[i].sel != on) { it[i].sel = on; relabel(i); } }
static void only(int i) { int k; for (k = 0; k < n; k++) mark(k, k == i); if (i >= 0) cur = i; }
static int selected(void) { int k, c = 0; for (k = 0; k < n; k++) c += it[k].sel; return c; }
void desk_focus(int on) { int i; if (focus == on) return; focus = on; if (desk) for (i = 0; i < n; i++) if (it[i].sel) relabel(i); }     /* selected without the keyboard: grey */

static void band(RECT *r) { r->left = min(from.x, last.x); r->right = max(from.x, last.x) + 1; r->top = min(from.y, last.y); r->bottom = max(from.y, last.y) + 1; }
static void outline(void)                       /* draws what follows the mouse, or takes it away */
{
    HDC dc; int i, x, y; RECT r;
    if (mode != DRAGGING && mode != BAND) return;
    dc = GetDC(desk); ghosts = !ghosts;
    if (mode == BAND) { band(&r); DrawFocusRect(dc, &r); }
    else for (i = 0; i < n; i++) if (it[i].sel) {
        place(it[i].cell, &x, &y); x += last.x - from.x; y += last.y - from.y;
        SetRect(&r, x + 22, y + 4, x + 54, y + 36); DrawFocusRect(dc, &r); SetRect(&r, x + 8, y + 40, x + CELL_W - 8, y + 53); DrawFocusRect(dc, &r);
    }
    ReleaseDC(desk, dc);
}

static int cell_of(int v, int size, int most) { v = (v - 2 + size / 2) / size; return v < 0 ? 0 : v >= most ? most - 1 : v; }
static void drop(void)                          /* the selected ones have been moved */
{
    static int was[MAX_DESK]; int i, x, y, dx = last.x - from.x, dy = last.y - from.y;
    for (i = 0; i < n; i++) { was[i] = it[i].cell; if (it[i].sel) { refresh(i); it[i].cell = -1; } }
    for (i = 0; i < n; i++) if (it[i].sel) { place(was[i], &x, &y); x += dx; y += dy; it[i].cell = free_near(x < 0 ? 0 : cell_of(x, CELL_W, cols), y < 0 ? 0 : cell_of(y, CELL_H, rows)); refresh(i); }
    for (i = 0; i < n; i++) if (it[i].cell != was[i]) save(i);
}

static void stop(int finish)
{
    int i, m = mode; RECT r, b, c;
    if (ghosts) outline();
    mode = NONE; ReleaseCapture();
    if (!finish) return;
    if (m == DRAGGING) drop();
    if (m == BAND) { band(&b); for (i = 0; i < n; i++) { area(i, &r); r.left += 20; r.right -= 20; r.top += 4; r.bottom = r.top + 36 + 13 * it[i].lines; if (IntersectRect(&c, &r, &b)) { mark(i, 1); cur = i; } } }
}

/* ---- what can be done with them ---- */
static void open(int i)
{
    static Shortcut s; if (i < 0) return;
    s = it[i].s; if (s.command[0] == '*') files_window(is_bin(&s) ? "/b" : "/c"); else if (is_folder(s.command)) files_window(s.command); else run_shortcut(&s, SW_SHOWNORMAL, 0);
}
static void open_selected(void) { int i; static u8 which[MAX_DESK]; for (i = 0; i < n; i++) which[i] = it[i].sel; for (i = 0; i < n; i++) if (which[i]) open(i); }

static void sort(void)                          /* the computer first, then the bin, then by name */
{
    int i, k, c; static u8 order[MAX_DESK];
    for (i = 0; i < n; i++) {
        for (k = i; k; k--) { Shortcut FAR *a = &it[order[k - 1]].s, FAR *b = &it[i].s; if (a->command[0] == '*' && !(b->command[0] == '*' && !b->command[1]) || b->command[0] != '*' && lstrcmpi(a->name, b->name) <= 0) break; order[k] = order[k - 1]; }
        order[k] = i;
    }
    for (c = 0; c < n; c++) { i = order[c]; if (it[i].cell != c) { refresh(i); it[i].cell = c; refresh(i); save(i); } }
}

static void remove_selected(void)
{
    static char msg[160]; int i, k, before = n, many = 0, one = -1;
    for (i = 0; i < n; i++) if (it[i].sel && it[i].s.command[0] != '*') { many++; one = i; }
    if (!many) return;
    if (many == 1) wsprintf(msg, text(S_REMOVE_ONE), (LPSTR)it[one].s.name); else wsprintf(msg, text(S_REMOVE_MANY), many);
    if (say(msg, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    for (i = k = 0; i < n; i++) if (it[i].sel && it[i].s.command[0] != '*') { refresh(i); drop_icon(&it[i]); } else { if (k != i) it[k] = it[i]; k++; }
    n = k; cur = -1; save_from(0, before);
}

/* ---- the dialog for one of them ---- */
static Shortcut edited; static HICON shown; static u8 shown_own;
static void show_icon(HWND d)
{
    RECT r; static char file[144]; HICON next;
    GetDlgItemText(d, ID_PROG, edited.command, sizeof edited.command); GetDlgItemText(d, ID_ICON, edited.icon, sizeof edited.icon); GetDlgItemText(d, ID_DIR, edited.dir, sizeof edited.dir);
    if (shown && shown_own) DestroyIcon(shown);
    shown = edited.command[0] || edited.icon[0] ? icon_of(&edited, &shown_own) : 0;
    copy(file, edited.icon[0] ? edited.icon : (char FAR *)first_word(edited.command), 128); DoEnvironmentSubst(file, sizeof file); next = shown_own ? ExtractIcon(inst, file, edited.index + 1) : 0;     /* is there another?  Asked how many there are, Windows loses a little memory each time */
    EnableWindow(GetDlgItem(d, ID_PREV), edited.index > 0); EnableWindow(GetDlgItem(d, ID_NEXT), (WORD)next > 1); if ((WORD)next > 1) DestroyIcon(next);
    GetWindowRect(GetDlgItem(d, ID_PIC), &r); ScreenToClient(d, (POINT *)&r.left); ScreenToClient(d, (POINT *)&r.right); InvalidateRect(d, &r, TRUE);
}
static int browse(HWND d, int id, int filter)
{
    static OPENFILENAME o; static char name[128], what[80]; char *p; memset(&o, 0, sizeof o); name[0] = 0; strcpy(what, text(filter)); for (p = what; *p; p++) if (*p == '|') *p = 0;
    o.lStructSize = sizeof o; o.hwndOwner = d; o.lpstrFilter = what; o.lpstrFile = name; o.nMaxFile = sizeof name; o.Flags = OFN_HIDEREADONLY | OFN_FILEMUSTEXIST;
    if (!GetOpenFileName(&o)) return 0;
    SetDlgItemText(d, id, name); edited.index = 0;
    if (id == ID_PROG) {
        char old[4]; if (!GetDlgItemText(d, ID_NAME, old, sizeof old)) { name_of(edited.name, name); SetDlgItemText(d, ID_NAME, edited.name); }
        name[o.nFileOffset > 3 ? o.nFileOffset - 1 : o.nFileOffset] = 0; SetDlgItemText(d, ID_DIR, name);
    }
    show_icon(d); return 1;
}
BOOL CALLBACK __export ItemProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    PAINTSTRUCT p; RECT r;
    switch (msg) {
    case WM_INITDIALOG:
        put_dialog(d, 1); SetDlgItemText(d, ID_NAME, edited.name); SetDlgItemText(d, ID_PROG, edited.command); SetDlgItemText(d, ID_DIR, edited.dir); SetDlgItemText(d, ID_ICON, edited.icon);
        SendDlgItemMessage(d, ID_NAME, EM_LIMITTEXT, sizeof edited.name - 1, 0); SendDlgItemMessage(d, ID_PROG, EM_LIMITTEXT, sizeof edited.command - 1, 0);
        SendDlgItemMessage(d, ID_DIR, EM_LIMITTEXT, sizeof edited.dir - 1, 0); SendDlgItemMessage(d, ID_ICON, EM_LIMITTEXT, sizeof edited.icon - 1, 0);
        show_icon(d); return TRUE;
    case WM_PAINT:
        BeginPaint(d, &p); if (shown) { GetWindowRect(GetDlgItem(d, ID_PIC), &r); ScreenToClient(d, (POINT *)&r.left); DrawIcon(p.hdc, r.left, r.top, shown); } EndPaint(d, &p); return TRUE;
    case WM_COMMAND:
        switch (w) {
        case ID_BROWSE: browse(d, ID_PROG, S_FILTER); return TRUE;
        case ID_BROWSE_ICON: browse(d, ID_ICON, S_FILTER_ICON); return TRUE;
        case ID_PREV: case ID_NEXT: edited.index += w == ID_NEXT ? 1 : -1; show_icon(d); if (!IsWindowEnabled(GetDlgItem(d, w))) SetFocus(GetDlgItem(d, IDOK)); return TRUE;
        case ID_ICON: case ID_PROG: if (HIWORD(l) == EN_CHANGE) SetProp(d, "Changed", (HANDLE)1); else if (HIWORD(l) == EN_KILLFOCUS && RemoveProp(d, "Changed")) { if (w == ID_ICON) edited.index = 0; show_icon(d); } return TRUE;
        case IDOK:
            GetDlgItemText(d, ID_PROG, edited.command, sizeof edited.command); if (!edited.command[0]) { MessageBeep(0); SetFocus(GetDlgItem(d, ID_PROG)); return TRUE; }
            GetDlgItemText(d, ID_NAME, edited.name, sizeof edited.name); if (!edited.name[0]) name_of(edited.name, edited.command);
            GetDlgItemText(d, ID_DIR, edited.dir, sizeof edited.dir); GetDlgItemText(d, ID_ICON, edited.icon, sizeof edited.icon);     /* fall through */
        case IDCANCEL: RemoveProp(d, "Changed"); if (shown && shown_own) DestroyIcon(shown); shown = 0; EndDialog(d, w == IDOK); return TRUE;
        }
    }
    return FALSE;
}
static void properties(int i)
{
    if (i < 0 || it[i].s.command[0] == '*') return;
    edited = it[i].s; if (!dialog(D_ITEM, ItemProc)) return;
    clean(edited.name); clean(edited.command); clean(edited.dir); clean(edited.icon); drop_icon(&it[i]); it[i].s = edited; refresh(i); save(i);
}
BOOL shortcut_dialog(Shortcut *s) { edited = *s; if (!dialog(D_ITEM, ItemProc)) return FALSE; *s = edited; return TRUE; }
static void new_one(POINT p) { int i; memset(&edited, 0, sizeof edited); if (dialog(D_ITEM, ItemProc) && (i = add(&edited, (p.x - 2) / CELL_W, (p.y - 2) / CELL_H)) >= 0) { refresh(i); only(i); save_from(i, n); } }
void desk_add(Shortcut FAR *s) { int i = add(s, 0, 0); if (i >= 0) { refresh(i); save_from(i, n); } }

/* ---- the menus, the mouse, the keys ---- */
void desk_menu(Menu *m, int id)
{
    int one = selected() == 1, own = cur >= 0 && it[cur].s.command[0] == '*';
    if (id == ID_FIXED) { menu_add(m, text(S_OPEN), -1, ID_OPEN, 0); if (is_bin(&it[cur].s)) menu_add(m, text(S_EMPTY_BIN), -1, ID_EMPTY_BIN, bin_full() ? 0 : M_GREY); return; }
    if (id == ID_DESK) { menu_add(m, text(S_ARRANGE), -1, ID_ARRANGE, 0); menu_add(m, text(S_NEW), -1, ID_NEW, 0); menu_add(m, "", -1, 0, M_LINE); menu_add(m, text(S_BACKGROUND), -1, ID_BACKGROUND, 0); return; }
    menu_add(m, text(S_OPEN), -1, ID_OPEN, 0); menu_add(m, "", -1, 0, M_LINE); menu_add(m, text(S_REMOVE), -1, ID_REMOVE, one && own ? M_GREY : 0); menu_add(m, text(S_PROPERTIES), -1, ID_PROPERTIES, one && !own ? 0 : M_GREY);
}
static void popup(int id, POINT p)
{
    if (id == ID_ICONS && selected() == 1 && it[cur].s.command[0] == '*') id = ID_FIXED;
    switch (menu_track(id, p.x, p.y, 1)) {
    case ID_EMPTY_BIN: files_window("/e"); break;
    case ID_ARRANGE: sort(); break;
    case ID_NEW: new_one(p); break;
    case ID_BACKGROUND: background(); break;
    case ID_OPEN: open_selected(); break;
    case ID_REMOVE: remove_selected(); break;
    case ID_PROPERTIES: properties(cur); break;
    }
}

static void move(int dc, int dr)                /* to the nearest one on that side */
{
    int i, best = -1, least = 32767, c, r;
    if (!n) return;
    if (cur < 0) { for (i = 0; i < n; i++) if (best < 0 || it[i].cell < it[best].cell) best = i; only(best); return; }
    for (i = 0; i < n; i++) {
        c = it[i].cell / rows - it[cur].cell / rows; r = it[i].cell % rows - it[cur].cell % rows;
        if (dr) { int t = c; c = r; r = t; }
        c *= dc + dr; if (c <= 0) continue;
        if (r < 0) r = -r;
        if (c + 3 * r < least) { least = c + 3 * r; best = i; }
    }
    if (best >= 0) only(best);
}
void desk_key(UINT msg, WPARAM k)
{
    int i, j; POINT p;
    if (mode != NONE) { if (msg == WM_KEYDOWN && k == VK_ESCAPE) stop(0); return; }
    if (msg == WM_CHAR) {                       /* the next one that begins with it */
        char want = (char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)k);
        if (k > ' ') for (j = 1; j <= n; j++) { i = (cur + j + n) % n; if ((char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)it[i].s.name[0]) == want) { only(i); break; } }
        return;
    }
    switch (k) {
    case VK_LEFT: move(-1, 0); break;
    case VK_RIGHT: move(1, 0); break;
    case VK_UP: move(0, -1); break;
    case VK_DOWN: move(0, 1); break;
    case VK_HOME: cur = -1; move(0, 1); break;
    case VK_ESCAPE: only(-1); break;
    case VK_RETURN: if (GetKeyState(VK_MENU) < 0) properties(selected() == 1 ? cur : -1); else open_selected(); break;
    case VK_F2: properties(selected() == 1 ? cur : -1); break;
    case VK_F3: find_window(); break;
    case VK_DELETE: remove_selected(); break;
    case VK_F10: if (GetKeyState(VK_SHIFT) < 0) { if (selected()) { place(it[cur].cell, &p.x, &p.y); p.x += 40; p.y += 24; popup(ID_ICONS, p); } else { p.x = p.y = 0; popup(ID_DESK, p); } } break;
    }
}

static void files(HDROP h)                      /* from a file window or File Manager: on a program, it opens them; into a folder or the bin; else new icons */
{
    int i, k, many = DragQueryFile(h, 0xFFFF, NULL, 0), on; POINT p; static char name[128], oem[128]; static Shortcut s; unsigned kind; char *q, *cut;
    DragQueryPoint(h, &p); on = hit(p);
    if (on >= 0 && (is_bin(&it[on].s) || is_folder(it[on].s.command))) {        /* the file program does it, and frees them */
        static char line[90]; if (is_bin(&it[on].s)) wsprintf(line, "/d %x", (WORD)h); else wsprintf(line, "/i %x %s", (WORD)h, (LPSTR)it[on].s.command);
        files_window(line); return;
    }
    if (on >= 0 && !is_program(first_word(it[on].s.command))) on = -1;
    for (i = 0; i < many; i++) {
        DragQueryFile(h, i, name, sizeof name); AnsiToOem(name, oem); if (strlen(name) > 3 && _dos_getfileattr(oem, &kind)) { MessageBeep(0); continue; } if (strlen(name) <= 3) kind = _A_SUBDIR;
        if (on >= 0 && it[on].s.command[0] != '*' && !(kind & _A_SUBDIR)) { static char line[260]; if (lstrlen(it[on].s.command) + strlen(name) < 190) { wsprintf(line, "%s %s", (LPSTR)it[on].s.command, (LPSTR)name); run(line, it[on].s.dir, SW_SHOWNORMAL); } continue; }
        memset(&s, 0, sizeof s); strcpy(s.command, name); name_of(s.name, name); if (kind & _A_SUBDIR) { if (!is_folder(s.command)) strcat(s.command, "\\"); if (!s.name[0]) strcpy(s.name, name); }
        for (q = cut = name; *q; q++) if (*q == '\\') cut = q;
        if (cut > name && !(kind & _A_SUBDIR)) { cut[cut - name == 2] = 0; copy(s.dir, name, sizeof s.dir); }
        k = add(&s, (p.x - 2) / CELL_W, (p.y - 2) / CELL_H); if (k < 0) break;
        refresh(k); save_from(k, n);
    }
    DragFinish(h);
}

LRESULT CALLBACK __export DeskProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; int i, had; POINT at = MAKEPOINT(b);
    if ((msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_LBUTTONDBLCLK || msg == WM_RBUTTONUP) && !IsWindowEnabled(bar)) { if (msg != WM_RBUTTONUP) MessageBeep(0); return 0; }     /* a message of ours is open */
    switch (msg) {
    case WM_ERASEBKGND: DefWindowProc(w, BEHIND_ICON, a, 0); return 1;
    case WM_PAINT: had = ghosts; if (had) outline(); BeginPaint(w, &p); paint(p.hdc, &p.rcPaint); EndPaint(w, &p); if (had) outline(); return 0;
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_WINDOWPOSCHANGING: if (!(((WINDOWPOS FAR *)b)->flags & SWP_NOZORDER)) ((WINDOWPOS FAR *)b)->hwndInsertAfter = HWND_BOTTOM; return 0;
    case WM_ACTIVATE: if (a) PostMessage(root, WM_VELA, V_FOCUS, (LPARAM)(WORD)w); return 0;     /* Windows chose it because there was no other */
    case WM_SYSCOLORCHANGE: case WM_WININICHANGE: InvalidateRect(w, NULL, TRUE); return 0;
    case CHANGED: if (bin_full() != bin_was) for (i = 0; i < n; i++) if (is_bin(&it[i].s)) { drop_icon(&it[i]); refresh(i); } return 0;
    case WM_CLOSE: return 0;
    case WM_DROPFILES: files((HDROP)a); return 0;
    case WM_LBUTTONDOWN:
        take_focus(); i = hit(at); from = last = at;
        if (a & MK_CONTROL) { if (i >= 0) { mark(i, !it[i].sel); cur = i; if (!it[i].sel) return 0; } }
        else if (i < 0 || !it[i].sel) only(i);
        else cur = i;
        mode = i < 0 ? BAND : PRESSED; SetCapture(w); return 0;
    case WM_MOUSEMOVE:
        if (mode == NONE) return 0;
        if (!(a & MK_LBUTTON)) { stop(0); return 0; }
        if (mode == PRESSED && abs(at.x - from.x) < 5 && abs(at.y - from.y) < 5) return 0;
        if (at.x == last.x && at.y == last.y) return 0;
        if (ghosts) outline();
        if (mode == PRESSED) mode = DRAGGING;
        last = at; outline(); return 0;
    case WM_LBUTTONUP:
        if (mode == PRESSED && !(a & MK_CONTROL)) only(cur);
        if (mode != NONE) { if (ghosts) outline(); if (mode != PRESSED) last = at; stop(1); }
        return 0;
    case WM_LBUTTONDBLCLK: stop(0); if ((i = hit(at)) >= 0) { only(i); open(i); } return 0;
    case WM_RBUTTONDOWN: if (mode != NONE) stop(0); take_focus(); i = hit(at); if (i < 0 || !it[i].sel) only(i); else cur = i; return 0;
    case WM_RBUTTONUP: if (mode == NONE) popup(selected() ? ID_ICONS : ID_DESK, at); return 0;
    }
    return DefWindowProc(w, msg, a, b);
}

void desk_down(void)                            /* below all that can be seen; Windows puts new minimised windows there too */
{
    HWND h; if (!desk) return;
    for (h = GetWindow(desk, GW_HWNDLAST); h && h != desk && !IsWindowVisible(h); h = GetWindow(h, GW_HWNDPREV)) ;
    if (h != desk) SetWindowPos(desk, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
void desk_words(void) { int i; for (i = 0; i < n; i++) if (it[i].s.command[0] == '*') refresh(i); }

BOOL desk_open(int high)
{
    WNDCLASS c; memset(&c, 0, sizeof c); cols = cx_screen / CELL_W; rows = high / CELL_H; if (cols * rows > MAX_DESK) cols = MAX_DESK / rows;
    c.style = CS_DBLCLKS; c.lpfnWndProc = (WNDPROC)DeskProc; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "VelaDesk";
    if (!(mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (long)MAX_DESK * sizeof(Desk))) || !RegisterClass(&c)) return FALSE;
    it = (Desk FAR *)GlobalLock(mem); load();
    under = CreateWindow("VelaRoot", "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, inst, NULL);         /* with an owner that is not seen, Alt+Tab passes it by */
    desk = CreateWindow("VelaDesk", "", WS_POPUP | WS_CLIPSIBLINGS, 0, 0, cx_screen, high, under, NULL, inst, NULL);
    if (!desk) return FALSE;
    DragAcceptFiles(desk, TRUE); SetWindowPos(desk, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); return TRUE;
}
void desk_close(void) { int i; if (desk) DestroyWindow(desk); desk = 0; if (under) DestroyWindow(under); if (it) { for (i = 0; i < n; i++) drop_icon(&it[i]); GlobalUnlock(mem); } if (mem) GlobalFree(mem); }
