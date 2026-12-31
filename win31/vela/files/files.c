/* files.c - the file windows of Vela: folders on the left, what is in them on the right
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   VELAFILE [place]    /c the computer   /b the recycle bin   /i HANDLE PLACE and /d HANDLE: files dropped on an icon of the desktop
                       go into a folder or the bin   /e empty the bin.   Each window is a program of its own, so a long copy stops nothing else. */
#include "files.h"
#include <dos.h>
#include <stdlib.h>
#include <ctype.h>

HWND frame, tree, list, address; char here[MAXP]; int view = V_DETAILS, sort_by, sort_down, hidden, early, busy, in_tree;
static int show_tree = 1, tree_w = 170, look_again; static UINT format; static char ini[] = "VELA.INI", section[] = "Files";
#define TOOL_H 32
#define HEAD_H 18
#define STATUS_H 20
static struct { int id, pic, x; } button[] = { { ID_UP, P_UP, 4 }, { ID_CUT, P_CUT, 0 }, { ID_COPY, P_COPY, 24 }, { ID_PASTE, P_PASTE, 48 }, { ID_DELETE, P_DELETE, 78 }, { ID_PROPS, P_PROPS, 102 }, { ID_ICONS, P_VICONS, 132 }, { ID_LIST, P_VLIST, 156 }, { ID_DETAILS, P_VDETAILS, 180 } };
#define NBUTTON 9
#define GROUP_W 208
static int down = -1, hint = -1, split, split_x; static HWND edit; static WNDPROC edit_was; static FARPROC edit_proc; static char edited[MAXP];

