/* find.c - VELAFIND.EXE [folder]: looks for files by name, by the text in them, or both
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   The search goes on in small steps while there are no messages, so that this window and the other programs can be used meanwhile.
   Each level of folders keeps the state of its own search, as DOS wants it.  Names are in the letters of DOS, the text is looked for in both. */
#include "../files/files.h"
#include "res.h"
#include <dos.h>
#include <stdlib.h>
#define MAX_HITS 2000
#define MAX_DIRS 900
#define DEEP 33                                 /* a path of 66 letters has no more folders */
#define CHUNK 4096
#define MOST_WORDS 60
#define ROW 17

HWND frame, tree, list, address; char here[MAXP]; int view, sort_by, sort_down, hidden, early, busy, in_tree;   /* dos.c shares some of them */
static char ini[] = "VELA.INI";
typedef struct { char name[13]; u8 attr; u32 size; u16 date, time, dir; } Hit;
static Hit FAR *hits; static char (FAR *dirs)[DOS_MAX + 2]; static HGLOBAL mem1, mem2; static int nhits, ndirs, order[MAX_HITS], sorted = -1, down;
static struct { struct find_t f; int len, fresh; } lev[DEEP]; static int depth = -1, sub, searching, many;
static char dir[MAXP]; static char names[128], *pats[16]; static int npats;
static u8 words[MOST_WORDS + 1], fold[2][256], first[256]; static int nwords;       /* fold: capitals, of the letters of Windows and of DOS */
static int file = -1, have; static u8 buf[CHUNK + MOST_WORDS]; static struct find_t in_file; static DWORD told;
static WNDPROC list_was;

int say(char *what, int kind) { return MessageBox(frame, what, "Vela", kind); }
static void show(char *s) { SetDlgItemText(frame, ID_STATUS, s); }

/* ---- names ---- */
static int wild(char *p, char *s)
{
    for (; *p; p++, s++) {
        if (*p == '*') { while (*p == '*') p++; if (!*p) return 1; for (; *s; s++) if (wild(p, s)) return 1; return 0; }
        if (!*s || *p != '?' && *p != *s) return 0;
    }
    return !*s;
}
static int named(char *s)
{
    int i, n; char *p; static char t[128]; if (!npats) return 1;
    for (i = 0; i < npats; i++) {
        p = pats[i]; if (!strpbrk(p, "*?")) { if (strstr(s, p)) return 1; continue; }
        if (wild(p, s)) return 1;
        n = strlen(p); if (n > 2 && !strcmp(p + n - 2, ".*") && !strchr(s, '.')) { strcpy(t, p); t[n - 2] = 0; if (wild(t, s)) return 1; }        /* for DOS a name without an ending has an empty one */
    }
    return 0;
}

