/* boot.c - the line shell= of SYSTEM.INI, and the second set of buttons of our display driver
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "common.h"
#include <direct.h>
#include <dos.h>
#include "boot.h"
static char boot[] = "boot", shell_key[] = "shell", system_ini[] = "SYSTEM.INI", ini[] = "VELA.INI", progman[] = "progman.exe";

int is_vela(char *file) { char *p, *base = file; for (p = file; *p; p++) if (*p == '\\' || *p == ':') base = p + 1; return !lstrcmpi(base, "VELA.EXE") || !lstrcmpi(base, "VELA"); }
int shell_on(void) { static char s[128]; GetPrivateProfileString(boot, shell_key, "", s, sizeof s, system_ini); return is_vela(first_word(s)); }
BOOL shell_set(int on)
{
    static char me[144]; char *p, *cut = me; GetModuleFileName(inst, me, 128); for (p = me; *p; p++) if (*p == '\\') cut = p + 1;
    strcpy(cut, "VELA.EXE"); return shell_is(on, me);
}
BOOL shell_is(int on, char *me)                 /* what was there is kept in VELA.INI */
{
    static char s[128]; GetPrivateProfileString(boot, shell_key, progman, s, sizeof s, system_ini);
    if (on) { if (!is_vela(first_word(s))) WritePrivateProfileString("Vela", "Shell", s, ini); return WritePrivateProfileString(boot, shell_key, me, system_ini); }
    GetPrivateProfileString("Vela", "Shell", progman, s, sizeof s, ini); return WritePrivateProfileString(boot, shell_key, is_vela(first_word(s)) ? progman : s, system_ini);
}

/* Windows takes its buttons from the display driver when it starts */
int has_look(void) { HMODULE d = GetModuleHandle("DISPLAY"); return d && FindResource(d, MAKEINTRESOURCE(36754U), RT_BITMAP) != 0; }
int look_on(void) { char b[8]; GetPrivateProfileString("286svga", "look", "", b, sizeof b, system_ini); return (b[0] | 32) == 'v' && (b[1] | 32) == 'e'; }
BOOL look_set(int on) { return WritePrivateProfileString("286svga", "look", on ? (LPSTR)"vela" : NULL, system_ini); }

/* the folder for documents, without \ at the end but for C:\ */
void documents_dir(char *s)                     /* 66 characters */
{
    int n; GetPrivateProfileString("Vela", "Documents", "", s, 66, ini);
    if (!s[0]) { GetWindowsDirectory(s, 66); strcpy(s + 3, "DOCUMENT"); }       /* on the disk of Windows */
    n = strlen(s); if (n > 3 && s[n - 1] == '\\') s[n - 1] = 0;
}

BOOL make_folder(char *s)                /* and those it is in */
{
    static char d[80]; char *p; unsigned a; AnsiToOem(s, d); if (strlen(d) < 3 || d[1] != ':' || d[2] != '\\') return FALSE;
    for (p = d + 3; ; p++) if (!*p || *p == '\\') { char c = *p; *p = 0; if (p > d + 3 && _dos_getfileattr(d, &a) && mkdir(d)) return FALSE; if (!(*p = c)) break; }
    return strlen(d) == 3 || !_dos_getfileattr(d, &a) && a & _A_SUBDIR;
}