/* ---- messages ---- */
void center(HWND d) { RECT r; int w, h; GetWindowRect(d, &r); w = r.right - r.left; h = r.bottom - r.top; SetWindowPos(d, NULL, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - 28 - h) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
int dialog(int id, DLGPROC f) { FARPROC p = MakeProcInstance((FARPROC)f, inst); int r = DialogBox(inst, MAKEINTRESOURCE(lang + id), frame, (DLGPROC)p); FreeProcInstance(p); return r; }
int say(char *what, int kind) { char t[40]; strcpy(t, text(IS_BIN(here) ? S_BIN : S_TITLE)); return MessageBox(frame, what, t, kind); }
void complain(int code, char *path)
{
    static char msg[300]; char n[MAXP]; int id = S_DOS_ERROR;
    if (code == 2 || code == 3 || code == 15 || code == 18) id = S_NOT_FOUND; else if (code == 5 || code == 16) id = S_DENIED; else if (code == 8) id = S_MEMORY; else if (code >= 20 && code <= 31 || code == 83) id = S_NO_DISK; else if (code == 19) id = S_PROTECTED;
    else if (code == 32 || code == 33 || code == IN_USE) id = S_IN_USE; else if (code == 39 || code == 112) id = S_FULL; else if (code == 80) id = S_EXISTS; else if (code == TOO_LONG) id = S_TOO_LONG; else if (code == BIN_FULL) id = S_BIN_FULL;
    if (strlen(path) <= 3 || id == S_NO_DISK) { copy(n, path, 3); } else pretty(n, last(path));
    if (id == S_DOS_ERROR) wsprintf(msg, text(id), code, (LPSTR)n); else wsprintf(msg, text(id), (LPSTR)n);
    say(msg, MB_OK | MB_ICONEXCLAMATION);
}

/* ---- what can be done now ---- */
enum { W_NONE, W_FILES, W_DRIVE, W_BIN, W_GONE };
static int chosen(char *p)                      /* p: which one, if it is only one; "" else */
{
    char s[MAXP]; if (!p) p = s; *p = 0;
    if (in_tree) { tree_path(p); return IS_COMPUTER(p) ? W_NONE : IS_BIN(p) ? W_BIN : strlen(p) <= 3 ? W_DRIVE : W_FILES; }
    if (!nsel) return W_NONE;
    if (IS_BIN(here)) return W_GONE;
    if (nsel == 1) list_path(list_one(), p);
    return IS_COMPUTER(here) ? IS_BIN(p) ? W_BIN : W_DRIVE : W_FILES;
}
static int in_folder(void) { return !IS_COMPUTER(here) && !IS_BIN(here); }
static int can(int id)
{
    char p[MAXP]; int k = chosen(p);
    switch (id) {
    case ID_OPEN: return k != W_NONE && p[0]; case ID_WINDOW: return (k == W_DRIVE || k == W_FILES) && p[0] && (in_tree || k == W_DRIVE || list_one() >= 0 && ent[list_one()].attr & _A_SUBDIR);
    case ID_FOLDER: return in_folder(); case ID_CUT: case ID_COPY: return k == W_FILES; case ID_DELETE: case ID_ERASE: return k == W_FILES || k == W_GONE;
    case ID_RENAME: return k == W_FILES && p[0]; case ID_PROPS: return k == W_FILES || (k == W_DRIVE || k == W_BIN) && p[0] || k == W_GONE && nsel == 1; case ID_RESTORE: return k == W_GONE; case ID_EMPTY: return bin_full();
    case ID_PASTE: return in_folder() && IsClipboardFormatAvailable(format); case ID_SELECT: case ID_INVERT: return nent > 0; case ID_UP: return !IS_COMPUTER(here);
    }
    return 1;
}
static int checked(int id)
{
    switch (id) { case ID_TREE: return show_tree; case ID_ICONS: case ID_LIST: case ID_DETAILS: return view == id - ID_ICONS; case ID_HIDDEN: return hidden; case ID_BY_NAME: case ID_BY_SIZE: case ID_BY_TYPE: case ID_BY_DATE: return sort_by == id - ID_BY_NAME; }
    return 0;
}
static void set_menu(HMENU m) { int i, id; for (i = GetMenuItemCount(m) - 1; i >= 0; i--) { id = GetMenuItemID(m, i); if (id > 0) { EnableMenuItem(m, id, can(id) ? MF_ENABLED : MF_GRAYED); CheckMenuItem(m, id, checked(id) ? MF_CHECKED : MF_UNCHECKED); } } }
void context(int which, POINT p)                /* 0 nothing, 1 files, 2 a folder of the tree */
{
    HMENU m = LoadMenu(inst, MAKEINTRESOURCE(lang + 2)), s; int k = chosen(0);
    if (which) which = k == W_GONE ? 3 : k == W_BIN ? 4 : k == W_DRIVE ? 5 : k == W_NONE ? 0 : which;
    if (!which && IS_BIN(here)) which = 4;
    s = GetSubMenu(m, which); set_menu(s); TrackPopupMenu(s, TPM_RIGHTBUTTON, p.x, p.y, 0, frame, NULL); DestroyMenu(m);
}

/* ---- the window ---- */
static int right_x(void) { RECT r; GetClientRect(frame, &r); return r.right - GROUP_W; }
static int button_x(int i) { return i ? right_x() + button[i].x : button[0].x; }
static int split_w(void) { return show_tree ? tree_w + 6 : 0; }
static void header_rect(RECT *r) { GetClientRect(frame, r); r->left = split_w() + 2; r->right -= 2; r->top = TOOL_H + 2; r->bottom = r->top + HEAD_H; }
static void lay_out(void)
{
    RECT r; int l, t; GetClientRect(frame, &r); if (r.right < 50 || IsIconic(frame)) return;
    if (tree_w > r.right - 120) tree_w = max(r.right - 120, 60);
    ShowWindow(tree, show_tree ? SW_SHOWNA : SW_HIDE); MoveWindow(address, 36, 8, right_x() - 44, 17, TRUE);
    if (show_tree) MoveWindow(tree, 2, TOOL_H + 2, tree_w, r.bottom - TOOL_H - STATUS_H - 4, TRUE);
    l = split_w() + 2; t = TOOL_H + 2 + (view == V_DETAILS ? HEAD_H : 0); MoveWindow(list, l, t, r.right - l - 2, r.bottom - t - STATUS_H - 2, TRUE); InvalidateRect(frame, NULL, FALSE);
}
static void draw_button(HDC dc, int i)
{
    int x = button_x(i), in = i == down || button[i].id >= ID_ICONS && button[i].id <= ID_DETAILS && checked(button[i].id); RECT r; SetRect(&r, x, 5, x + 24, 28);
    FillRect(dc, &r, GetStockObject(LTGRAY_BRUSH)); draw_box(dc, x, 5, 24, 23, in); if (can(button[i].id)) icon_draw(dc, button[i].pic, x + 4 + in, 8 + in); else icon_grey(dc, button[i].pic, x + 4, 8);
}
static void paint(HDC dc)
{
    RECT r, h; int i; char s[200], n[24]; HFONT f = SelectObject(dc, plain); GetClientRect(frame, &r); FillRect(dc, &r, GetStockObject(LTGRAY_BRUSH)); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, 0);
    paint_line(dc, 0, 0, r.right, 1, WHITE_BRUSH); for (i = 0; i < NBUTTON; i++) draw_button(dc, i);
    SetRect(&h, 34, 7, right_x() - 8, 26); FillRect(dc, &h, GetStockObject(WHITE_BRUSH)); draw_box(dc, 32, 5, right_x() - 38, 23, 1);
    if (show_tree) draw_box(dc, 0, TOOL_H, tree_w + 4, r.bottom - TOOL_H - STATUS_H, 1);
    i = split_w(); draw_box(dc, i, TOOL_H, r.right - i, r.bottom - TOOL_H - STATUS_H, 1);
    if (view == V_DETAILS) { header_rect(&h); list_header(dc, h.left, h.top, h.right - h.left); }
    i = r.bottom - STATUS_H + 4; SetBkMode(dc, TRANSPARENT);
    if (hint >= 0) strcpy(s, text(S_HINT + hint));
    else if (nsel && !in_tree) { wsprintf(s, text(S_SELECTED), nsel); if (list_bytes(1)) { strcat(s, ",  "); size_text(list_bytes(1), n); strcat(s, n); } }
    else { wsprintf(s, text(nent == 1 ? S_OBJECT : S_OBJECTS), nent); if (list_bytes(0)) { strcat(s, ",  "); size_text(list_bytes(0), n); strcat(s, n); } }
    draw_text(dc, s, 6, i, r.right / 2 - 10);
    if (is_fixed(here) && disk_free(here[0] - 'A') != 0xFFFFFFFFUL) { u32 v = disk_free(here[0] - 'A'); if (v < 4000000UL) size_text(v << 10, n); else { comma(v >> 10, n); strcat(n, " MB"); } wsprintf(s, text(S_FREE_SPACE), (LPSTR)n); draw_text(dc, s, r.right / 2, i, r.right / 2 - 8); }
    SelectObject(dc, f);
}
void status(void)                               /* the lower line and the buttons, when what can be done has changed */
{
    RECT r; static u16 was = 0xFFFF; u16 is = 0; int i; if (!frame) return;
    GetClientRect(frame, &r); r.top = r.bottom - STATUS_H; InvalidateRect(frame, &r, FALSE);
    for (i = 0; i < NBUTTON; i++) is |= can(button[i].id) << i;
    if (is != was) { for (i = 0; i < NBUTTON; i++) if ((is ^ was) >> i & 1) { SetRect(&r, button_x(i), 4, button_x(i) + 24, 29); InvalidateRect(frame, &r, FALSE); } was = is; }
}