/* ---- what was found ---- */
static void count_text(int id) { static char s[80]; if (nhits == 1 && id == S_FOUND) id = S_ONE; wsprintf(s, text(!nhits && id == S_FOUND ? S_NOTHING : id), nhits); show(s); }
static void add(struct find_t *f)
{
    Hit FAR *h;
    if (!ndirs || _fstrcmp(dirs[ndirs - 1], dir)) { if (ndirs == MAX_DIRS) { many = 1; return; } _fstrcpy(dirs[ndirs++], dir); }
    if (nhits == MAX_HITS) { many = 1; return; }
    h = &hits[nhits]; _fstrcpy(h->name, f->name); h->attr = f->attrib; h->size = f->size; h->date = f->wr_date; h->time = f->wr_time; h->dir = ndirs - 1;
    order[nhits] = nhits; nhits++; SendMessage(list, LB_ADDSTRING, 0, 0);
}
static int before_it(int a, int b)              /* in the order of the column */
{
    Hit FAR *x = &hits[a], FAR *y = &hits[b]; int r = 0;
    if (sorted == 1) r = x->dir == y->dir ? 0 : _fstrcmp(dirs[x->dir], dirs[y->dir]);
    else if (sorted == 2) r = x->size < y->size ? -1 : x->size > y->size;
    else if (sorted == 3) r = x->date != y->date ? x->date < y->date ? -1 : 1 : x->time < y->time ? -1 : x->time > y->time;
    if (down) r = -r;
    if (!r) { r = _fstrcmp(x->name, y->name); if (down && !sorted) r = -r; }
    return r ? r < 0 : a < b;
}
static void sort(void)
{
    int gap, i, k, v, cur = (int)SendMessage(list, LB_GETCURSEL, 0, 0), was = cur >= 0 ? order[cur] : -1; if (sorted < 0) return;
    for (gap = 1; gap < nhits / 3; gap = gap * 3 + 1) ;
    for (; gap; gap /= 3) for (i = gap; i < nhits; i++) { v = order[i]; for (k = i; k >= gap && before_it(v, order[k - gap]); k -= gap) order[k] = order[k - gap]; order[k] = v; }
    for (i = 0; was >= 0 && i < nhits; i++) if (order[i] == was) { SendMessage(list, LB_SETCURSEL, i, 0); break; }
    InvalidateRect(list, NULL, TRUE);
}
static int hit_path(char *p)                    /* of the chosen one: its number */
{
    static char d[MAXP]; int i = (int)SendMessage(list, LB_GETCURSEL, 0, 0); if (i < 0 || i >= nhits) return -1;
    i = order[i]; copy(d, dirs[hits[i].dir], sizeof d); join(p, d, hits[i].name); return i;
}

