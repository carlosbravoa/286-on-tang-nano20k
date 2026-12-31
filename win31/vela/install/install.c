/* install.c - INSTALL.EXE: puts Vela on the disk, and takes it away again
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   The files are where this program is.  Those that are the same already are left alone.  A program that runs must not be written over,
   because Windows reads parts of it again from its file: the new file then waits as NAME.NW_, and VELAUPD.BAT puts it in its place while
   Windows is away (ExitWindowsExec), or when the user calls it in an early 3.1, which cannot do that. */
#include "../common.h"
#include "../boot.h"
#include <direct.h>
#include <dos.h>
#include "res.h"

static char ini[] = "VELA.INI", system_ini[] = "SYSTEM.INI", driver[] = "286SVGA.DRV", batch[] = "VELAUPD.BAT";
static char *files[] = { "VELA.EXE", "VELAHOOK.DLL", "VELAFILE.EXE", "VELASET.EXE", "VELAFIND.EXE", "INSTALL.EXE" }, *modules[] = { "VELA", "VELAHOOK", "VELAFILE", "VELASET", "VELAFIND", "" };
#define NFILES 6
static HWND dlg; static char from[80], to[80], sys[80], win[80], src_driver[96]; static int waits, again; static char buf[4096];
typedef BOOL (FAR PASCAL *EXITEXEC)(LPSTR, LPSTR);

static int say(char *what, int kind) { return MessageBox(dlg, what, "Vela", kind); }
static BOOL cannot(int id, char *what) { static char msg[240]; wsprintf(msg, text(id), (LPSTR)what); say(msg, MB_OK | MB_ICONEXCLAMATION); return FALSE; }
static void join(char *s, char *dir, char *name) { strcpy(s, dir); if (s[0] && s[strlen(s) - 1] != '\\') strcat(s, "\\"); strcat(s, name); }
static int there(char *s) { static char d[96]; unsigned a; AnsiToOem(s, d); return !_dos_getfileattr(d, &a) && !(a & _A_SUBDIR); }
static void drop(char *s) { static char d[96]; AnsiToOem(s, d); remove(d); }

static int same(char *a, char *b)
{
    HFILE f = _lopen(a, OF_READ), g = _lopen(b, OF_READ); int n = 1, m, ok = f != HFILE_ERROR && g != HFILE_ERROR;
    while (ok && n > 0) { n = _lread(f, buf, 2048); m = _lread(g, buf + 2048, 2048); if (n != m || n < 0 || memcmp(buf, buf + 2048, n)) ok = 0; }
    if (f != HFILE_ERROR) _lclose(f); if (g != HFILE_ERROR) _lclose(g);
    return ok;
}
static BOOL copy_file(char *a, char *b)         /* whole or not at all */
{
    static char t[96], o[2][96]; char *p, *cut = t; HFILE f, g; int n = 1, ok; strcpy(t, b); for (p = t; *p; p++) if (*p == '\\') cut = p + 1;
    strcpy(cut, "VELATMP.$$$"); f = _lopen(a, OF_READ); if (f == HFILE_ERROR) return FALSE;
    g = _lcreat(t, 0); ok = g != HFILE_ERROR;
    while (ok && n > 0) { n = _lread(f, buf, sizeof buf); if (n < 0 || n > 0 && _lwrite(g, buf, n) != n) ok = 0; }
    _lclose(f); if (g != HFILE_ERROR && _lclose(g)) ok = 0;
    AnsiToOem(t, o[0]); AnsiToOem(b, o[1]); if (ok) { remove(o[1]); ok = !rename(o[0], o[1]); }
    if (!ok) remove(o[0]);
    return ok;
}
static void later(char *line)                   /* one more line of the batch file */
{
    static char s[96], l[200]; HFILE f; join(s, win, batch); f = waits ? _lopen(s, OF_WRITE) : _lcreat(s, 0); if (f == HFILE_ERROR) return;
    if (!waits) _lwrite(f, "@echo off\r\n", 11);
    _llseek(f, 0, 2); AnsiToOem(line, l); strcat(l, "\r\n"); _lwrite(f, l, strlen(l)); _lclose(f); waits = 1;
}
static BOOL put(char *a, char *b, int used)     /* a in the place of b */
{
    static char w[96], l[200]; char *p, *dot = 0;
    if (!lstrcmpi(a, b) || same(a, b)) return TRUE;
    if (!used) return copy_file(a, b) || cannot(S_NO_WRITE, b);
    strcpy(w, b); for (p = w; *p; p++) if (*p == '.') dot = p; else if (*p == '\\') dot = 0;
    strcpy(dot ? dot : p, ".NW_"); if (!copy_file(a, w)) return cannot(S_NO_WRITE, w);
    wsprintf(l, "copy %s %s > nul", (LPSTR)w, (LPSTR)b); later(l); wsprintf(l, "del %s", (LPSTR)w); later(l); return TRUE;
}
static int runs(int i) { static char s[96], t[96]; HMODULE m = modules[i][0] ? GetModuleHandle(modules[i]) : 0; if (!m) return 0; GetModuleFileName(m, s, sizeof s); join(t, to, files[i]); return !lstrcmpi(s, t); }

