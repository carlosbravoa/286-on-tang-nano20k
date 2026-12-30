/* ops.c - copy, move and delete files and folders
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   src and dst are the paths of what is being done; going into a folder makes them longer, coming out shorter. */
#include "files.h"
#include <dos.h>
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#include <stdlib.h>

char src[MAXP + 20], dst[MAXP + 20];
static HWND box; static int stopped, always, always_locked, verb, skipped; static u32 all_bytes, done_bytes, began, n_files, n_folders; static int shown_at;
static HGLOBAL buf_mem; static char FAR *buf; static unsigned buf_size;

/* ---- the window that shows how far it is ---- */
BOOL CALLBACK __export StepProc(HWND d, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; RECT r;
    switch (msg) {
    case WM_INITDIALOG: center(d); SetWindowText(d, text(verb == COPY ? S_COPYING : verb == MOVE ? S_MOVING : S_DELETING)); if (verb != COPY || !all_bytes) ShowWindow(GetDlgItem(d, ID_BAR), SW_HIDE); return TRUE;
    case WM_PAINT:
        BeginPaint(d, &p);
        if (verb == COPY && all_bytes) {
            GetWindowRect(GetDlgItem(d, ID_BAR), &r); ScreenToClient(d, (POINT *)&r.left); ScreenToClient(d, (POINT *)&r.right);
            draw_box(p.hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, 1); r.left += 2; r.top += 2; r.right -= 2; r.bottom -= 2;
            { HBRUSH blue = CreateSolidBrush(RGB(0, 0, 128)); int x = r.left + shown_at, e = r.right; r.right = x; FillRect(p.hdc, &r, blue); r.left = x; r.right = e; FillRect(p.hdc, &r, GetStockObject(WHITE_BRUSH)); DeleteObject(blue); }
        }
        EndPaint(d, &p); return TRUE;
    case WM_COMMAND: if (a == IDCANCEL || a == IDOK) stopped = 1; return TRUE;
    }
    return FALSE;
}
static int step(void)                           /* lets others work too; 0: it was stopped */
{
    MSG m; static u32 last_time; u32 now = GetTickCount(); static FARPROC proc; char s[MAXP]; RECT r; int w;
    if (now - last_time < 60) return !stopped;
    last_time = now;
    if (!box && now - began > 700) { if (!proc) proc = MakeProcInstance((FARPROC)StepProc, inst); shown_at = 0; box = CreateDialog(inst, MAKEINTRESOURCE(lang + D_STEP), frame, (DLGPROC)proc); ShowWindow(box, SW_SHOW); }
    if (box) {
        show_path(s, src); SetDlgItemText(box, ID_WHAT, s);
        if (verb == COPY && all_bytes) {
            GetWindowRect(GetDlgItem(box, ID_BAR), &r); w = r.right - r.left - 4; w = (int)((done_bytes >> 8) * w / ((all_bytes >> 8) + 1)); if (w > r.right - r.left - 4) w = r.right - r.left - 4;
            if (w != shown_at) { shown_at = w; ScreenToClient(box, (POINT *)&r.left); ScreenToClient(box, (POINT *)&r.right); InvalidateRect(box, &r, FALSE); }
        }
    }
    while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) if (m.message == WM_QUIT) { stopped = 1; PostQuitMessage(m.wParam); break; } else if (!box || !IsDialogMessage(box, &m)) { TranslateMessage(&m); DispatchMessage(&m); }
    return !stopped;
}
static void begin(int what)
{
    verb = what; stopped = always = always_locked = skipped = 0; done_bytes = all_bytes = 0; began = GetTickCount(); busy = 1; EnableWindow(frame, FALSE); SetCursor(LoadCursor(NULL, IDC_WAIT));
    if (!buf) for (buf_size = 32768u; buf_size >= 2048; buf_size /= 2) if ((buf_mem = GlobalAlloc(GMEM_MOVEABLE, buf_size)) != 0) { buf = (char FAR *)GlobalLock(buf_mem); break; }
}
static void end(void)
{
    HWND now = GetActiveWindow(); int ours = !now || now == frame || now == box; EnableWindow(frame, TRUE); if (box) { HWND b = box; box = 0; DestroyWindow(b); }
    if (buf) { GlobalUnlock(buf_mem); GlobalFree(buf_mem); buf = 0; }
    busy = 0; SetCursor(LoadCursor(NULL, IDC_ARROW)); if (ours && IsWindowVisible(frame)) { if (GetActiveWindow() != frame) SetActiveWindow(frame); SetFocus(in_tree ? tree : list); }      /* the window that goes takes the keyboard with it */
}
int fail(int code, char *path) { if (!stopped) { stopped = 1; complain(code, path); } return 0; }        /* only the first one is told */

