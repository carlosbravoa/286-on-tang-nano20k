/* shell.c - Vela in the place of Program Manager
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   Windows starts the program of the line shell= in SYSTEM.INI.  That one starts the programs of load= and run= and of the
   startup group.  Installers ask "PROGMAN" by DDE for groups and items (Shell Dynamic Data Exchange Interface, in the
   Programmer's Reference of the SDK), and DOS windows ask "Shell" for the name, directory and icon they were started with.
   A window that is not seen, of the class "Progman", answers both, but not while Program Manager itself is there. */
#include "vela.h"
#include <dde.h>
#include <shellapi.h>
#include <stdlib.h>
#include "groups.h"
#include "res.h"
#ifndef WM_SETHOTKEY
#define WM_SETHOTKEY 0x32
#endif

int is_shell; HWND pm; static int current = -1;         /* the group for new items */

/* ---- the line shell= ---- */
static char boot[] = "boot", shell_key[] = "shell", system_ini[] = "SYSTEM.INI", ini[] = "VELA.INI", progman[] = "progman.exe";
static int is_vela(char *file) { char *p, *base = file; for (p = file; *p; p++) if (*p == '\\' || *p == ':') base = p + 1; return !lstrcmpi(base, "VELA.EXE") || !lstrcmpi(base, "VELA"); }
int shell_on(void) { static char s[128]; GetPrivateProfileString(boot, shell_key, "", s, sizeof s, system_ini); return is_vela(first_word(s)); }
BOOL shell_set(int on)
{
    static char s[128], me[128]; GetModuleFileName(inst, me, sizeof me); GetPrivateProfileString(boot, shell_key, progman, s, sizeof s, system_ini);
    if (on) { if (!is_vela(first_word(s))) WritePrivateProfileString("Vela", "Shell", s, ini); return WritePrivateProfileString(boot, shell_key, me, system_ini); }
    GetPrivateProfileString("Vela", "Shell", progman, s, sizeof s, ini); return WritePrivateProfileString(boot, shell_key, is_vela(first_word(s)) ? progman : s, system_ini);
}

/* ---- when Windows starts ---- */
static void breathe(void) { MSG m; while (PeekMessage(&m, NULL, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) { PostQuitMessage(m.wParam); return; } TranslateMessage(&m); DispatchMessage(&m); } }
static void start(char *line, int how)          /* a program or document, with its directory as the working one; Vela itself is there already */
{
    static char dir[128]; int k, cut = 0;
    if (!*line || is_vela(first_word(line))) return;
    copy(dir, first_word(line), sizeof dir); for (k = 0; dir[k]; k++) if (dir[k] == '\\') cut = k + (k == 2);
    dir[cut] = 0; run(line, dir, how); breathe();
}
static void start_list(char *key, int how)
{
    static char line[256]; char *p = line, *end; GetProfileString("windows", key, "", line, sizeof line);
    while (*p) { while (*p == ' ' || *p == ',') p++; for (end = p; *end && *end != ' ' && *end != ','; end++) ; if (*end) *end++ = 0; start(p, how); p = end; }
}
static int same_name(char FAR *a, char FAR *b)  /* spaces and capitals make no difference: "Start Up" */
{
    static char s[2][40]; int k, n; char FAR *p; for (k = 0; k < 2; k++) { for (p = k ? b : a, n = 0; *p && n < 39; p++) if (*p != ' ') s[k][n++] = *p; s[k][n] = 0; } return !lstrcmpi(s[0], s[1]);
}
static int startup_group(void)                  /* its name depends on the language of Windows, unless PROGMAN.INI says it */
{
    static char *names[] = { "StartUp", "Inicio", "Autostart", "D\351marrage", "Esecuzione automatica", "Iniciar", "Opstarten", "Autostart", "Start" }; static char s[40]; static u8 sorted[MAX_GROUPS]; int i, k, n = groups_read(sorted);
    GetPrivateProfileString("Settings", "startup", "", s, sizeof s, group_ini());
    for (k = 0; k < (s[0] ? 1 : sizeof names / sizeof names[0]); k++) for (i = 0; i < n; i++) if (same_name(group_name(sorted[i]), s[0] ? s : names[k])) return sorted[i];
    return -1;
}
void shell_startup(char FAR *args)
{
    static char line[128]; int g, i, k, n = 0; Def FAR *d; static u8 order[MAX_ITEMS]; static Shortcut s;
    int skip = GetAsyncKeyState(VK_SHIFT) < 0;
    start_list("load", SW_SHOWMINNOACTIVE); start_list("run", SW_SHOWNORMAL);
    while (*args == ' ') args++;
    copy(line, args, sizeof line); start(line, SW_SHOWNORMAL);
    if (skip || GetAsyncKeyState(VK_SHIFT) < 0 || (g = startup_group()) < 0) return;
    for (i = 0; i < MAX_ITEMS; i++) if ((d = group_item(&grp[g], i)) != 0) {    /* as the icons stand in Program Manager: row by row */
        for (k = n++; k; k--) { Def FAR *e = group_item(&grp[g], order[k - 1]); if (e->pt[1] / 40 < d->pt[1] / 40 || e->pt[1] / 40 == d->pt[1] / 40 && e->pt[0] <= d->pt[0]) break; order[k] = order[k - 1]; }
        order[k] = i;
    }
    for (i = 0; i < n; i++) { if (group_get(g, order[i], &s) && !is_vela(first_word(s.command))) group_run(ID_ITEM + g * MAX_ITEMS + order[i]); breathe(); }
}