/* ---- to another place ---- */
static void titles(void) { char s[MAXP]; show_path(s, here); SetWindowText(frame, s); SetWindowText(address, s); }
int go(char *place, int from_tree)
{
    static char was[MAXP], to[MAXP]; int r, k = 0; if (busy) return 0;
    strcpy(to, place); strcpy(was, here); strcpy(here, to); SetCursor(LoadCursor(NULL, IDC_WAIT)); tree_keep();
    r = list_read(0); SetCursor(LoadCursor(NULL, IDC_ARROW));
    if (r) { complain(r, to); strcpy(here, was); if (list_read(0)) { here[0] = 0; list_read(0); } if (!from_tree) SetWindowText(address, ""); k = 1; }
    titles(); if (show_tree && (!from_tree || k)) tree_follow(here);
    if (!k && !IS_BIN(was) && was[0]) { strcpy(to, was); parent(to); if (!strcmp(to, here)) { if (IS_COMPUTER(here)) was[2] = 0; list_pick(last(was)); } }     /* up: from there */
    InvalidateRect(frame, NULL, FALSE); status(); return !k;
}
static void clean_path(char *s)                 /* as typed: capitals, the letters of DOS, C: is C:\ */
{
    static char t[MAXP]; int n; char *p = s; while (*p == ' ') p++;
    copy(t, p, MAXP - 1); AnsiUpper(t); AnsiToOem(t, t); n = strlen(t); while (n && t[n - 1] == ' ') t[--n] = 0;
    if (t[0] == '\\' && here[1] == ':') { memmove(t + 2, t, n + 1); t[0] = here[0]; t[1] = ':'; n += 2; }
    else if (t[0] && t[1] != ':' && in_folder()) { static char u[2 * MAXP]; join(u, here, t); copy(t, u, MAXP); n = strlen(t); }
    if (n == 2 && t[1] == ':') strcpy(t + 2, "\\"); else while (n > 3 && t[n - 1] == '\\') t[--n] = 0;
    strcpy(s, t);
}
static void go_typed(void)
{
    char s[2 * MAXP]; unsigned a; GetWindowText(address, s, MAXP - 1); if (!strcmp(s, text(S_COMPUTER))) { go("", 0); return; } if (!strcmp(s, text(S_BIN))) { go("*", 0); return; }
    clean_path(s); if (!s[0]) return;
    if (strlen(s) > 3 && !_dos_getfileattr(s, &a) && !(a & _A_SUBDIR)) { launch(s, 0); titles(); return; }
    if (s[1] != ':' || s[0] < 'A' || s[0] > 'Z' || !drive_kind(s[0] - 'A')) { complain(3, s); titles(); return; }
    go(s, 0); SetFocus(list);
}