/* ---- questions ---- */
static char *question;
BOOL CALLBACK __export AskProc(HWND d, UINT msg, WPARAM a, LPARAM b)
{
    if (msg == WM_INITDIALOG) { center(d); SetDlgItemText(d, ID_WHAT, question); MessageBeep(MB_ICONQUESTION); return TRUE; }
    if (msg == WM_COMMAND && (a == IDYES || a == IDNO || a == IDCANCEL || a == ID_ALL)) { EndDialog(d, a); return TRUE; }
    return FALSE;
}
static int ask(char *what, int *ever) { int r; if (*ever) return 1; question = what; r = dialog(D_ASK, AskProc); if (r == ID_ALL) *ever = 1; if (r == IDCANCEL || r <= 0) stopped = 1; if (r == IDNO) skipped++; return r == IDYES || r == ID_ALL; }
static void describe(char *to, struct find_t *f) { char s[24], d[16], t[16]; size_text(f->size, s); date_text(f->wr_date, d); time_text(f->wr_time, t); wsprintf(to, "%s, %s %s", (LPSTR)s, (LPSTR)d, (LPSTR)t); }
static int may_replace(u32 size, u16 date, u16 time)      /* dst is there: 1 yes, 0 no */
{
    static char msg[300]; struct find_t f, g; char a[50], b[50], n[16];
    if (_dos_findfirst(dst, ALL_FILES, &f)) return 1;
    if (f.attrib & _A_SUBDIR) return fail(80, dst);
    if (!always) { g.size = size; g.wr_date = date; g.wr_time = time; describe(a, &f); describe(b, &g); pretty(n, last(dst)); wsprintf(msg, text(S_REPLACE), (LPSTR)n, (LPSTR)a, (LPSTR)b); if (!ask(msg, &always)) return 0; }
    if (running(dst)) return fail(IN_USE, dst);
    if (f.attrib & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM)) _dos_setfileattr(dst, _A_NORMAL);
    return 1;
}
static int may_remove(int attr)                 /* read-only and system files are asked about */
{
    static char msg[200]; char n[16];
    if (running(src)) return fail(IN_USE, src);
    if (!(attr & (_A_RDONLY | _A_SYSTEM)) || always_locked) return 1;
    pretty(n, last(src)); wsprintf(msg, text(S_LOCKED), (LPSTR)n); return ask(msg, &always_locked);
}

/* ---- one file ---- */
static int copy_file(int attr, u32 size, u16 date, u16 time)
{
    int in, out; unsigned got, put, r = 0; struct diskfree_t d; struct find_t old; u32 there = 0;
    if (!_dos_findfirst(dst, ALL_FILES, &old)) there = old.size;
    if (!_dos_getdiskfree(dst[0] - '@', &d) && (u32)d.avail_clusters * d.sectors_per_cluster < 0x400000UL && ((u32)d.avail_clusters * d.sectors_per_cluster * d.bytes_per_sector + there) < size) return fail(112, dst);     /* before the old one is gone */
    if (_dos_open(src, O_RDONLY, &in)) return fail(why(), src);
    if (_dos_creat(dst, _A_NORMAL, &out)) { r = why(); _dos_close(in); return fail(r, dst); }
    for (;;) {
        if (_dos_read(in, buf, buf_size, &got)) { r = why(); break; }
        if (!got) break;
        if (_dos_write(out, buf, got, &put)) { r = why(); break; }
        if (put < got) { r = 112; break; }
        done_bytes += got; if (!step()) break;
    }
    _dos_close(in); if (!r && !stopped) _dos_setftime(out, date, time);
    if (_dos_close(out) && !r) r = why();
    if (r || stopped) { remove(dst); return r ? fail(r, dst) : 0; }
    if (attr & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM)) _dos_setfileattr(dst, attr & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM | _A_ARCH));
    return 1;
}
static int erase(int attr) { if (attr & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM)) _dos_setfileattr(src, _A_NORMAL); return remove(src) ? fail(why(), src) : 1; }

