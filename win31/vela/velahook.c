/* velahook.c - VELAHOOK.DLL: the part of Vela that runs inside every program
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Windows calls these functions in whatever program does something with a window.  They only leave a message for the
   taskbar, with two exceptions: the task list of Windows is not started, and a window that is being maximised is told
   that the screen ends above the taskbar.  For that, all messages have to be seen, but only from the moment a window
   changes its state until the next message, which is that question (WM_GETMINMAXINFO) if it is being maximised. */
#include <windows.h>
#include "velahook.h"
#undef NULL
#define NULL 0

typedef struct { LPARAM l; WPARAM w; UINT msg; HWND h; } SENT;     /* WH_CALLWNDPROC */

static HWND bar; static int bar_height, on, armed; static HOOKPROC next_cbt, next_shell, next_sent;     /* the calls of Windows 3.0: early versions of 3.1 have no others */

LRESULT CALLBACK __export __loadds SentProc(int code, WPARAM w, LPARAM l);
static void disarm(void) { if (armed) { armed = 0; UnhookWindowsHook(WH_CALLWNDPROC, (HOOKPROC)SentProc); } }

LRESULT CALLBACK __export __loadds SentProc(int code, WPARAM w, LPARAM l)
{
    SENT FAR *s = (SENT FAR *)l; LRESULT r = DefHookProc(code, w, l, &next_sent);
    if (code >= 0 && armed) {
        if (s->msg == WM_GETMINMAXINFO && (GetWindowLong(s->h, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
            ((MINMAXINFO FAR *)s->l)->ptMaxSize.y -= bar_height;
        disarm();
    }
    return r;
}

LRESULT CALLBACK __export __loadds CbtProc(int code, WPARAM w, LPARAM l)
{
    if (code == HCBT_MINMAX) {
        int to = LOWORD(l);
        if (to != SW_MINIMIZE && to != SW_SHOWMINNOACTIVE && to != SW_SHOWMINIMIZED && !armed && !(GetWindowLong((HWND)w, GWL_STYLE) & WS_CHILD))
            next_sent = SetWindowsHook(WH_CALLWNDPROC, (HOOKPROC)SentProc), armed = 1;
        PostMessage(bar, WM_VELA, V_WINDOWS, 0);
    }
    else if (code == HCBT_ACTIVATE) PostMessage(bar, WM_VELA, V_WINDOWS, 0);
    else if (code == HCBT_SYSCOMMAND && (w & 0xFFF0) == SC_TASKLIST) { PostMessage(bar, WM_VELA, V_START, 0); return 1; }
    return DefHookProc(code, w, l, &next_cbt);
}

LRESULT CALLBACK __export __loadds ShellProc(int code, WPARAM w, LPARAM l)
{
    if (code == HSHELL_WINDOWCREATED || code == HSHELL_WINDOWDESTROYED) PostMessage(bar, WM_VELA, V_WINDOWS, 0);
    return DefHookProc(code, w, l, &next_shell);
}

BOOL FAR PASCAL __export __loadds HookVela(HWND h, int height)
{
    disarm();
    if (on) { UnhookWindowsHook(WH_CBT, (HOOKPROC)CbtProc); UnhookWindowsHook(WH_SHELL, (HOOKPROC)ShellProc); }
    on = h != 0; bar = h; bar_height = height;
    if (on) { next_cbt = SetWindowsHook(WH_CBT, (HOOKPROC)CbtProc); next_shell = SetWindowsHook(WH_SHELL, (HOOKPROC)ShellProc); }
    return TRUE;
}

int FAR PASCAL LibMain(HINSTANCE h, WORD ds, WORD heap, LPSTR line) { if (heap) UnlockData(0); return 1; }
int FAR PASCAL __export WEP(int why) { return 1; }