/* ---- what has changed ---- */
void notify(char *one, char *two)
{
    HWND w; char c[12]; ATOM a = GlobalAddAtom(one[0] ? one : "-"), b = GlobalAddAtom(two[0] ? two : "-");
    for (w = GetWindow(GetDesktopWindow(), GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT)) { c[0] = 0; GetClassName(w, c, sizeof c); if (!strcmp(c, "VelaFiles") || !strcmp(c, "VelaDesk")) SendMessage(w, CHANGED, a, b); }
    GlobalDeleteAtom(a); GlobalDeleteAtom(b);
}
static void changed(char *p)
{
    int n = strlen(p); char s[MAXP]; if (p[0] == '-') return;
    if (show_tree) tree_changed(p);
    if (!strcmp(p, here) || IS_COMPUTER(here) && IS_BIN(p)) { if (list_read(1)) { strcpy(s, here); do parent(s); while (s[0] && !is_there(s)); go(s, 0); } status(); }
    else if (in_folder() && !strncmp(p, here, n) && !is_there(here)) { strcpy(s, here); do parent(s); while (s[0] && !is_there(s)); go(s, 0); }
    if (show_tree) { tree_path(s); if (strcmp(s, here)) tree_follow(here); }
}
static void refresh(void) { char s[MAXP]; strcpy(s, here); drives_look(); tree_start(); if (list_read(0)) { do parent(s); while (s[0] && !is_there(s)); go(s, 0); } else { tree_follow(here); status(); } }