static int one_file(int what, int attr, u32 size, u16 date, u16 time)      /* 1: go on */
{
    if (what == COUNT) { n_files++; all_bytes += size; return 1; }
    if (!step()) return 0;
    if (what == ERASE) return may_remove(attr) ? erase(attr) : !stopped;
    if (what == MOVE && !may_remove(attr)) return !stopped;
    if (is_there(dst)) { if (!may_replace(size, date, time)) { done_bytes += size; return !stopped; } if (what == MOVE && src[0] == dst[0] && remove(dst)) return fail(why(), dst); }
    if (what == MOVE && src[0] == dst[0]) return rename(src, dst) ? fail(why(), src) : 1;
    return copy_file(attr, size, date, time) && (what == COPY || erase(attr));
}

int walk(int what, int attr, u32 size, u16 date, u16 time)       /* src, and all that is in it; 0: stop */
{
    struct find_t f; int a, b, r, no = skipped, made = 0; unsigned there;
    if (!(attr & _A_SUBDIR)) return one_file(what, attr, size, date, time);
    if (what == COUNT) n_folders++;
    if (!step()) return 0;
    if (what == COPY || what == MOVE) {
        if (_dos_getfileattr(dst, &there)) { if (mkdir(dst)) return fail(why(), dst); made = 1; } else if (!(there & _A_SUBDIR)) return fail(80, dst);
    }
    a = strlen(src); b = strlen(dst); join(src, src, "*.*");
    for (r = _dos_findfirst(src, ALL_FILES, &f); !r; r = _dos_findnext(&f)) {
        if (f.name[0] == '.' || f.attrib & _A_VOLID) continue;
        src[a] = 0; if (a + 1 + strlen(f.name) > DOS_MAX) return fail(TOO_LONG, src);
        join(src, src, f.name);
        if (what == COPY || what == MOVE) { dst[b] = 0; if (b + 1 + strlen(f.name) > DOS_MAX) return fail(TOO_LONG, src); join(dst, dst, f.name); }
        if (!walk(what, f.attrib, f.size, f.wr_date, f.wr_time)) return 0;
    }
    r = why(); src[a] = 0; dst[b] = 0;
    if (r != 18 && r != 2 && r != 0) return fail(r, src);
    if (made && attr & (_A_HIDDEN | _A_SYSTEM | _A_RDONLY)) _dos_setfileattr(dst, attr & (_A_HIDDEN | _A_SYSTEM | _A_RDONLY));
    if ((what == ERASE || what == MOVE) && skipped == no) { if (attr & (_A_RDONLY | _A_HIDDEN | _A_SYSTEM)) _dos_setfileattr(src, _A_NORMAL); if (rmdir(src)) return fail(why(), src); }
    return 1;
}

/* ---- what is asked for ---- */
static void other_name(void)                    /* a copy beside itself: LETTER.TXT, LETTER_2.TXT */
{
    char name[13], end[5], *p, *n = last(dst); int k, l; strcpy(name, n); end[0] = 0; if ((p = strchr(name, '.')) != 0) { copy(end, p, 5); *p = 0; }
    for (k = 2; k < 1000; k++) { char t[6]; wsprintf(t, "_%d", k); l = 8 - strlen(t); copy(n, name, l + 1); strcat(n, t); strcat(n, end); if (!is_there(dst)) return; }
}
static int look_up(struct find_t *f)            /* src */
{
    if (strlen(src) <= 3) return fail(5, src);
    return _dos_findfirst(src, ALL_FILES, f) ? fail(2, src) : 1;
}
void count(HGLOBAL h, u32 *bytes, u32 *files_in, u32 *folders)
{
    struct find_t f; char FAR *base = (char FAR *)GlobalLock(h), FAR *p = base + ((Drop FAR *)base)->first; stopped = 0; all_bytes = n_files = n_folders = 0; began = GetTickCount();
    for (; *p && !stopped; p += _fstrlen(p) + 1) { copy(src, p, MAXP); AnsiToOem(src, src); if (!_dos_findfirst(src, ALL_FILES, &f)) walk(COUNT, f.attrib, f.size, 0, 0); }
    GlobalUnlock(h); *bytes = all_bytes; *files_in = n_files; *folders = n_folders;
}
static char *title_of(char FAR *path) { static char n[16], o[MAXP]; copy(o, path, MAXP); pretty(n, last(o)); return n; }

