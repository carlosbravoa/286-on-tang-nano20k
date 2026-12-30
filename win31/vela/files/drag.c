/* drag.c - files that follow the mouse to another folder, a program, or another window
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   They travel as File Manager sends them (WM_DROPFILES), so any program that takes files from it takes them from here. */
#include "files.h"
#include <stdlib.h>

int dragging; static HWND from; static HGLOBAL held; static int kind; static char to[MAXP], first[MAXP]; static HWND over;

static int copies(char *a, char *b)             /* Ctrl copies, Shift moves; else it is moved on the same disk and copied to another */
{
    if (IS_BIN(b)) return 0;
    if (GetAsyncKeyState(VK_CONTROL) < 0) return 1;
    if (GetAsyncKeyState(VK_SHIFT) < 0) return 0;
    return a[0] != b[0];
}
static void look(POINT p)                       /* what is under the mouse: p is of the screen */
{
    HWND w = WindowFromPoint(p); POINT c = p; char home[MAXP]; kind = T_NONE; over = 0;
    if (w != list) list_mark(-1);
    if (w != tree) tree_mark(-1);
    if (w == list || w == tree) {
        ScreenToClient(w, &c); kind = w == list ? list_target(c, to) : tree_target(c, to);
        if (kind == T_PLACE) { strcpy(home, first); parent(home); if (!strcmp(home, to) && !copies(first, to) || !strcmp(first, to)) kind = T_NONE; }     /* it is there already */
    } else if (w && w != frame) {
        while (w && !(GetWindowLong(w, GWL_EXSTYLE) & WS_EX_ACCEPTFILES)) w = GetWindowLong(w, GWL_STYLE) & WS_CHILD ? GetParent(w) : 0;
        if (w && w != frame) { kind = T_OTHER; over = w; }
    }
    SetCursor(LoadCursor(inst, kind == T_NONE ? "NO" : kind == T_PLACE && !copies(first, to) ? "MOVE" : kind == T_PLACE ? "COPY" : "MOVE"));
}
void drag_begin(HWND pane, HGLOBAL files)
{
    POINT p; char FAR *q = (char FAR *)GlobalLock(files); copy(first, q + ((Drop FAR *)q)->first, MAXP); GlobalUnlock(files); AnsiToOem(first, first);
    held = files; from = pane; dragging = 1; SetCapture(pane); SetTimer(pane, 9, 120, NULL); GetCursorPos(&p); look(p);
}
static void stop(void) { dragging = 0; KillTimer(from, 9); ReleaseCapture(); list_mark(-1); tree_mark(-1); SetCursor(LoadCursor(NULL, IDC_ARROW)); }

int drag_message(UINT msg, WPARAM a, LPARAM b)
{
    POINT p; HGLOBAL h; RECT r;
    switch (msg) {
    case WM_MOUSEMOVE: GetCursorPos(&p); look(p); return 1;
    case WM_TIMER:
        if (a != 9) return 0;
        GetCursorPos(&p); GetWindowRect(tree, &r);        /* near its ends the tree moves on */
        if (IsWindowVisible(tree) && p.x >= r.left && p.x < r.right) { if (p.y >= r.top - 20 && p.y < r.top + 10) tree_scroll(-1); else if (p.y < r.bottom + 20 && p.y >= r.bottom - 10) tree_scroll(1); }
        look(p); return 1;
    case WM_LBUTTONUP:
        GetCursorPos(&p); look(p); h = held; held = 0; stop();
        if (kind == T_OTHER) {
            Drop FAR *d = (Drop FAR *)GlobalLock(h); d->at = p; ScreenToClient(over, &p); d->at = p; GetClientRect(over, &r); d->outside = !PtInRect(&r, p); GlobalUnlock(h);
            PostMessage(over, WM_DROPFILES, (WPARAM)h, 0);     /* it frees them */
        } else dropped(h, kind, to);
        return 1;
    case WM_KEYDOWN: if (a == VK_ESCAPE) { stop(); GlobalFree(held); held = 0; } else if (a == VK_CONTROL || a == VK_SHIFT) { GetCursorPos(&p); look(p); } return 1;
    case WM_KEYUP: GetCursorPos(&p); look(p); return 1;
    case WM_RBUTTONDOWN: stop(); GlobalFree(held); held = 0; return 1;
    case WM_VSCROLL: case WM_HSCROLL: case WM_CHAR: case WM_RBUTTONUP: case WM_LBUTTONDOWN: return 1;
    }
    return 0;
}

void dropped(HGLOBAL h, int what, char *place)  /* also from other programs; frees them */
{
    static char one[MAXP], there[MAXP]; char FAR *q; strcpy(there, place);
    if (busy) { MessageBeep(0); GlobalFree(h); return; }
    q = (char FAR *)GlobalLock(h); copy(one, q + ((Drop FAR *)q)->first, MAXP); GlobalUnlock(h); AnsiToOem(one, one);
    if (what == T_PROGRAM) launch(there, one);
    else if (what == T_PLACE) files_do(IS_BIN(there) ? TRASH : copies(one, there) ? COPY : MOVE, h, there);
    GlobalFree(h);
}