/* ---- a name to be typed ---- */
void rename_stop(void) { HWND e = edit; if (e) { edit = 0; DestroyWindow(e); } }
static void rename_done(int save)
{
    static char old[MAXP], to[MAXP]; char s[24], *p; HWND e = edit, pane; static char msg[200]; if (!e) return;
    edit = 0; s[0] = 0; GetWindowText(e, s, sizeof s); pane = GetParent(e); DestroyWindow(e); if (GetFocus() != pane && save >= 0) SetFocus(pane);
    if (save == 0) return;
    strcpy(old, edited); AnsiUpper(s); AnsiToOem(s, s); for (p = s; *p == ' '; p++) ;
    if (!strcmp(p, last(old))) return;
    if (!valid_name(p)) { if (!*p) return; wsprintf(msg, text(S_BAD_NAME), (LPSTR)p); OemToAnsi(msg, msg); say(msg, MB_OK | MB_ICONEXCLAMATION); return; }
    strcpy(to, old); parent(to); join(to, to, p); if (is_there(to)) { complain(80, to); return; }
    if (running(old)) { complain(IN_USE, old); return; }
    if (rename(old, to)) { complain(why(), old); return; }
    strcpy(msg, old); parent(msg); if (!strcmp(here, old)) strcpy(here, to);
    notify(msg, msg); if (!strcmp(here, to)) { titles(); if (show_tree) tree_follow(here); } else if (!strcmp(here, msg)) list_pick(last(to));
}
LRESULT CALLBACK __export EditProc(HWND w, UINT msg, WPARAM a, LPARAM b)       /* the two fields: a new name, and the place above */
{
    if (w == address) {
        if (msg == WM_CHAR && (a == 13 || a == 27)) { if (a == 13) go_typed(); else { titles(); SetFocus(list); } return 0; }
        if (msg == WM_CHAR && a == 9) { SetFocus(show_tree ? tree : list); return 0; }
    } else {
        if (msg == WM_CHAR && (a == 13 || a == 27)) { rename_done(a == 13); return 0; }
        if (msg == WM_KILLFOCUS && edit == w) { LRESULT r = CallWindowProc((FARPROC)edit_was, w, msg, a, b); PostMessage(frame, WM_COMMAND, ID_NEXT_PANE, -1); return r; }
        if (msg == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    }
    return CallWindowProc((FARPROC)edit_was, w, msg, a, b);
}
void rename_here(HWND pane, RECT *r, char *path)
{
    char s[16]; rename_stop(); strcpy(edited, path); pretty(s, last(path));
    edit = CreateWindow("EDIT", s, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, r->left, r->top, r->right - r->left, r->bottom - r->top, pane, (HMENU)3, inst, NULL); if (!edit) return;
    SetWindowLong(edit, GWL_WNDPROC, (LONG)edit_proc); SendMessage(edit, WM_SETFONT, (WPARAM)plain, 0); SendMessage(edit, EM_LIMITTEXT, 12, 0); SendMessage(edit, EM_SETSEL, 0, MAKELONG(0, 0x7FFF)); SetFocus(edit);
}

/* ---- commands ---- */
static HGLOBAL picked(void) { return in_tree ? tree_files() : list_files(); }
static HGLOBAL twin(HGLOBAL h) { u32 n = GlobalSize(h); HGLOBAL t = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, n); if (t) { _fmemcpy(GlobalLock(t), GlobalLock(h), (unsigned)n); GlobalUnlock(t); GlobalUnlock(h); } return t; }
static void keep(int cut)                       /* on the clipboard */
{
    HGLOBAL h = picked(); if (!h) return;
    ((Drop FAR *)GlobalLock(h))->outside = cut; GlobalUnlock(h); if (!OpenClipboard(frame)) { GlobalFree(h); return; }
    EmptyClipboard(); SetClipboardData(format, h); CloseClipboard(); status();
}
static void paste(void)
{
    HGLOBAL h; int cut; if (!OpenClipboard(frame)) return;
    h = GetClipboardData(format); if (h) h = twin(h); CloseClipboard(); if (!h) return;
    cut = ((Drop FAR *)GlobalLock(h))->outside; GlobalUnlock(h);
    if (files_do(cut ? MOVE : COPY, h, here) && cut && OpenClipboard(frame)) { EmptyClipboard(); CloseClipboard(); }
    GlobalFree(h); status();
}
static void window(char *place) { static char line[2 * MAXP + 8]; GetModuleFileName(inst, line, 140); strcat(line, " "); if (IS_BIN(place)) strcat(line, "/b"); else OemToAnsi(place, line + strlen(line)); WinExec(line, SW_SHOWNORMAL); }
static void find_here(void)                     /* VELAFIND, for the folder chosen in the tree or the one that is shown */
{
    static char line[2 * MAXP + 80]; char p[MAXP], *q, *cut = line; if (!in_tree || (chosen(p), IS_COMPUTER(p) || IS_BIN(p))) strcpy(p, here);
    GetModuleFileName(inst, line, 128); for (q = line; *q; q++) if (*q == '\\') cut = q + 1;
    strcpy(cut, "VELAFIND.EXE "); if (!IS_BIN(p)) OemToAnsi(p, line + strlen(line));
    if (WinExec(line, SW_SHOWNORMAL) < 32) { static char s[80]; wsprintf(s, text(S_NOT_FOUND), (LPSTR)"VELAFIND.EXE"); say(s, MB_OK | MB_ICONEXCLAMATION); }
}
static void set_view(int v) { if (view == v) return; view = v; lay_out(); list_view(); InvalidateRect(frame, NULL, FALSE); }

