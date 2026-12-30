/* dos.c - paths, drives, names, numbers and dates
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "files.h"
#include <dos.h>
#include <direct.h>
#include <stdlib.h>
#include <toolhelp.h>

/* ---- paths ---- */
void join(char *to, char *dir, char FAR *name) { int n = strlen(dir); if (to != dir) strcpy(to, dir); if (n && to[n - 1] != '\\') to[n++] = '\\'; while ((to[n++] = *name++) != 0) ; }
char *last(char *p) { char *b = p; for (; *p; p++) if (*p == '\\') b = p + 1; return b; }
void parent(char *p) { char *b; if (strlen(p) <= 3) { *p = 0; return; } b = last(p); if (b - p > 3) b--; *b = 0; }

void pretty(char FAR *to, char FAR *name)
{
    char FAR *p = to; int high = 0;
    for (; (*p = *name) != 0; p++, name++) { if (*p & 0x80) high = 1; else if (p != to && *p >= 'A' && *p <= 'Z') *p += 32; }
    if (high) { OemToAnsi(to, to); AnsiLower(to + 1); }
}
void show_path(char *to, char *p)
{
    char one[MAXP], *q; int i;
    if (IS_COMPUTER(p) || IS_BIN(p)) { strcpy(to, text(*p ? S_BIN : S_COMPUTER)); return; }
    memcpy(to, p, 3); to[3] = 0; to += 3;
    for (p += 3; *p; ) { for (q = p, i = 0; *q && *q != '\\'; q++) one[i++] = *q; one[i] = 0; pretty(to, one); to += strlen(to); p = q; if (*p) { p++; *to++ = '\\'; *to = 0; } }
}

/* ---- drives ---- */
static u8 kinds[26], known[26]; static char label[26][12];

static int is_cd(int d)
{
    union REGS r; r.x.ax = 0x1500; r.x.bx = 0; int86(0x2F, &r, &r); if (!r.x.bx) return 0;
    r.x.ax = 0x150B; r.x.cx = d; r.x.bx = 0; int86(0x2F, &r, &r); return r.x.bx == 0xADAD && r.x.ax;
}
static int other_name(int d)                    /* one floppy drive answers to A and B */
{
    union REGS r; r.x.ax = 0x440E; r.x.bx = d + 1; intdos(&r, &r); return !r.x.cflag && r.h.al;
}
int drive_kind(int d)                           /* 0: there is none */
{
    int t; if (known[d]) return kinds[d];
    known[d] = 1; t = GetDriveType(d);
    if (t == DRIVE_REMOVABLE && d == 1 && other_name(1)) t = 0;
    return kinds[d] = !t ? 0 : t == DRIVE_REMOVABLE ? K_FLOPPY : is_cd(d) ? K_CD : t == DRIVE_REMOTE ? K_NET : K_DISK;
}
int is_fixed(char *place) { return place[0] && place[0] != '*' && drive_kind(place[0] - 'A') == K_DISK; }
void drives_look(void)                          /* again */
{
    int d; struct find_t f; char s[8], *p; memset(known, 0, sizeof known);
    for (d = 0; d < 26; d++) {
        label[d][0] = 0; if (drive_kind(d) != K_DISK) continue;
        strcpy(s, "A:\\*.*"); s[0] += d; if (_dos_findfirst(s, _A_VOLID, &f) || !(f.attrib & _A_VOLID)) continue;
        for (p = f.name; *p; p++) if (*p == '.') memmove(p, p + 1, strlen(p));
        f.name[11] = 0; strcpy(label[d], f.name);
    }
}
void drive_name(int d, char *to)
{
    char s[24]; int k = drive_kind(d);
    if (label[d][0]) pretty(s, label[d]); else copy(s, text(k == K_FLOPPY ? S_FLOPPY : k == K_CD ? S_CD : k == K_NET ? S_NET : S_DISK), sizeof s);
    wsprintf(to, "%s (%c:)", (LPSTR)s, d + 'A');
}