/* ---- what was started: DOS windows ask ---- */
#define RAN 6
static struct { HINSTANCE h; Shortcut s; } FAR *ran; static HGLOBAL ran_mem; static int next_ran;
void run_shortcut(Shortcut *s, int how, int key)
{
    int k = next_ran; HWND w; HINSTANCE r; next_ran = (k + 1) % RAN;
    if (ran) { ran[k].h = 0; ran[k].s = *s; }
    r = run(s->command, s->dir, how);
    if (ran && (WORD)r > 32) ran[k].h = r;
    if (key && (WORD)r > 32) for (w = GetWindow(GetDesktopWindow(), GW_CHILD); w; w = GetWindow(w, GW_HWNDNEXT))     /* its window comes when that key is pressed */
        if ((HINSTANCE)GetWindowWord(w, GWW_HINSTANCE) == r && !GetWindow(w, GW_OWNER) && IsWindowVisible(w)) { SendMessage(w, WM_SETHOTKEY, key, 0); break; }
}

/* ---- DDE: small things ---- */
static HGLOBAL data; static u16 used, room;     /* the answer: two words, then text */
static BOOL begin(u16 size) { u16 FAR *p; room = size; used = 4; if (!(data = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, size))) return FALSE; p = (u16 FAR *)GlobalLock(data); p[0] = 0x3000; p[1] = CF_TEXT; GlobalUnlock(data); return TRUE; }
static void add(char FAR *s, int n)
{
    char FAR *p; if (!data) return;
    if (used + n + 1 > room) { HGLOBAL more; if (room > 50000u || !(more = GlobalReAlloc(data, room + 4096L + n, GMEM_MOVEABLE | GMEM_ZEROINIT))) { GlobalFree(data); data = 0; return; } data = more; room += 4096 + n; }
    p = GlobalLock(data); _fmemcpy(p + used, s, n); used += n; p[used] = 0; GlobalUnlock(data);
}
static void add_text(char FAR *s, char *before, char *after) { add(before, strlen(before)); add(s, lstrlen(s)); add(after, strlen(after)); }
static void add_number(int v, char *after) { char s[8]; wsprintf(s, "%d", v); add_text(s, "", after); }

/* ---- DDE: the commands, as [Name(one, "two", 3)][Name...] ---- */
#define MAX_ARGS 9
static char *names[] = { "CreateGroup", "AddItem", "DeleteGroup", "ExitProgman", "ShowGroup", "DeleteItem", "ReplaceItem", "Reload" };
enum { CREATE_GROUP, ADD_ITEM, DELETE_GROUP, EXIT_PROGMAN, SHOW_GROUP, DELETE_ITEM, REPLACE_ITEM, RELOAD };
typedef struct { int what, n; struct { char FAR *p; int len; } arg[MAX_ARGS]; } Command;

static char FAR *skip(char FAR *p) { while (*p && (u8)*p <= ' ') p++; return p; }
static char FAR *parse(char FAR *p, Command *c)         /* what follows it; 0: not as it should be */
{
    char name[16]; int k = 0; char FAR *from, FAR *end;
    memset(c, 0, sizeof *c); if (*p != '[') return 0;
    for (p = skip(p + 1); IsCharAlpha(*p) && k < 15; p++) name[k++] = *p;
    name[k] = 0; for (c->what = 0; c->what < 8 && lstrcmpi(name, names[c->what]); c->what++) ;
    if (c->what == 8) return 0;
    p = skip(p);
    if (*p == '(') {
        for (p = skip(p + 1); *p != ')'; ) {
            if (!*p || c->n == MAX_ARGS) return 0;
            if (*p == '"') { for (from = ++p; *p && *p != '"'; p++) ; if (!*p) return 0; end = p; p = skip(p + 1); }
            else { for (from = end = p; *p && *p != ',' && *p != ')'; p++) { if (*p == '[' || *p == ']' || *p == '(') return 0; if ((u8)*p > ' ') end = p + 1; } }
            c->arg[c->n].p = from; c->arg[c->n++].len = (int)(end - from);
            if (*p == ',') p = skip(p + 1); else if (*p != ')' && !*p) return 0;
        }
        p = skip(p + 1);
    }
    return *p == ']' ? skip(p + 1) : 0;
}
static void arg(Command *c, int i, char *to, int most) { if (i < c->n) { if (c->arg[i].len < most - 1) most = c->arg[i].len + 1; copy(to, c->arg[i].p, most); } else *to = 0; }
static int arg_number(Command *c, int i) { char s[8]; arg(c, i, s, sizeof s); return atoi(s); }