static void command(int id, LPARAM l)
{
    char p[MAXP]; HGLOBAL h; int k; if (busy) return;
    if (id == ID_NEXT_PANE && l == -1) { rename_done(-1); return; }      /* the field has lost the keyboard: the name stands */
    if (!can(id)) { MessageBeep(0); return; }
    if (edit) rename_stop();
    list_typed();
    switch (id) {
    case ID_OPEN: chosen(p); if (in_tree) { go(p, 1); break; } SendMessage(list, WM_KEYDOWN, VK_RETURN, 0); break;
    case ID_WINDOW: chosen(p); window(p); break;
    case ID_UP: strcpy(p, here); if (IS_BIN(p)) p[0] = 0; else parent(p); go(p, 0); break;
    case ID_FOLDER: { char n[16]; if (make_folder(here, n)) { SetFocus(list); list_rename(n); } } break;
    case ID_DELETE: case ID_ERASE: k = chosen(p); if (k == W_GONE) { do_erase(); break; } h = picked(); if (h) { files_do(id == ID_ERASE ? ERASE : TRASH, h, 0); GlobalFree(h); } break;
    case ID_RENAME: if (in_tree) tree_rename(); else list_rename(0); break;
    case ID_PROPS: properties(); break;
    case ID_FIND: find_here(); break;
    case ID_RESTORE: do_restore(); break;
    case ID_EMPTY: do_empty(); break;
    case ID_CLOSE: PostMessage(frame, WM_CLOSE, 0, 0); break;
    case ID_CUT: case ID_COPY: keep(id == ID_CUT); break;
    case ID_PASTE: paste(); break;
    case ID_SELECT: SetFocus(list); list_select(1); break;
    case ID_INVERT: SetFocus(list); list_select(2); break;
    case ID_TREE: show_tree = !show_tree; if (show_tree) tree_follow(here); else if (in_tree) { in_tree = 0; SetFocus(list); } lay_out(); status(); break;
    case ID_ICONS: case ID_LIST: case ID_DETAILS: set_view(id - ID_ICONS); break;
    case ID_BY_NAME: case ID_BY_SIZE: case ID_BY_TYPE: case ID_BY_DATE: sort_by = id - ID_BY_NAME; sort_down = 0; list_sort(); break;
    case ID_HIDDEN: hidden = !hidden; refresh(); break;
    case ID_REFRESH: refresh(); break;
    case ID_NEXT_PANE: SetFocus(GetFocus() == tree || !show_tree ? list : tree); break;
    case ID_ADDRESS: SetFocus(address); SendMessage(address, EM_SETSEL, 0, MAKELONG(0, 0x7FFF)); break;
    }
}

/* ---- the mouse on the frame ---- */
static int button_at(POINT p) { int i; if (p.y >= 5 && p.y < 28) for (i = 0; i < NBUTTON; i++) if (p.x >= button_x(i) && p.x < button_x(i) + 24) return i; return -1; }
static void split_line(void) { POINT p; RECT r; HDC dc = GetDC(NULL); GetClientRect(frame, &r); p.x = split_x; p.y = TOOL_H; ClientToScreen(frame, &p); PatBlt(dc, p.x - 1, p.y, 3, r.bottom - TOOL_H - STATUS_H, DSTINVERT); ReleaseDC(NULL, dc); }
static int on_split(POINT p) { RECT r; GetClientRect(frame, &r); return show_tree && p.y > TOOL_H && p.y < r.bottom - STATUS_H && p.x >= tree_w + 1 && p.x < tree_w + 10; }
static void set_hint(int i) { if (i == hint) return; hint = i; { RECT r; GetClientRect(frame, &r); r.top = r.bottom - STATUS_H; InvalidateRect(frame, &r, FALSE); } }

static void save_settings(void)
{
    char s[40]; RECT r; static struct { char *name; int *v; } t[] = { { "View", &view }, { "Sort", &sort_by }, { "Down", &sort_down }, { "Hidden", &hidden }, { "Tree", &show_tree }, { "TreeWidth", &tree_w } }; int i;
    for (i = 0; i < 6; i++) { wsprintf(s, "%d", *t[i].v); WritePrivateProfileString(section, t[i].name, s, ini); }
    if (IsIconic(frame) || IsZoomed(frame)) return;
    GetWindowRect(frame, &r); wsprintf(s, "%d", r.right - r.left); WritePrivateProfileString(section, "Width", s, ini); wsprintf(s, "%d", r.bottom - r.top); WritePrivateProfileString(section, "Height", s, ini);
}