/* ---- run= in WIN.INI ---- */
static int started(void)                        /* Vela is in it */
{
    static char s[256]; char *p = s, *e; GetProfileString("windows", "run", "", s, sizeof s);
    while (*p) { while (*p == ' ' || *p == ',') p++; for (e = p; *e && *e != ' ' && *e != ','; e++) ; if (*e) *e++ = 0; if (*p && is_vela(p)) return 1; p = e; }
    return 0;
}
static BOOL start_with(char *vela)              /* 0: not any more */
{
    static char s[256], out[400]; char *p = s, *e; GetProfileString("windows", "run", "", s, sizeof s); strcpy(out, vela ? vela : "");
    while (*p) { while (*p == ' ' || *p == ',') p++; for (e = p; *e && *e != ' ' && *e != ','; e++) ; if (*e) *e++ = 0; if (*p && !is_vela(p)) { if (out[0]) strcat(out, " "); strcat(out, p); } p = e; }
    return WriteProfileString("windows", "run", out);
}

/* ---- the display driver ---- */
static int our_driver(char *s) { GetPrivateProfileString("boot", "display.drv", "", s, 64, system_ini); return !lstrcmpi(s, driver); }
static BOOL set_driver(int on)
{
    static char s[64], d[96]; int ours = our_driver(s);
    if (on) {
        join(d, sys, driver); if (src_driver[0] && !put(src_driver, d, ours && GetModuleHandle("DISPLAY"))) return FALSE;
        if (ours) return TRUE;
        WritePrivateProfileString("Vela", "Display", s, ini); again = 1; return WritePrivateProfileString("boot", "display.drv", "286svga.drv", system_ini) || cannot(S_NO_WRITE, system_ini);
    }
    if (!ours) return TRUE;
    GetPrivateProfileString("Vela", "Display", "vga.drv", s, sizeof s, ini); again = 1; look_set(0); return WritePrivateProfileString("boot", "display.drv", s, system_ini) || cannot(S_NO_WRITE, system_ini);
}

