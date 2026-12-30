/* props.c - all about a file, a folder, several of them, a disk, or something in the bin
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "files.h"
#include <dos.h>
#include <stdlib.h>

static char title[40], place[MAXP]; static int kind, attrs /* -1: none to show */, row; static HWND dlg; static int entry; static HGLOBAL files; static u32 used, all;

static void put(int label, char *value) { char s[60]; strcpy(s, text(label)); strcat(s, ":"); SetDlgItemText(dlg, ID_LABEL + row, s); SetDlgItemText(dlg, ID_VALUE + row++, value); }
static void put_size(int label, u32 v) { char s[60], n[16]; size_text(v, s); comma(v, n); if (v >= 1024) { strcat(s, "  ("); strcat(s, n); strcat(s, text(S_BYTES)); strcat(s, ")"); } put(label, s); }
static void put_disk(int label, u32 kb) { char s[30]; if (kb < 4000000UL) size_text(kb << 10, s); else { comma(kb >> 10, s); strcat(s, " MB"); } put(label, s); }

static void fill(void)
{
    char s[MAXP], t[40]; struct find_t f; u32 bytes, n, d; SetDlgItemText(dlg, ID_WHAT, title);
    if (entry >= 0) {                           /* in the bin */
        Entry FAR *e = &ent[entry]; bin_entry(entry, s); show_path(place, s); strcpy(t, text(S_KIND + e->kind)); put(S_TYPE, t); put(S_FROM, place);
        date_text(e->date, s); strcat(s, "  "); time_text(e->time, s + strlen(s)); put(S_GONE, s); if (!(e->attr & _A_SUBDIR)) put_size(S_SIZE, e->size); return;
    }
    if (!files || attrs >= 0) { strcpy(t, text(S_KIND + kind)); put(S_TYPE, t); }       /* several have no type in common */
    if (!files) {                               /* a disk */
        if (kind == K_BIN || kind == K_BINFULL) return;
        SetCursor(LoadCursor(NULL, IDC_WAIT)); { u32 FAR *z = disk_size(place[0] - 'A'); all = z[0]; used = z[0] - z[1]; if (!all) { complain(why(), place); return; } put_disk(S_USED, z[0] - z[1]); put_disk(S_FREE, z[1]); put_disk(S_HOLDS, z[0]); }
        return;
    }
    { char o[MAXP]; strcpy(o, place); parent(o); show_path(s, o); } put(S_PLACE, s);
    SetCursor(LoadCursor(NULL, IDC_WAIT)); count(files, &bytes, &n, &d); put_size(S_SIZE, bytes);
    if (attrs < 0 || attrs & _A_SUBDIR) { wsprintf(s, text(S_CONTAINS), n, attrs < 0 ? d : d - 1); put(S_INSIDE_IT, s); }
    if (attrs >= 0 && !_dos_findfirst(place, ALL_FILES, &f)) { date_text(f.wr_date, s); strcat(s, "  "); time_text(f.wr_time, s + strlen(s)); put(S_DATE, s); }
    SetCursor(LoadCursor(NULL, IDC_ARROW));
}
BOOL CALLBACK __export PropsProc(HWND d, UINT msg, WPARAM a, LPARAM b)
{
    static int bit[] = { _A_RDONLY, _A_HIDDEN, _A_ARCH, _A_SYSTEM }; int i; PAINTSTRUCT p; RECT r;
    switch (msg) {
    case WM_INITDIALOG:
        dlg = d; row = 0; used = all = 0; center(d); fill();
        for (i = 0; i < 4; i++) { HWND c = GetDlgItem(d, ID_RO + i); if (attrs < 0) ShowWindow(c, SW_HIDE); else { CheckDlgButton(d, ID_RO + i, (attrs & bit[i]) != 0); if (attrs & _A_SUBDIR && i != 1) EnableWindow(c, FALSE); } }
        return TRUE;
    case WM_PAINT:
        BeginPaint(d, &p); GetWindowRect(GetDlgItem(d, ID_PIC), &r); ScreenToClient(d, (POINT *)&r.left); icon_of(p.hdc, r.left, r.top, kind);
        if (all) {                              /* how full it is */
            HBRUSH c; int x, w; GetWindowRect(GetDlgItem(d, ID_BAR), &r); ScreenToClient(d, (POINT *)&r.left); ScreenToClient(d, (POINT *)&r.right); w = r.right - r.left - 4; x = (int)((used >> 6) * w / ((all >> 6) + 1));
            draw_box(p.hdc, r.left, r.top, r.right - r.left, r.bottom - r.top, 1); r.left += 2; r.top += 2; r.bottom -= 2; r.right = r.left + x; c = CreateSolidBrush(RGB(0, 0, 128)); FillRect(p.hdc, &r, c); DeleteObject(c); r.left = r.right; r.right += w - x; FillRect(p.hdc, &r, GetStockObject(WHITE_BRUSH));
        }
        EndPaint(d, &p); return TRUE;
    case WM_COMMAND:
        if (a != IDOK && a != IDCANCEL) return FALSE;
        if (a == IDOK && attrs >= 0) {
            int now = attrs & _A_SUBDIR ? attrs & ~_A_HIDDEN : 0; for (i = 0; i < 4; i++) if (IsDlgButtonChecked(d, ID_RO + i) && (i == 1 || !(attrs & _A_SUBDIR))) now |= bit[i];
            if (now != (attrs & (_A_SUBDIR | _A_RDONLY | _A_HIDDEN | _A_ARCH | _A_SYSTEM))) { EndDialog(d, 1); if (_dos_setfileattr(place, now & ~_A_SUBDIR)) complain(why(), place); else { char s[MAXP]; strcpy(s, place); parent(s); notify(s, s); } return TRUE; }
        }
        EndDialog(d, 0); return TRUE;
    }
    return FALSE;
}
void properties(void)
{
    char p[MAXP]; int i = -1; struct find_t f; attrs = -1; entry = -1; files = 0;
    if (in_tree) tree_path(p); else { i = list_one(); p[0] = 0; if (i >= 0) list_path(i, p); }
    if (IS_BIN(here) && !in_tree) { if (i < 0) return; entry = i; kind = ent[i].kind; pretty(title, ent[i].name); }
    else if (IS_BIN(p)) { kind = bin_full() ? K_BINFULL : K_BIN; strcpy(title, text(S_BIN)); }
    else if (p[0] && strlen(p) <= 3) { kind = drive_kind(p[0] - 'A'); drive_name(p[0] - 'A', title); strcpy(place, p); }
    else {
        files = in_tree ? tree_files() : list_files(); if (!files) return;
        if (p[0]) { if (_dos_findfirst(p, ALL_FILES, &f)) { complain(why(), p); GlobalFree(files); return; } attrs = f.attrib; kind = i >= 0 ? ent[i].kind : K_FOLDER; pretty(title, last(p)); strcpy(place, p); }
        else { kind = K_FILE; wsprintf(title, text(S_ITEMS), nsel); join(place, here, "X"); }
    }
    dialog(D_PROPS, PropsProc); if (files) GlobalFree(files); files = 0;
}