LRESULT CALLBACK __export FrameProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; POINT m = MAKEPOINT(b); RECT r; int i;
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &p); paint(p.hdc); EndPaint(w, &p); return 0;
    case WM_SIZE: if (list && a != SIZE_MINIMIZED) lay_out(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO FAR *)b)->ptMinTrackSize.x = 340; ((MINMAXINFO FAR *)b)->ptMinTrackSize.y = 200; return 0;
    case WM_SETFOCUS: if (list) SetFocus(in_tree && show_tree ? tree : list); return 0;
    case WM_ACTIVATEAPP: if (a) look_again = 1; return 0;
    case WM_INITMENUPOPUP: if (!HIWORD(b)) set_menu((HMENU)a); return 0;
    case WM_COMMAND: if ((HWND)LOWORD(b) == address && b != -1) return 0; command(a, b); return 0;
    case CHANGED: { char s[MAXP], t[MAXP]; s[0] = t[0] = '-'; s[1] = t[1] = 0; GlobalGetAtomName(a, s, sizeof s); GlobalGetAtomName(LOWORD(b), t, sizeof t); if (busy) { look_again = 1; return 0; } if (!list) return 0; if (s[0] == '-' && t[0] != '-') strcpy(s, t); changed(s); if (strcmp(s, t)) changed(t); return 0; }
    case WM_SETCURSOR:
        if ((HWND)a != w || LOWORD(b) != HTCLIENT) { set_hint(-1); break; }
        GetCursorPos(&m); ScreenToClient(w, &m); set_hint(button_at(m)); if (on_split(m)) { SetCursor(LoadCursor(NULL, IDC_SIZEWE)); return TRUE; } break;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:
        i = button_at(m); if (i >= 0) { if (can(button[i].id)) { down = i; SetCapture(w); SetRect(&r, button_x(i), 4, button_x(i) + 24, 29); InvalidateRect(w, &r, FALSE); } return 0; }
        if (on_split(m)) { split = 1; split_x = m.x; SetCapture(w); split_line(); return 0; }
        if (view == V_DETAILS) { header_rect(&r); if (PtInRect(&r, m)) list_sort_at(m.x - r.left); }
        return 0;
    case WM_MOUSEMOVE: if (split && m.x != split_x) { GetClientRect(w, &r); split_line(); split_x = min(max(m.x, 60), r.right - 120); split_line(); } return 0;
    case WM_LBUTTONUP:
        if (split) { split_line(); split = 0; ReleaseCapture(); tree_w = split_x - 4; lay_out(); return 0; }
        if (down >= 0) { i = down; down = -1; ReleaseCapture(); SetRect(&r, button_x(i), 4, button_x(i) + 24, 29); InvalidateRect(w, &r, FALSE); if (button_at(m) == i) command(button[i].id, 0); }
        return 0;
    case WM_QUERYENDSESSION: return !busy;
    case WM_WININICHANGE: formats(); InvalidateRect(list, NULL, FALSE); return 0;
    case WM_CLOSE: if (busy) return 0; save_settings(); DestroyWindow(w); return 0;
    case WM_DESTROY: list_close(); tree_close(); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(w, msg, a, b);
}