static int here(void)                           /* the group for items: the last one that was named */
{
    int i; if (current >= 0 && grp[current].mem) return current;
    for (i = MAX_GROUPS - 1; i >= 0 && !grp[i].mem; i--) ;
    return current = i;
}

static BOOL execute(Command *c)
{
    static char name[41], path[80]; static Shortcut s; static u8 sorted[MAX_GROUPS]; static POINT put_at; static int put_there; int g, i, n = c->n; Def FAR *d;
    groups_read(sorted);
    switch (c->what) {
    case CREATE_GROUP:
        if (n != 1 && n != 2) return FALSE;
        arg(c, 0, name, 31); arg(c, 1, path, 64); g = group_named(name);
        if (g < 0) { g = group_new(name, path) - 1; if (g < 0) return FALSE; }
        current = g; return TRUE;
    case SHOW_GROUP: case DELETE_GROUP:
        if (n != (c->what == SHOW_GROUP ? 2 : 1)) return FALSE;
        arg(c, 0, name, 31); if ((g = group_named(name)) < 0) return FALSE;
        if (c->what == SHOW_GROUP) { current = g; return TRUE; }
        if (current == g) current = -1;
        return group_delete(g);
    case ADD_ITEM:
        if (n < 1 || n == 5 || (g = here()) < 0) return FALSE;
        memset(&s, 0, sizeof s); arg(c, 0, s.command, sizeof s.command); if (!s.command[0]) return FALSE;
        arg(c, 1, s.name, sizeof s.name); arg(c, 2, s.icon, sizeof s.icon); s.index = arg_number(c, 3); if (s.index >= 666) s.index -= 666;     /* that is: do not show it */
        if (n > 4) { put_at.x = arg_number(c, 4); put_at.y = arg_number(c, 5); put_there = 1; }
        arg(c, 6, s.dir, sizeof s.dir); i = strlen(s.dir); if (i > 3 && s.dir[i - 1] == '\\') s.dir[i - 1] = 0;
        if (!s.name[0]) name_of(s.name, first_word(s.command));
        if (!s.dir[0]) { copy(path, first_word(s.command), 68); for (g = i = 0; path[i]; i++) if (path[i] == '\\') g = i + (i == 2); path[g] = 0; strcpy(s.dir, path); g = here(); }
        i = item_put(g, -1, &s, arg_number(c, 7), arg_number(c, 8), put_there ? (POINT FAR *)&put_at : 0); put_there = 0; return i;
    case DELETE_ITEM: case REPLACE_ITEM:
        if (n != 1 || (g = here()) < 0) return FALSE;
        arg(c, 0, name, sizeof name); if (c->what == REPLACE_ITEM) { put_at.x = put_at.y = -1; put_there = 1; }
        for (i = 0; i < MAX_ITEMS; i++) if ((d = group_item(&grp[g], i)) != 0 && !lstrcmpi(group_at(&grp[g], d->name), name)) { if (put_there) { put_at.x = d->pt[0]; put_at.y = d->pt[1]; } return item_delete(g, i); }
        return FALSE;
    case RELOAD:
        if (n > 1) return FALSE;
        if (n) { arg(c, 0, name, 31); if ((g = group_named(name)) < 0) return FALSE; group_forget(&grp[g]); } else for (g = 0; g < MAX_GROUPS; g++) group_forget(&grp[g]);
        groups_read(sorted); return TRUE;
    }
    return FALSE;                               /* ExitProgman: not the shell */
}

static BOOL commands(HGLOBAL h)                 /* nothing is done if any of them is not right */
{
    static Command c; char FAR *text = GlobalLock(h), FAR *p; int pass, ok = text != 0;
    for (pass = 0; pass < 2 && ok; pass++) for (p = skip(text), ok = *p != 0; ok && *p; ) { p = parse(p, &c); ok = p != 0 && (!pass || execute(&c)); }
    GlobalUnlock(h); return ok;
}