/* ---- names ---- */
int kind_of(char FAR *name, int attr)
{
    static struct { char *ends; u8 kind; } t[] = {
        { "EXE ", K_PROGRAM }, { "COM BAT PIF ", K_DOSPROG }, { "TXT LOG ME  1ST DIZ NFO C   H   ASM PAS BAS ", K_TEXT }, { "DOC WRI RTF ", K_DOC },
        { "BMP PCX GIF JPG JPE TIF PNG ICO MSP DIB RLE TGA ", K_PICTURE }, { "WAV MID MOD MP3 MP2 S3M VOC RMI XM  ", K_SOUND }, { "HLP ", K_HELP }, { "FON TTF FOT FNT ", K_FONT },
        { "INI INF CFG REG ", K_SETTINGS }, { "DLL DRV SYS 386 VXD CPL OVL BIN VBX ", K_SYSTEM }, { "ZIP ARJ LZH RAR ARC CAB ", K_ARCHIVE } };
    char e[4]; int i, k; char *p;
    if (attr & _A_SUBDIR) return K_FOLDER;
    while (*name && *name != '.') name++;
    if (!*name) return K_FILE;
    for (i = 0, name++; i < 3; i++) e[i] = *name ? *name++ : ' ';
    for (k = 0; k < sizeof t / sizeof t[0]; k++) for (p = t[k].ends; *p; p += 4) if (p[0] == e[0] && p[1] == e[1] && p[2] == e[2]) return t[k].kind;
    return K_FILE;
}
int valid_name(char *s)                         /* for DOS: 8 and 3 */
{
    int n = 0, e = -1; char *p;
    for (p = s; *p; p++) {
        if (*p == '.') { if (e >= 0 || !n) return 0; e = 0; continue; }
        if ((u8)*p <= ' ' || strchr("\"/\\[]:|<>+=;,*?", *p)) return 0;
        if (e >= 0) { if (++e > 3) return 0; } else if (++n > 8) return 0;
    }
    if (e == 0) p[-1] = 0;                      /* a point at the end means nothing */
    return n > 0;
}
int why(void)                                   /* the last error of DOS, with all it knows */
{
    union REGS r; struct SREGS s; segread(&s); r.x.ax = 0x5900; r.x.bx = 0; intdosx(&r, &r, &s); return r.x.ax;
}
int is_there(char *path) { unsigned a; return strlen(path) <= 3 || !_dos_getfileattr(path, &a); }

/* ---- numbers and dates, as Control Panel has them ---- */
static char thousand[4], point[4], date_sep[4], time_sep[4], am[8], pm[8]; static int date_order, clock24;
void formats(void)
{
    GetProfileString("intl", "sThousand", ",", thousand, sizeof thousand); GetProfileString("intl", "sDecimal", ".", point, sizeof point);
    GetProfileString("intl", "sDate", "/", date_sep, sizeof date_sep); GetProfileString("intl", "sTime", ":", time_sep, sizeof time_sep);
    GetProfileString("intl", "s1159", "AM", am, sizeof am); GetProfileString("intl", "s2359", "PM", pm, sizeof pm);
    date_order = GetProfileInt("intl", "iDate", 0); clock24 = GetProfileInt("intl", "iTime", 0);
}
void comma(u32 v, char *to)
{
    char s[12]; int n, i; wsprintf(s, "%lu", v); n = strlen(s);
    for (i = 0; i < n; i++) { *to++ = s[i]; if (n - i > 1 && (n - i) % 3 == 1 && thousand[0]) *to++ = thousand[0]; }
    *to = 0;
}
void kb_text(u32 v, char *to) { comma((v >> 10) + ((v & 1023) != 0), to); strcat(to, " KB"); }
void size_text(u32 v, char *to)                 /* for people */
{
    if (v < 1024) { comma(v, to); strcat(to, v == 1 ? " byte" : " bytes"); }
    else if (v < 1048576L) kb_text(v, to);
    else { u32 t = (v >> 10) * 10 / 1024; char s[4]; comma(t / 10, to); strcat(to, point); wsprintf(s, "%d MB", (int)(t % 10)); strcat(to, s); }
}
void date_text(u16 v, char *to)
{
    int d = v & 31, m = v >> 5 & 15, y = 1980 + (v >> 9); if (!v) { *to = 0; return; }
    if (date_order == 2) wsprintf(to, "%d%s%02d%s%02d", y, (LPSTR)date_sep, m, (LPSTR)date_sep, d); else wsprintf(to, "%d%s%02d%s%d", date_order ? d : m, (LPSTR)date_sep, date_order ? m : d, (LPSTR)date_sep, y);
}
void time_text(u16 v, char *to)
{
    int h = v >> 11, m = v >> 5 & 63;
    if (clock24) wsprintf(to, "%d%s%02d", h, (LPSTR)time_sep, m); else wsprintf(to, "%d%s%02d %s", h % 12 ? h % 12 : 12, (LPSTR)time_sep, m, (LPSTR)(h < 12 ? am : pm));
}