static int idle(void)                           /* 1: there may be more to do */
{
    if (busy || dragging || IsIconic(frame) || !IsWindowVisible(frame)) return 0;
    if (look_again) { look_again = 0; if (is_fixed(here) || IS_BIN(here)) changed(here); return 1; }
    return list_idle() || show_tree && tree_idle() || disk_idle();
}
static HGLOBAL handle(char FAR **s) { u16 v = 0; char FAR *p = *s; for (; isxdigit(*p); p++) v = v << 4 | (*p <= '9' ? *p - '0' : (*p & 7) + 9); while (*p == ' ') p++; *s = p; return (HGLOBAL)v; }

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    WNDCLASS c; MSG m; HACCEL keys; char s[2 * MAXP]; int w, h, x, y, many = 0; HWND o; char what = 0; static char pick[14];
    inst = me; early = !GetProcAddress(GetModuleHandle("USER"), "GetWindowPlacement"); SetErrorMode(SEM_FAILCRITICALERRORS);
    GetPrivateProfileString("Vela", "Language", "en", s, sizeof s, ini); if (s[0] == 'e' && s[1] == 's') lang = SPANISH;
    view = GetPrivateProfileInt(section, "View", V_DETAILS, ini) % 3; sort_by = GetPrivateProfileInt(section, "Sort", 0, ini) & 3; sort_down = GetPrivateProfileInt(section, "Down", 0, ini); hidden = GetPrivateProfileInt(section, "Hidden", 0, ini);
    show_tree = GetPrivateProfileInt(section, "Tree", 1, ini); tree_w = GetPrivateProfileInt(section, "TreeWidth", 170, ini); w = GetPrivateProfileInt(section, "Width", 590, ini); h = GetPrivateProfileInt(section, "Height", 390, ini);
    formats(); fonts_open(); format = RegisterClipboardFormat("VelaFiles");
    if (!before) {
        memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.lpfnWndProc = (WNDPROC)FrameProc; c.hInstance = me; c.hIcon = LoadIcon(me, "FOLDER"); c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "VelaFiles"; if (!RegisterClass(&c)) return 1;
    }
    if (!icons_open()) { MessageBox(NULL, text(S_MEMORY), "Vela", MB_OK | MB_ICONEXCLAMATION); icons_close(); return 1; }
    for (o = GetWindow(GetDesktopWindow(), GW_CHILD); o; o = GetWindow(o, GW_HWNDNEXT)) { s[0] = 0; GetClassName(o, s, 12); if (!strcmp(s, "VelaFiles")) many++; }
    x = 24 + many % 6 * 22; y = 8 + many % 6 * 22; if (x + w > GetSystemMetrics(SM_CXSCREEN)) x = max(GetSystemMetrics(SM_CXSCREEN) - w, 0);
    while (*args == ' ') args++;
    if (*args == '/') { what = args[1] | 32; args += 2; while (*args == ' ') args++; }
    frame = CreateWindow("VelaFiles", "", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, x, y, w, h, NULL, what == 'i' || what == 'd' || what == 'e' ? NULL : LoadMenu(me, MAKEINTRESOURCE(lang + 1)), me, NULL); if (!frame) return 1;
    if (what == 'i' || what == 'd' || what == 'e') {     /* something for the desktop, without a window */
        HGLOBAL files = what == 'e' ? 0 : handle(&args); if (what == 'e') do_empty(); else { copy(s, args, MAXP); clean_path(s); dropped(files, T_PLACE, what == 'd' ? "*" : s); }
        o = frame; frame = 0; DestroyWindow(o); icons_close(); DeleteObject(plain); DeleteObject(bold); return 0;
    }
    if (!tree_open(before) || !list_open(before)) return 1;
    edit_proc = MakeProcInstance((FARPROC)EditProc, me);
    address = CreateWindow("EDIT", "", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 10, 10, frame, (HMENU)4, me, NULL); SendMessage(address, WM_SETFONT, (WPARAM)plain, 0); SendMessage(address, EM_LIMITTEXT, MAXP - 4, 0);
    edit_was = (WNDPROC)SetWindowLong(address, GWL_WNDPROC, (LONG)edit_proc); keys = LoadAccelerators(me, "KEYS");
    drives_look(); tree_start(); lay_out(); ShowWindow(frame, how); UpdateWindow(frame);
    copy(s, args, MAXP); clean_path(s); if (what == 'c') s[0] = 0; else if (what == 'b') strcpy(s, "*"); else if (!s[0]) { GetWindowsDirectory(s, MAXP); s[3] = 0; }
    { unsigned a; if (strlen(s) > 3 && !_dos_getfileattr(s, &a) && (!(a & _A_SUBDIR) || what == 's')) { copy(pick, last(s), sizeof pick); parent(s); } }        /* /s: a folder too is shown where it is */
    go(s, 0); if (pick[0]) list_pick(pick); SetFocus(list); look_again = 0;
    for (;;) {
        while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) {
            HWND f; if (m.message == WM_QUIT) goto out;
            f = GetFocus(); if (f != address && f != edit && (m.hwnd == tree || m.hwnd == list || m.hwnd == frame) && TranslateAccelerator(frame, keys, &m)) continue;
            TranslateMessage(&m); DispatchMessage(&m);
        }
        if (!idle()) WaitMessage();
    }
out:
    FreeProcInstance(edit_proc); icons_close(); DeleteObject(plain); DeleteObject(bold); return m.wParam;
}