/* ---- all of it ---- */
static BOOL install(void)
{
    static char a[96], b[96], s[64]; int i, n, was = shell_on(), shell = IsDlgButtonChecked(dlg, ID_SHELL), drv = IsDlgButtonChecked(dlg, ID_DRIVER), look = IsDlgButtonChecked(dlg, ID_LOOK); HCURSOR old;
    GetDlgItemText(dlg, ID_FOLDER, to, 60); AnsiUpper(to); n = strlen(to); if (n > 3 && to[n - 1] == '\\') to[n - 1] = 0;
    for (i = 0; i < NFILES; i++) { join(a, from, files[i]); if (!there(a)) return cannot(S_MISSING, files[i]); }
    if (strlen(to) < 4 || strchr(to, ' ') || !make_folder(to)) { SetFocus(GetDlgItem(dlg, ID_FOLDER)); return cannot(S_NO_FOLDER, to); }
    if (drv && !our_driver(s) && say(text(S_DRIVER_ASK), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return FALSE;
    old = SetCursor(LoadCursor(NULL, IDC_WAIT)); waits = again = 0; join(a, win, batch); drop(a);
    for (i = 0; i < NFILES; i++) { join(a, from, files[i]); join(b, to, files[i]); if (!put(a, b, runs(i))) { SetCursor(old); return FALSE; } }
    WritePrivateProfileString("Vela", "Language", lang == SPANISH ? "es" : "en", ini); join(b, to, "VELA.EXE");
    if ((shell || was) && !shell_is(shell, b) || !start_with(IsDlgButtonChecked(dlg, ID_BESIDE) ? b : 0)) { SetCursor(old); return cannot(S_NO_WRITE, "SYSTEM.INI, WIN.INI"); }
    if (shell != was) again = 1;
    if (IsWindowEnabled(GetDlgItem(dlg, ID_DRIVER)) && !set_driver(drv)) { SetCursor(old); return FALSE; }
    if (IsWindowEnabled(GetDlgItem(dlg, ID_LOOK)) && look != look_on()) { look_set(look); again = 1; }
    SetCursor(old); return TRUE;
}
static BOOL take_away(void)
{
    static char s[96], l[120]; int i;
    if (say(text(S_REMOVE_ASK), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return FALSE;
    GetPrivateProfileString("Vela", "Folder", from, to, sizeof to, ini); waits = 0; again = shell_on(); join(s, win, batch); drop(s);
    if (shell_on() && !shell_is(0, "") || !start_with(0)) return cannot(S_NO_WRITE, "SYSTEM.INI, WIN.INI");
    GetPrivateProfileString("Vela", "Display", "", s, 64, ini);           /* a driver that was there before Vela stays */
    if (s[0]) { if (!set_driver(0)) return FALSE; WritePrivateProfileString("Vela", "Display", NULL, ini); } else if (look_on()) { look_set(0); again = 1; }
    for (i = 0; i < NFILES; i++) {
        join(s, to, files[i]); if (!there(s)) continue;
        if (runs(i) || i == NFILES - 1 && !lstrcmpi(from, to)) { wsprintf(l, "del %s", (LPSTR)s); later(l); } else drop(s);
    }
    WritePrivateProfileString("Vela", "Folder", NULL, ini); if (waits) { wsprintf(l, "rd %s", (LPSTR)to); later(l); } else { AnsiToOem(to, s); rmdir(s); }
    return TRUE;
}
static void finish(int ask, int plain_text, int after, int wait_text)
{
    static char s[96], l[120], c[80]; EXITEXEC leave = (EXITEXEC)GetProcAddress(GetModuleHandle("USER"), "ExitWindowsExec"); int can = GetProcAddress(GetModuleHandle("USER"), "GetWindowPlacement") != 0;
    if (waits) {
        join(s, win, batch);
        wsprintf(l, "del %s", (LPSTR)s); later(l);
        if (!leave) { cannot(wait_text, s); return; }
        if (say(text(ask), MB_YESNO | MB_ICONQUESTION) != IDYES) { cannot(wait_text, s); return; }
        { char FAR *e = GetDOSEnvironment(); strcpy(c, "C:\\COMMAND.COM"); for (; *e; e += lstrlen(e) + 1) if (!_fmemcmp(e, "COMSPEC=", 8)) copy(c, e + 8, sizeof c); }
        wsprintf(l, "/C %s", (LPSTR)s); if (!leave(c, l)) cannot(wait_text, s);
        return;
    }
    if (!again) { say(text(plain_text), MB_OK | MB_ICONINFORMATION); return; }
    if (!can) { say(text(after), MB_OK | MB_ICONINFORMATION); return; }
    if (say(text(ask), MB_YESNO | MB_ICONQUESTION) == IDYES) ExitWindows(EW_RESTARTWINDOWS, 0);
}

static int installed(void) { static char s[96], d[80]; GetPrivateProfileString("Vela", "Folder", "", d, sizeof d, ini); if (!d[0]) return shell_on() || started(); join(s, d, "VELA.EXE"); return there(s); }
BOOL CALLBACK __export MainProc(HWND d, UINT msg, WPARAM w, LPARAM l)
{
    static char s[96]; RECT r; int has;
    switch (msg) {
    case WM_INITDIALOG:
        dlg = d; GetWindowRect(d, &r); SetWindowPos(d, NULL, (GetSystemMetrics(SM_CXSCREEN) - r.right + r.left) / 2, max((GetSystemMetrics(SM_CYSCREEN) - 28 - r.bottom + r.top) / 2, 0), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        CheckRadioButton(d, ID_ENGLISH, ID_SPANISH, lang == SPANISH ? ID_SPANISH : ID_ENGLISH); GetPrivateProfileString("Vela", "Folder", "C:\\VELA", s, 60, ini); SetDlgItemText(d, ID_FOLDER, s); SendDlgItemMessage(d, ID_FOLDER, EM_LIMITTEXT, 50, 0);
        CheckRadioButton(d, ID_SHELL, ID_NEITHER, started() ? ID_BESIDE : ID_SHELL); has = our_driver(s); CheckDlgButton(d, ID_DRIVER, has); EnableWindow(GetDlgItem(d, ID_DRIVER), src_driver[0] || has);
        CheckDlgButton(d, ID_LOOK, look_on()); EnableWindow(GetDlgItem(d, ID_LOOK), has); EnableWindow(GetDlgItem(d, ID_REMOVE), installed()); return TRUE;
    case WM_QUERYDRAGICON: return (BOOL)LoadIcon(inst, "VELA");
    case WM_COMMAND:
        switch (w) {
        case ID_ENGLISH: case ID_SPANISH: if (HIWORD(l) == BN_CLICKED && (w == ID_SPANISH) != (lang == SPANISH)) { lang = w == ID_SPANISH ? SPANISH : ENGLISH; EndDialog(d, 2); } return TRUE;     /* the window again, in the other language */
        case ID_DRIVER: EnableWindow(GetDlgItem(d, ID_LOOK), IsDlgButtonChecked(d, ID_DRIVER)); return TRUE;
        case IDOK: if (install()) { WritePrivateProfileString("Vela", "Folder", to, ini); finish(S_DONE_ASK, S_DONE, S_DONE_LATER, S_WAITS); if (!waits && !again && !FindWindow("VelaBar", NULL)) { join(s, to, "VELA.EXE"); WinExec(s, SW_SHOWNORMAL); } EndDialog(d, 1); } return TRUE;
        case ID_REMOVE: if (take_away()) { finish(S_REMOVED_ASK, S_REMOVED, S_REMOVED_LATER, S_WAITS_REMOVE); EndDialog(d, 1); } return TRUE;
        case IDCANCEL: EndDialog(d, 0); return TRUE;
        }
    }
    return FALSE;
}

int PASCAL WinMain(HINSTANCE me, HINSTANCE before, LPSTR args, int how)
{
    char s[8], *p, *cut = from; FARPROC f; inst = me; if (before) return 0;
    GetModuleFileName(me, from, sizeof from); for (p = from; *p; p++) if (*p == '\\') cut = p;
    if (cut == from + 2) cut++;
    *cut = 0; GetSystemDirectory(sys, sizeof sys); GetWindowsDirectory(win, sizeof win);
    join(src_driver, from, driver); if (!there(src_driver)) { strcpy(src_driver, from); if ((p = strrchr(src_driver, '\\')) != 0) p[1] = 0; strcat(src_driver, "SVGA\\286SVGA.DRV"); if (!there(src_driver)) src_driver[0] = 0; }      /* on the card it is beside this folder */
    GetPrivateProfileString("Vela", "Language", "en", s, sizeof s, ini); if (s[0] == 'e' && s[1] == 's') lang = SPANISH;
    f = MakeProcInstance((FARPROC)MainProc, me); while (DialogBox(me, MAKEINTRESOURCE(lang + D_MAIN), NULL, (DLGPROC)f) == 2) ;
    FreeProcInstance(f); return 0;
}
