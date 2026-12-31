/* velahook.h - what VELA.EXE and VELAHOOK.DLL tell each other.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#define WM_VELA (WM_USER + 40)                  /* to the taskbar: wParam is one of these, lParam a window */
#define V_WINDOWS 1                             /* a window was made, destroyed or activated */
#define V_START   2                             /* Ctrl+Esc, or a double click on the desktop */
#define V_FOCUS   3                             /* to the window that has the keyboard: lParam does not want to be the active one */
#define V_SETTINGS 4                            /* from VELASET: VELA.INI has changed */
typedef BOOL (FAR PASCAL *VELAHOOK)(HWND bar, int height);      /* "HookVela" (not the name of the DLL: that is ordinal 0); bar 0: off */