/* ---- DDE: the questions ---- */
static BOOL list_groups(void) { static u8 sorted[MAX_GROUPS]; int i, n = groups_read(sorted); if (!begin(1024)) return FALSE; for (i = 0; i < n; i++) add_text(group_name(sorted[i]), "", "\r\n"); return data != 0; }
static BOOL list_items(char *name)              /* "name",file,items,state; for each: "name","command",directory,icon file,x,y,icon,key,minimised */
{
    static u8 sorted[MAX_GROUPS]; static Shortcut s; int g, i, n = 0; Def FAR *d; Tag FAR *t; Group *p;
    groups_read(sorted); if ((g = group_named(name)) < 0 || !begin(4096)) return FALSE;
    p = &grp[g]; for (i = 0; i < MAX_ITEMS; i++) if (group_item(p, i)) n++;
    add_text(group_name(g), "\"", "\","); add_text(p->path, "", ","); add_number(n, ","); add_number(g == here() ? SW_SHOWNORMAL : SW_SHOWNOACTIVATE, "\r\n");
    for (i = 0; i < MAX_ITEMS; i++) if (group_get(g, i, &s)) {
        d = group_item(p, i); add_text(s.name, "\"", "\","); add_text(s.command, "\"", "\","); add_text(s.dir, "", ","); add_text(s.icon, "", ",");
        add_number(d->pt[0], ","); add_number(d->pt[1], ","); add_number(s.index, ","); t = group_tag(p, i, T_KEY); add_number(t ? *(int FAR *)t->data : 0, ","); add_number(group_tag(p, i, T_SMALL) != 0, "\r\n");
    }
    return data != 0;
}
typedef struct { u16 flags, format, cx, cy; u8 planes, bits; u32 and, xor; } IconData;
static int about(HINSTANCE h, char *what)       /* a program that was started here; 0: another, -1: it was, but there is no answer */
{
    int k, all; u8 own; HICON icon; u8 FAR *b, FAR *p; IconData d; u16 size; static char dir[128];
    for (k = 0; k < RAN && !(ran && ran[k].h == h); k++) ;
    if (k == RAN || !h) return 0;
    if (!lstrcmpi(what, "GetDescription")) { if (!begin(80)) return -1; add(ran[k].s.name, lstrlen(ran[k].s.name)); return 1; }
    if (!lstrcmpi(what, "GetWorkingDir")) { copy(dir, ran[k].s.dir, sizeof dir); DoEnvironmentSubst(dir, sizeof dir); AnsiUpper(dir); if (!begin(140)) return -1; add(dir, strlen(dir)); return 1; }
    icon = icon_of(&ran[k].s, &own); all = -1; data = 0;
    if (icon && (b = (u8 FAR *)LockResource(icon)) != 0) {
        d.flags = 0x3000; d.format = CF_TEXT; d.cx = *(u16 FAR *)(b + 4); d.cy = *(u16 FAR *)(b + 6); d.planes = b[10]; d.bits = b[11];
        size = (d.cx * d.bits + 15) / 16 * 2 * d.planes * d.cy; d.and = sizeof d; d.xor = sizeof d + 128;
        if (d.cx == 32 && d.cy == 32 && 140L + size <= GlobalSize(icon) && (data = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, sizeof d + 128L + size)) != 0) { p = (u8 FAR *)GlobalLock(data); _fmemcpy(p, &d, sizeof d); _fmemcpy(p + sizeof d, b + 12, 128 + size); GlobalUnlock(data); all = 1; }
        GlobalUnlock(icon);
    }
    if (own) DestroyIcon(icon);
    return all;
}

static HWND other(void)                         /* Program Manager itself */
{
    HWND h; char c[12]; for (h = GetWindow(GetDesktopWindow(), GW_CHILD); h; h = GetWindow(h, GW_HWNDNEXT)) if (h != pm && GetClassName(h, c, sizeof c) && !lstrcmpi(c, "Progman")) return h;
    return 0;
}