/* ---- the search ---- */
static void buttons(void)
{
    int on = SendMessage(list, LB_GETCURSEL, 0, 0) >= 0; SetDlgItemText(frame, IDOK, text(searching ? S_STOP : S_NOW));
    EnableWindow(GetDlgItem(frame, ID_OPEN_IT), on); EnableWindow(GetDlgItem(frame, ID_OPEN_FOLDER), on);
}
static void finish(int id) { if (file >= 0) _dos_close(file); file = -1; depth = -1; searching = 0; sort(); buttons(); count_text(many ? S_MANY : id); }
static int in_text(int n)                       /* n bytes of buf */
{
    u8 *p, *e; int i, k; if (n < nwords) return 0;
    for (p = buf, e = buf + n - nwords; p <= e; p++) if (first[*p]) for (k = 0; k < 2; k++) { for (i = 0; i < nwords && fold[k][p[i]] == words[i]; i++) ; if (i == nwords) return 1; }
    return 0;
}
static void read_on(void)                       /* the next piece of the file; pieces overlap, for words across the edge */
{
    unsigned n = 0; int all, yes;
    if (_dos_read(file, buf + have, CHUNK, &n)) n = 0;
    all = have + n; yes = in_text(all);
    if (yes || n < CHUNK) { _dos_close(file); file = -1; have = 0; if (yes) add(&in_file); return; }
    have = nwords - 1; memmove(buf, buf + all - have, have);
}
static void step(void)
{
    static char p[MAXP + 16], s[MAXP + 60], t[MAXP]; int k, r; struct find_t *f;
    if (file >= 0) { read_on(); if (many) finish(S_FOUND); return; }
    for (k = 0; k < 10; k++) {
        if (depth < 0 || many) { finish(S_FOUND); return; }
        f = &lev[depth].f;
        if (lev[depth].fresh) { join(p, dir, "*.*"); r = _dos_findfirst(p, ALL_FILES, f); } else r = _dos_findnext(f);
        if (r) {
            if (!depth && lev[0].fresh && (r = why()) != 18 && r != 2) { finish(S_FOUND); wsprintf(s, text(S_NO_DISK), (LPSTR)(p[2] = 0, p)); say(s, MB_OK | MB_ICONEXCLAMATION); return; }
            if (--depth >= 0) dir[lev[depth].len] = 0;
            continue;
        }
        lev[depth].fresh = 0; if (f->name[0] == '.' || f->attrib & (_A_HIDDEN | _A_SYSTEM) && !hidden || f->attrib & _A_VOLID) continue;
        r = named(f->name);
        if (f->attrib & _A_SUBDIR) {
            if (r && !nwords) add(f);
            if (!sub || depth + 1 >= DEEP || strlen(dir) + strlen(f->name) + 1 > DOS_MAX || strlen(dir) == 3 && !strcmp(f->name, BIN_DIR)) continue;
            lev[depth].len = strlen(dir); join(dir, dir, f->name); lev[++depth].fresh = 1;
            if (GetTickCount() - told > 300) { told = GetTickCount(); show_path(t, dir); wsprintf(s, text(S_SEARCHING), (LPSTR)t); show(s); }
        } else if (r) {
            if (!nwords) { add(f); continue; }
            join(p, dir, f->name); have = 0; if (f->size < nwords || _dos_open(p, 0x40, &file)) { file = -1; continue; }       /* read, others may write */
            in_file = *f; return;
        }
    }
}
static void clear(void) { SendMessage(list, LB_RESETCONTENT, 0, 0); nhits = ndirs = many = 0; sorted = -1; down = 0; InvalidateRect(GetDlgItem(frame, ID_HEAD), NULL, FALSE); }
static void fields(void)                        /* the names, apart; the words, in capitals */
{
    char *p; int i; u8 c;
    GetDlgItemText(frame, ID_NAMED, names, sizeof names); AnsiUpper(names); AnsiToOem(names, names); npats = 0;
    for (p = strtok(names, " ,;"); p && npats < 16; p = strtok(NULL, " ,;")) pats[npats++] = p;
    GetDlgItemText(frame, ID_WORDS, (char *)words, sizeof words); AnsiUpper((char *)words); nwords = strlen((char *)words); memset(first, 0, sizeof first);
    for (i = 0; i < 256; i++) {
        fold[0][i] = i < 32 ? i : (u8)(WORD)(DWORD)AnsiUpper((LPSTR)(DWORD)i); c = i; if (i >= 32) OemToAnsiBuff((LPSTR)&c, (LPSTR)&c, 1); fold[1][i] = i < 32 ? i : (u8)(WORD)(DWORD)AnsiUpper((LPSTR)(DWORD)c);
        if (nwords && (fold[0][i] == words[0] || fold[1][i] == words[0])) first[i] = 1;
    }
}
static void begin(void)
{
    static char s[MAXP], t[MAXP + 60]; char *p = s; int n; unsigned a;
    GetDlgItemText(frame, ID_WHERE, s, MAXP - 4); while (*p == ' ') p++; memmove(s, p, strlen(p) + 1); AnsiUpper(s); AnsiToOem(s, s);
    n = strlen(s); while (n && s[n - 1] == ' ') s[--n] = 0;
    if (n == 2 && s[1] == ':') strcpy(s + 2, "\\"); else while (n > 3 && s[n - 1] == '\\') s[--n] = 0;
    if (s[0] < 'A' || s[0] > 'Z' || s[1] != ':' || s[2] != '\\' || strlen(s) > DOS_MAX || !drive_kind(s[0] - 'A') || strlen(s) > 3 && (_dos_getfileattr(s, &a) || !(a & _A_SUBDIR))) {
        OemToAnsi(s, s); wsprintf(t, text(S_NOT_FOUND), (LPSTR)s); say(t, MB_OK | MB_ICONEXCLAMATION); SetFocus(GetDlgItem(frame, ID_WHERE)); return;
    }
    fields(); clear(); strcpy(dir, s); sub = IsDlgButtonChecked(frame, ID_SUB); depth = 0; lev[0].fresh = 1; searching = 1; told = GetTickCount(); show_path(s, dir); wsprintf(t, text(S_SEARCHING), (LPSTR)s); show(t); buttons();
}