int files_do(int what, HGLOBAL h, char *to)     /* COPY, MOVE: to a place; TRASH: to the bin of their disk; ERASE */
{
    struct find_t f; char FAR *base = (char FAR *)GlobalLock(h), FAR *p, FAR *names = base + ((Drop FAR *)base)->first; int many = 0, l; static char msg[200], home[MAXP], place[MAXP]; u32 total;
    if (busy) { GlobalUnlock(h); return 0; }
    if (to) strcpy(place, to); else place[0] = 0;
    for (p = names; *p; p += _fstrlen(p) + 1) many++;
    copy(home, names, MAXP); AnsiToOem(home, home); if (what == TRASH && (!is_fixed(home) || in_bin(home))) what = ERASE;
    parent(home);
    if (what == TRASH || what == ERASE) {
        if (many == 1) wsprintf(msg, text(what == TRASH ? S_TRASH_ONE : S_ERASE_ONE), (LPSTR)title_of(names)); else wsprintf(msg, text(what == TRASH ? S_TRASH_MANY : S_ERASE_MANY), many);
        if (!many || say(msg, MB_YESNO | (what == ERASE ? MB_ICONEXCLAMATION : MB_ICONQUESTION)) != IDYES) { GlobalUnlock(h); return 0; }
    }
    total = 0; if (what == COPY || what == MOVE && home[0] != place[0]) { u32 a, b; count(h, &total, &a, &b); }
    begin(what == MOVE && home[0] != place[0] ? COPY : what); all_bytes = total; if (!buf) fail(8, "");
    for (p = names; *p && !stopped; p += _fstrlen(p) + 1) {
        copy(src, p, MAXP); AnsiToOem(src, src); if (!look_up(&f)) break;
        if (what == ERASE) { dst[0] = 0; walk(ERASE, f.attrib, f.size, f.wr_date, f.wr_time); continue; }
        if (what == TRASH) { if (may_remove(f.attrib)) bin_put(f.attrib, f.size, f.wr_date, f.wr_time); continue; }
        l = strlen(src); if (strlen(place) + 1 + strlen(last(src)) > DOS_MAX) { fail(TOO_LONG, src); break; }
        if (f.attrib & _A_SUBDIR && !strncmp(place, src, l) && (!place[l] || place[l] == '\\')) { stopped = 1; say(text(S_INSIDE), MB_OK | MB_ICONEXCLAMATION); break; }
        join(dst, place, last(src)); if (!strcmp(src, dst)) { if (what == MOVE) continue; other_name(); }
        walk(what, f.attrib, f.size, f.wr_date, f.wr_time);
    }
    GlobalUnlock(h); end(); l = !stopped; notify(what == COPY ? place : home, what == TRASH ? "*" : place); return l;
}

int make_folder(char *in, char *name)           /* a new one; its name comes back */
{
    int k; char p[MAXP]; if (strlen(in) + 13 > DOS_MAX) { complain(TOO_LONG, in); return 0; }
    for (k = 1; k < 1000; k++) { AnsiToOem(text(S_NEW_NAME), name); if (k > 1) wsprintf(name + strlen(name), "%d", k); join(p, in, name); if (!is_there(p)) break; }
    if (mkdir(p)) { complain(why(), p); return 0; }
    notify(in, in); return 1;
}

/* ---- in the bin ---- */
static int in_list(int (*what)(int))
{
    int i, r = 1; begin(MOVE); always_locked = 1; for (i = 0; i < nent && !stopped; i++) if (ent[i].sel) { char d[MAXP]; if (!what(bin_entry(i, d))) break; notify(d, d); }
    end(); r = !stopped; notify("*", "*"); return r;
}
int do_restore(void) { return nsel ? in_list(bin_restore) : 0; }
int do_erase(void)
{
    static char msg[200]; int i = list_one(); char n[16]; if (!nsel) return 0;
    if (i >= 0) { pretty(n, ent[i].name); wsprintf(msg, text(S_ERASE_ONE), (LPSTR)n); } else wsprintf(msg, text(S_ERASE_MANY), nsel);
    return say(msg, MB_YESNO | MB_ICONEXCLAMATION) == IDYES && in_list(bin_erase);
}
void do_empty(void) { if (!bin_full() || say(text(S_EMPTY_ASK), MB_YESNO | MB_ICONEXCLAMATION) != IDYES) return; begin(ERASE); always_locked = 1; bin_empty(); end(); notify("*", "*"); }