/* ---- programs ---- */
int running(char *path)                         /* or a library, font or driver in use: its file must stay */
{
    MODULEENTRY m; HINSTANCE t; BOOL (WINAPI *first)(MODULEENTRY FAR *), (WINAPI *next)(MODULEENTRY FAR *); int r = kind_of(last(path), 0); char s[MAXP]; UINT old; if (r != K_PROGRAM && r != K_SYSTEM && r != K_FONT) return 0;
    r = 0;    OemToAnsi(path, s); old = SetErrorMode(SEM_NOOPENFILEERRORBOX); t = LoadLibrary("TOOLHELP.DLL"); SetErrorMode(old); if (t < HINSTANCE_ERROR) return 0;
    first = (void FAR *)GetProcAddress(t, "ModuleFirst"); next = (void FAR *)GetProcAddress(t, "ModuleNext"); m.dwSize = sizeof m;
    if (first && next && first(&m)) do if (!lstrcmpi(m.szExePath, s)) r = 1; while (!r && next(&m));
    FreeLibrary(t); return r;
}
static void go_to(char *dir) { unsigned n; if (!dir[0]) return; _dos_setdrive(dir[0] - '@', &n); chdir(dir); }

int launch(char *path, char *with)              /* a program, with a file; or a document */
{
    static char line[2 * MAXP + 4], prog[MAXP + 64], dir[MAXP], home[MAXP], file[MAXP]; int r;
    strcpy(dir, with ? with : path); parent(dir); GetWindowsDirectory(home, sizeof home); OemToAnsi(path, line); strcpy(file, line);
    SetCursor(LoadCursor(NULL, IDC_WAIT));
    if ((r = kind_of(last(path), 0)) == K_PROGRAM || r == K_DOSPROG) {
        if (with) { strcat(line, " "); OemToAnsi(with, line + strlen(line)); }
        go_to(dir); r = WinExec(line, SW_SHOWNORMAL); go_to(home);
    } else if (early) {                         /* its ShellExecute opens them minimised */
        prog[0] = 0; go_to(dir); r = (int)FindExecutable(file, dir, prog); if (r > 32) { strcat(prog, " "); strcat(prog, file); r = WinExec(prog, SW_SHOWNORMAL); } go_to(home);
    } else { OemToAnsi(dir, dir); r = (int)ShellExecute(frame, NULL, file, NULL, dir, SW_SHOWNORMAL); }
    SetCursor(LoadCursor(NULL, IDC_ARROW)); if (r > 32) return 1;
    pretty(prog, last(path));
    wsprintf(line, text(r == 2 || r == 3 ? S_NOT_FOUND : r == 8 || r == 0 ? S_MEMORY : r == 31 ? S_NO_PROGRAM : S_CANNOT), (LPSTR)prog, r); say(line, MB_OK | MB_ICONEXCLAMATION); return 0;
}