/* ---- to open them ---- */
static void files_window(char *with, char *p)
{
    static char line[2 * MAXP + 80]; char *q, *cut = line; GetModuleFileName(inst, line, 128); for (q = line; *q; q++) if (*q == '\\') cut = q + 1;
    strcpy(cut, "VELAFILE.EXE"); strcat(line, with); OemToAnsi(p, line + strlen(line));
    if (WinExec(line, SW_SHOWNORMAL) < 32) { static char s[80]; wsprintf(s, text(S_NOT_FOUND), (LPSTR)"VELAFILE.EXE"); say(s, MB_OK | MB_ICONEXCLAMATION); }
}
static void open_it(int folder)
{
    static char p[MAXP + 16]; int i = hit_path(p); if (i < 0) { MessageBeep(0); return; }
    if (folder) files_window(" /s ", p); else if (hits[i].attr & _A_SUBDIR) files_window(" ", p); else launch(p, 0);
}

/* ---- the window ---- */
static int title[] = { S_NAME, S_FOLDER, S_SIZE, S_DATE };
static int column(int i, int w) { int x[5]; x[0] = 0; x[1] = 122; x[4] = w; x[3] = w - 112; x[2] = x[3] - 66; return x[i]; }
static int list_width(void) { RECT r; GetWindowRect(list, &r); return r.right - r.left - GetSystemMetrics(SM_CXVSCROLL) - 1; }
static void draw_head(DRAWITEMSTRUCT FAR *d)
{
    int i, x, w = list_width(), h = d->rcItem.bottom; HFONT f = SelectObject(d->hDC, plain); paint_line(d->hDC, 0, 0, d->rcItem.right, h, LTGRAY_BRUSH); SetBkMode(d->hDC, TRANSPARENT); SetTextColor(d->hDC, 0);
    for (i = 0; i < 4; i++) { x = column(i, w); draw_box(d->hDC, x, 0, (i == 3 ? d->rcItem.right : column(i + 1, w)) - x, h, 0); draw_text(d->hDC, text(title[i]), x + 6, (h - 13) / 2, column(i + 1, w) - x - 10); }
    SelectObject(d->hDC, f);
}
static void draw_hit(DRAWITEMSTRUCT FAR *d)
{
    static char s[MAXP + 16], t[MAXP]; Hit FAR *h; int on = d->itemState & ODS_SELECTED, w = list_width(), y = d->rcItem.top; HBRUSH b; HFONT f; HDC dc = d->hDC;
    if (d->itemID == 0xFFFF || (int)d->itemID >= nhits) { if (d->itemState & ODS_FOCUS) DrawFocusRect(dc, &d->rcItem); return; }
    h = &hits[order[d->itemID]]; b = CreateSolidBrush(GetSysColor(on ? COLOR_HIGHLIGHT : COLOR_WINDOW)); FillRect(dc, &d->rcItem, b); DeleteObject(b);
    f = SelectObject(dc, plain); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, GetSysColor(on ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
    icon_draw(dc, kind_of(h->name, h->attr), 2, y); pretty(s, h->name); draw_text(dc, s, 22, y + 2, column(1, w) - 26);
    copy(t, dirs[h->dir], sizeof t); show_path(s, t); draw_text(dc, s, column(1, w) + 6, y + 2, column(2, w) - column(1, w) - 10);
    if (!(h->attr & _A_SUBDIR)) { kb_text(h->size, s); TextOut(dc, column(3, w) - 8 - LOWORD(GetTextExtent(dc, s, strlen(s))), y + 2, s, strlen(s)); }
    date_text(h->date, s); strcat(s, "  "); time_text(h->time, s + strlen(s)); draw_text(dc, s, column(3, w) + 6, y + 2, w - column(3, w) - 8);
    SelectObject(dc, f); if (d->itemState & ODS_FOCUS) DrawFocusRect(dc, &d->rcItem);
}
LRESULT CALLBACK __export ListProc(HWND w, UINT msg, WPARAM a, LPARAM b)        /* the right button */
{
    if (msg == WM_RBUTTONDOWN) return 0;
    if (msg == WM_RBUTTONUP) {                  /* an early 3.1 closes a menu that was opened while the button was down */
        int i = (int)SendMessage(w, LB_GETTOPINDEX, 0, 0) + (int)HIWORD(b) / ROW; HMENU m; POINT p; SetFocus(w); if (i >= nhits) return 0;
        SendMessage(w, LB_SETCURSEL, i, 0); buttons(); UpdateWindow(w); GetCursorPos(&p); m = CreatePopupMenu(); AppendMenu(m, MF_STRING, ID_OPEN_IT, text(S_OPEN_IT)); AppendMenu(m, MF_STRING, ID_OPEN_FOLDER, text(S_OPEN_FOLDER));
        TrackPopupMenu(m, TPM_RIGHTBUTTON, p.x, p.y, 0, frame, NULL); DestroyMenu(m); return 0;
    }
    return CallWindowProc((FARPROC)list_was, w, msg, a, b);
}
static void places(char FAR *args)
{
    int d, start = -1; char s[MAXP]; HWND c = GetDlgItem(frame, ID_WHERE);
    for (d = 0; d < 26; d++) if (drive_kind(d)) { wsprintf(s, "%c:\\", d + 'A'); SendMessage(c, CB_ADDSTRING, 0, (LPARAM)(LPSTR)s); if (start < 0 && drive_kind(d) == K_DISK) start = d; }
    while (*args == ' ') args++;
    copy(s, args, sizeof s); if (!s[0]) wsprintf(s, "%c:\\", (start < 0 ? 0 : start) + 'A'); SetWindowText(c, s);
}
BOOL CALLBACK __export FindProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    RECT r; int i, x;
    switch (msg) {
    case WM_INITDIALOG:
        frame = d; list = GetDlgItem(d, ID_HITS); GetWindowRect(d, &r); SetWindowPos(d, NULL, (GetSystemMetrics(SM_CXSCREEN) - r.right + r.left) / 2, max((GetSystemMetrics(SM_CYSCREEN) - 28 - r.bottom + r.top) / 2, 0), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        SendDlgItemMessage(d, ID_NAMED, EM_LIMITTEXT, sizeof names - 1, 0); SendDlgItemMessage(d, ID_WORDS, EM_LIMITTEXT, MOST_WORDS, 0); SendDlgItemMessage(d, ID_WHERE, CB_LIMITTEXT, DOS_MAX, 0); CheckDlgButton(d, ID_SUB, 1); return TRUE;
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT FAR *)l)->itemHeight = ROW; return TRUE;
    case WM_DRAWITEM: if (w == ID_HEAD) draw_head((DRAWITEMSTRUCT FAR *)l); else draw_hit((DRAWITEMSTRUCT FAR *)l); return TRUE;
    case WM_ERASEBKGND: GetClientRect(d, &r); FillRect((HDC)w, &r, GetStockObject(LTGRAY_BRUSH)); return TRUE;
    case WM_CTLCOLOR: if (HIWORD(l) == CTLCOLOR_DLG || HIWORD(l) == CTLCOLOR_STATIC || HIWORD(l) == CTLCOLOR_BTN || (HWND)LOWORD(l) == GetDlgItem(d, ID_WHERE)) { SetBkColor((HDC)w, RGB(192, 192, 192)); SetTextColor((HDC)w, 0); return (BOOL)GetStockObject(LTGRAY_BRUSH); } return FALSE;
    case WM_WININICHANGE: formats(); InvalidateRect(list, NULL, FALSE); return FALSE;
    case WM_CLOSE: DestroyWindow(d); return TRUE;
    case WM_DESTROY: if (file >= 0) _dos_close(file); searching = 0; PostQuitMessage(0); return TRUE;
    case WM_COMMAND:
        switch (w) {
        case IDOK: if (searching) finish(S_STOPPED); else begin(); return TRUE;
        case IDCANCEL: if (searching) finish(S_STOPPED); else DestroyWindow(d); return TRUE;
        case ID_NEW: if (searching) finish(S_STOPPED); clear(); buttons(); show(""); SetDlgItemText(d, ID_NAMED, ""); SetDlgItemText(d, ID_WORDS, ""); SetFocus(GetDlgItem(d, ID_NAMED)); return TRUE;
        case ID_HITS: if (HIWORD(l) == LBN_SELCHANGE) buttons(); else if (HIWORD(l) == LBN_DBLCLK) open_it(0); return TRUE;
        case ID_OPEN_IT: case ID_OPEN_FOLDER: open_it(w == ID_OPEN_FOLDER); return TRUE;
        case ID_HEAD: { POINT p; GetCursorPos(&p); ScreenToClient((HWND)LOWORD(l), &p); x = list_width(); for (i = 3; i && p.x < column(i, x); i--) ; down = sorted == i && !down; sorted = i; if (!searching) sort(); return TRUE; }
        }
    }
    return FALSE;
}

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    WNDCLASS c; MSG m; char s[8]; FARPROC f, g; inst = me; early = !GetProcAddress(GetModuleHandle("USER"), "GetWindowPlacement"); SetErrorMode(SEM_FAILCRITICALERRORS);
    GetPrivateProfileString("Vela", "Language", "en", s, sizeof s, ini); if (s[0] == 'e' && s[1] == 's') lang = SPANISH;
    hidden = GetPrivateProfileInt("Files", "Hidden", 0, ini); formats(); fonts_open();
    if (!before) { memset(&c, 0, sizeof c); c.lpfnWndProc = (WNDPROC)DefDlgProc; c.cbWndExtra = DLGWINDOWEXTRA; c.hInstance = me; c.hIcon = LoadIcon(me, "FIND"); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = COLOR_WINDOW + 1; c.lpszClassName = "VelaFind"; if (!RegisterClass(&c)) return 1; }
    mem1 = GlobalAlloc(GMEM_MOVEABLE, (u32)MAX_HITS * sizeof(Hit)); mem2 = GlobalAlloc(GMEM_MOVEABLE, (u32)MAX_DIRS * (DOS_MAX + 2));
    if (!mem1 || !mem2 || !icons_open()) { MessageBox(NULL, text(S_MEMORY), "Vela", MB_OK | MB_ICONEXCLAMATION); goto end; }
    hits = (Hit FAR *)GlobalLock(mem1); dirs = (void FAR *)GlobalLock(mem2);
    f = MakeProcInstance((FARPROC)FindProc, me); g = MakeProcInstance((FARPROC)ListProc, me); if (!CreateDialog(me, MAKEINTRESOURCE(lang + D_FIND), NULL, (DLGPROC)f)) goto end;
    list_was = (WNDPROC)SetWindowLong(list, GWL_WNDPROC, (LONG)g); places(args); buttons(); ShowWindow(frame, how);
    for (;;) {
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) goto out;
            if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN && m.hwnd == list) { open_it(0); continue; }
            if (early && m.message == WM_CHAR && m.wParam >= ' ' && GetParent(m.hwnd) == GetDlgItem(frame, ID_WHERE)) { char t[2]; t[0] = m.wParam; t[1] = 0; SendMessage(m.hwnd, EM_REPLACESEL, 0, (LPARAM)(LPSTR)t); continue; }        /* its combo box loses the first letter */
            if (!IsDialogMessage(frame, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
        }
        if (searching) step(); else WaitMessage();
    }
out:
    FreeProcInstance(f); FreeProcInstance(g);
end:
    icons_close(); if (mem1) { GlobalUnlock(mem1); GlobalFree(mem1); } if (mem2) { GlobalUnlock(mem2); GlobalFree(mem2); }
    DeleteObject(plain); DeleteObject(bold); return 0;
}
