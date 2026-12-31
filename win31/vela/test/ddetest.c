/* ddetest.c - talks to the shell as installers do, for the tests.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Each line of C:\DDE.TXT: "E command", or "R item"; the answers go to C:\DDEOUT.TXT. */
#include <windows.h>
#include <dde.h>
#include <string.h>
#undef NULL
#define NULL 0
static HWND shell; static int first, waiting, many; static HFILE out; static char line[400];
static void say(char FAR *s, int n) { _lwrite(out, s, n); }
static void says(char *s) { say(s, strlen(s)); }

LRESULT CALLBACK __export Proc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    switch (msg) {
    case WM_DDE_ACK:
        if (first) { many++; if (!shell) shell = (HWND)a; GlobalDeleteAtom(LOWORD(b)); GlobalDeleteAtom(HIWORD(b)); return 0; }
        says(LOWORD(b) & 0x8000 ? "yes\r\n" : "NO\r\n"); waiting = 0; return 0;
    case WM_DDE_DATA: { char FAR *p = GlobalLock((HGLOBAL)LOWORD(b)); say(p + 4, lstrlen(p + 4)); says("--\r\n"); GlobalUnlock((HGLOBAL)LOWORD(b)); GlobalFree((HGLOBAL)LOWORD(b)); GlobalDeleteAtom(HIWORD(b)); waiting = 0; return 0; }
    case WM_DDE_TERMINATE: waiting = 0; return 0;
    }
    return DefWindowProc(w, msg, a, b);
}
static void wait(void) { MSG m; DWORD end = GetTickCount() + 20000; waiting = 1; while (waiting) { if (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessage(&m); if (GetTickCount() > end) { says("NO ANSWER\r\n"); return; } } }

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    WNDCLASS c; HWND w; ATOM a; HFILE in; char ch; int n = 0; HGLOBAL h; char s[40];
    memset(&c, 0, sizeof c); c.lpfnWndProc = (WNDPROC)Proc; c.hInstance = me; c.lpszClassName = "DdeTest"; RegisterClass(&c);
    w = CreateWindow("DdeTest", "", 0, 0, 0, 0, 0, NULL, NULL, me, NULL); out = _lcreat("C:\\DDEOUT.TXT", 0);
    a = GlobalAddAtom("PROGMAN"); first = 1; SendMessage((HWND)-1, WM_DDE_INITIATE, w, MAKELONG(a, a)); first = 0;
    wsprintf(s, "%d answered, %s\r\n", many, (LPSTR)(FindWindow("Progman", NULL) ? "window" : "no window")); says(s);
    if (shell) {
        BringWindowToTop(shell); ShowWindow(shell, SW_RESTORE); EnableWindow(shell, FALSE);     /* as Windows Setup */
        in = _lopen("C:\\DDE.TXT", OF_READ);
        for (;;) {
            int got = _lread(in, &ch, 1) == 1;
            if (got && ch != '\n') { if (ch != '\r' && n < 399) line[n++] = ch; continue; }
            line[n] = 0; n = 0;
            if (line[0] == 'E') { says(line); says(": "); h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 400); lstrcpy(GlobalLock(h), line + 2); GlobalUnlock(h); PostMessage(shell, WM_DDE_EXECUTE, w, MAKELONG(0, h)); wait(); GlobalFree(h); }
            if (line[0] == 'R') { says(line); says(":\r\n"); PostMessage(shell, WM_DDE_REQUEST, w, MAKELONG(CF_TEXT, GlobalAddAtom(line + 2))); wait(); }
            if (!got) break;
        }
        EnableWindow(shell, TRUE); PostMessage(shell, WM_DDE_TERMINATE, w, 0); wait();
    }
    says("END\r\n"); _lclose(out); return 0;
}