static void answer(HWND to, LPARAM l, char *app, char *topic, int any)
{
    ATOM a = GlobalAddAtom(app), t = GlobalAddAtom(topic);
    if ((LOWORD(l) == a || !LOWORD(l) && any) && (HIWORD(l) == t || !HIWORD(l))) { SendMessage(to, WM_DDE_ACK, pm, MAKELONG(a, t)); return; }       /* it deletes them */
    GlobalDeleteAtom(a); GlobalDeleteAtom(t);
}
static HWND talk;                               /* Program Manager, while it is told that the groups have changed */
LRESULT CALLBACK __export PmProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    static char item[64]; int ok;
    switch (msg) {
    case WM_WINDOWPOSCHANGING: ((WINDOWPOS FAR *)b)->flags = ((WINDOWPOS FAR *)b)->flags & ~SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE; return 0;     /* installers want to show it */
    case WM_ACTIVATE: if (a) PostMessage(root, WM_VELA, V_FOCUS, (LPARAM)(WORD)w); return 0;
    case WM_SHOWWINDOW: if (a) PostMessage(w, WM_VELA, 0, 0); break;   /* an early 3.1 shows it all the same */
    case WM_VELA: ShowWindow(w, SW_HIDE); return 0;
    case WM_CLOSE: return 0;
    case WM_DDE_INITIATE:
        if ((HWND)a == w || other()) return 0;
        answer((HWND)a, b, "Shell", "AppProperties", 1); answer((HWND)a, b, "PROGMAN", "PROGMAN", 0); return 0;
    case WM_DDE_TERMINATE: if ((HWND)a != talk) SendMessage((HWND)a, WM_DDE_TERMINATE, w, 0); talk = 0; return 0;      /* not posted: some wait for it outside of their queue */
    case WM_DDE_EXECUTE: ok = commands((HGLOBAL)HIWORD(b)); PostMessage((HWND)a, WM_DDE_ACK, w, MAKELONG(ok ? 0x8000u : 0, HIWORD(b))); return 0;
    case WM_DDE_REQUEST:
        item[0] = 0; GlobalGetAtomName((ATOM)HIWORD(b), item, sizeof item); data = 0;
        if (!lstrcmpi(item, "GetIcon") || !lstrcmpi(item, "GetDescription") || !lstrcmpi(item, "GetWorkingDir")) ok = about((HINSTANCE)LOWORD(b), item) > 0;
        else ok = LOWORD(b) == CF_TEXT && (!lstrcmpi(item, "PROGMAN") || !lstrcmpi(item, "Groups") ? list_groups() : list_items(item));
        if (ok) { if (!PostMessage((HWND)a, WM_DDE_DATA, w, MAKELONG(data, HIWORD(b)))) GlobalFree(data); } else PostMessage((HWND)a, WM_DDE_ACK, w, MAKELONG(0, HIWORD(b)));
        return 0;
    case WM_DDE_ACK:                            /* from Program Manager: that it listens; then that it has done it */
        if (!talk) return 0;
        if ((HWND)a != talk) return 0;
        if (InSendMessage()) { GlobalDeleteAtom(LOWORD(b)); GlobalDeleteAtom(HIWORD(b)); return 0; }
        GlobalFree((HGLOBAL)HIWORD(b)); PostMessage(talk, WM_DDE_TERMINATE, w, 0); return 0;
    case WM_DDE_DATA: case WM_DDE_ADVISE: case WM_DDE_UNADVISE: case WM_DDE_POKE: PostMessage((HWND)a, WM_DDE_ACK, w, MAKELONG(0, HIWORD(b))); return 0;
    }
    return DefWindowProc(w, msg, a, b);
}

void shell_changed(void)                        /* Program Manager, if it is there, reads the groups again */
{
    ATOM a; HGLOBAL h; HWND to = other();
    if (!to || talk && IsWindow(talk)) return;
    talk = to; a = GlobalAddAtom("PROGMAN"); SendMessage(to, WM_DDE_INITIATE, pm, MAKELONG(a, a)); GlobalDeleteAtom(a);
    if ((h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE, 16)) != 0) { lstrcpy(GlobalLock(h), "[Reload]"); GlobalUnlock(h); if (PostMessage(to, WM_DDE_EXECUTE, pm, MAKELONG(0, h))) return; GlobalFree(h); }
    talk = 0;
}

BOOL shell_open(void)
{
    WNDCLASS c; memset(&c, 0, sizeof c); is_shell = GetNumTasks() == 1 || shell_on() && !other();
    if ((ran_mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, (long)RAN * sizeof *ran)) != 0) ran = (void FAR *)GlobalLock(ran_mem);
    c.lpfnWndProc = (WNDPROC)PmProc; c.hInstance = inst; c.lpszClassName = "Progman"; if (!RegisterClass(&c)) return FALSE;
    pm = CreateWindow("Progman", "Program Manager", WS_POPUP, 0, 0, 0, 0, NULL, NULL, inst, NULL); return pm != 0;
}
void shell_close(void) { if (pm) DestroyWindow(pm); if (ran) { GlobalUnlock(ran_mem); GlobalFree(ran_mem); } }
