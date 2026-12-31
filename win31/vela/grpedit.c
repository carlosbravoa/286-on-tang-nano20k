/* grpedit.c - changes the group files, so that Program Manager can still use them
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A changed group is put together from its beginning in memory, and written beside the old file, which goes away only when
   the new one is whole.  An item keeps its number, because the tags at the end of the file name it by that. */
#include "vela.h"
#include <dos.h>
#include <io.h>
#include <shellapi.h>
#include "groups.h"
#include "res.h"
#define MOST 64000u
#define MAX_PER_GROUP 50                        /* what Program Manager can take */

static char FAR *out; static u16 pos;
static u16 put(void FAR *what, u16 size) { u16 at = pos; if (size > MOST - pos) { pos = MOST; return 0; } _fmemcpy(out + pos, what, size); pos += size; return at; }
static u16 put_text(char FAR *s) { return put(s, lstrlen(s) + 1); }
static void put_tag(u16 id, u16 item, void FAR *data, u16 size) { u16 h[3]; h[0] = id; h[1] = item; h[2] = id == T_LAST ? 0 : size + 6; put(h, 6); if (size) put(data, size); }

static void failed(char FAR *path) { static char msg[160]; wsprintf(msg, text(S_NO_WRITE), path); say(msg, MB_OK | MB_ICONEXCLAMATION); }

static BOOL write_file(char *path)              /* out, pos bytes */
{
    static char next[80], oem[80]; char *p, *cut; HFILE f; int ok; unsigned kind;
    strcpy(next, path); for (p = cut = next; *p; p++) if (*p == '\\' || *p == ':') cut = p + 1;
    strcpy(cut, "VELAGRP.$$$"); AnsiToOem(path, oem);
    if (!_dos_getfileattr(oem, &kind) && kind & _A_RDONLY) { failed(path); return FALSE; }
    f = _lcreat(next, 0); ok = f != HFILE_ERROR;
    if (ok) { ok = _lwrite(f, out, pos) == pos; if (_lclose(f)) ok = 0; }
    AnsiToOem(next, next);
    if (ok) { remove(oem); ok = !rename(next, oem); } else remove(next);
    if (!ok) failed(path);
    return ok;
}

static void add_up(void)                        /* all the words of the file make 0 */
{
    Head FAR *h = (Head FAR *)out; u16 FAR *w = (u16 FAR *)out, n = pos / 2, sum = 0;
    h->sum = 0; while (n--) sum += *w++;
    h->sum = 0 - sum;
}

/* From the item: "directory\program arguments", and where the program is. */
static void split(Shortcut *s, char *line, char *where)
{
    char *p, *cut; copy(where, s->command, 128); for (p = cut = where; *p && *p != ' '; p++) if (*p == '\\' || *p == ':') cut = p + 1;
    strcpy(line, s->dir); if (line[0] && line[strlen(line) - 1] != '\\') strcat(line, "\\");
    strcat(line, cut); *cut = 0;
}

/* The group g with item i as s says (s 0: without it; i -1: none changes), and perhaps another name. */
static BOOL build(Group *g, char FAR *name, int i, Shortcut *s, int key, int small, POINT FAR *at)
{
    Head FAR *old = (Head FAR *)group_at(g, 0), FAR *h; Def d; Def FAR *from; Tag FAR *t; HGLOBAL mem; u16 p; int k, n = old->items, tags = 0, ok, is_new = s && (i >= n || !group_item(g, i)), own = 0; u8 own_icon;
    static char line[200], where[128], prog[144]; HICON icon = 0; u8 FAR *bits = 0;
    if (i >= n) n = i + 1;
    if (!(mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, MOST + 16L))) { say(text(S_MEMORY), MB_OK | MB_ICONEXCLAMATION); return FALSE; }
    out = GlobalLock(mem); h = (Head FAR *)out; pos = 0;
    put(old, HEAD); h->items = n; pos += 2 * n;
    h->name = put_text(name ? name : group_at(g, old->name));
    for (k = 0; k < n; k++) {
        from = group_item(g, k);
        if (k == i && s) {
            memset(&d, 0, sizeof d); if (from) { d.pt[0] = from->pt[0]; d.pt[1] = from->pt[1]; } else { d.pt[0] = at ? at->x : -1; d.pt[1] = at ? at->y : -1; }
            split(s, line, where);
            if (!s->icon[0]) {                  /* Program Manager wants to know the file */
                copy(prog, first_word(s->command), sizeof prog); DoEnvironmentSubst(prog, sizeof prog);
                if (!is_program(prog)) { static char it[144]; it[0] = 0; if ((WORD)FindExecutable(prog, s->dir, it) > 32 && it[0]) strcpy(prog, it); }
                else { char *q, *dot = 0; for (q = prog; *q; q++) if (*q == '.') dot = q; else if (*q == '\\') dot = 0; if (!dot) strcat(prog, ".EXE"); }
            } else copy(prog, s->icon, sizeof prog);
            icon = icon_of(s, &own_icon); own = own_icon; d.index = s->index;
            if (icon && (bits = (u8 FAR *)LockResource(icon)) != 0) {
                int planes = bits[10], depth = bits[11]; u32 colour = 32L * ((32 * depth + 15) / 16 * 2) * planes;
                if (*(int FAR *)(bits + 4) != 32 || *(int FAR *)(bits + 6) != 32 || !planes || !depth || 140 + colour > GlobalSize(icon)) bits = 0;
                else { d.cb_header = 12; d.cb_and = 128; d.cb_xor = (u16)colour; }
            }
            h->item[k] = put(&d, sizeof d);
            d.name = put_text(s->name); d.command = put_text(line); d.icon_path = put_text(prog);
            if (bits) { d.header = put(bits, 12); d.and = put(bits + 12, 128); d.xor = put(bits + 140, d.cb_xor); }
            if (icon) GlobalUnlock(icon);
            if (own) DestroyIcon(icon);
        } else if (from && k != i) {
            d = *from; h->item[k] = put(&d, sizeof d);
            d.name = put_text(group_at(g, from->name)); d.command = put_text(group_at(g, from->command)); d.icon_path = put_text(group_at(g, from->icon_path));
            if (d.header >= g->size || d.cb_header > g->size - d.header || d.and >= g->size || d.cb_and > g->size - d.and || d.xor >= g->size || d.cb_xor > g->size - d.xor) d.cb_header = d.cb_and = d.cb_xor = d.header = d.and = d.xor = 0;
            else { d.header = put(group_at(g, from->header), d.cb_header); d.and = put(group_at(g, from->and), d.cb_and); d.xor = put(group_at(g, from->xor), d.cb_xor); }
        } else continue;
        if (pos < MOST) _fmemcpy(out + h->item[k], &d, sizeof d);
    }
    h->size = pos;
    for (p = old->size; p < g->size && g->size - p >= 6; p += t->size) {       /* the tags of the others stay */
        t = (Tag FAR *)group_at(g, p); if (t->id == T_LAST || t->size < 6 || t->size > g->size - p) break;
        if (t->id == T_FIRST && t->item == 0xFFFFu || i >= 0 && t->item == i && (!s || is_new || t->id == T_PATH)) continue;
        if (!tags++) put_tag(T_FIRST, 0xFFFFu, "PMCC", 4);
        put(t, t->size);
    }
    if (s) {
        if (!tags && (where[0] || is_new && (key || small))) { tags++; put_tag(T_FIRST, 0xFFFFu, "PMCC", 4); }
        if (where[0]) put_tag(T_PATH, i, where, strlen(where) + 1);
        if (is_new && key) put_tag(T_KEY, i, &key, 2);
        if (is_new && small) put_tag(T_SMALL, i, 0, 0);
    }
    if (tags) put_tag(T_LAST, 0xFFFFu, 0, 0);
    if (pos >= MOST) { say(text(S_GROUP_FULL), MB_OK | MB_ICONEXCLAMATION); ok = 0; }
    else { add_up(); ok = write_file(g->path); }
    GlobalUnlock(mem); GlobalFree(mem); group_forget(g); return ok;
}

BOOL item_put(int number, int i, Shortcut *s, int key, int small, POINT FAR *at)
{
    Group *g = &grp[number]; int k, many = 0; Head FAR *h; BOOL ok;
    if (!g->mem) return FALSE;
    if (i < 0) {
        h = (Head FAR *)group_at(g, 0); i = h->items;
        for (k = h->items - 1; k >= 0; k--) if (group_item(g, k)) many++; else i = k;
        if (many >= MAX_PER_GROUP || i >= MAX_ITEMS) { say(text(S_GROUP_FULL), MB_OK | MB_ICONEXCLAMATION); return FALSE; }
    }
    ok = build(g, 0, i, s, key, small, at); shell_changed(); return ok;
}
BOOL item_delete(int g, int i) { BOOL ok = grp[g].mem && build(&grp[g], 0, i, 0, 0, 0, 0); shell_changed(); return ok; }
BOOL group_rename(int g, char FAR *name) { BOOL ok = grp[g].mem && build(&grp[g], name, -1, 0, 0, 0, 0); shell_changed(); return ok; }

static void set_order(int without, int with)    /* Order= lists each group once: Program Manager counts on it */
{
    static char old[200], line[200]; char *p = old, *end = line; int v; line[0] = 0;
    GetPrivateProfileString("Settings", "Order", "", old, sizeof old, group_ini());
    while (*p) { while (*p == ' ') p++; if (*p < '0' || *p > '9') break; for (v = 0; *p >= '0' && *p <= '9'; p++) v = v * 10 + *p - '0'; if (v != without && v != with && end < line + 190) end += wsprintf(end, " %d", v); }
    if (with) wsprintf(end, " %d", with);
    WritePrivateProfileString("Settings", "Order", line, group_ini());
}

BOOL group_delete(int g)
{
    char key[8], oem[80]; unsigned kind; AnsiToOem(grp[g].path, oem);
    if (!_dos_getfileattr(oem, &kind) && remove(oem)) { failed(grp[g].path); return FALSE; }
    group_forget(&grp[g]); grp[g].path[0] = 0; wsprintf(key, "Group%d", g + 1); WritePrivateProfileString("Groups", key, NULL, group_ini()); set_order(g + 1, 0); shell_changed(); return TRUE;
}

static void make_path(char *path, char FAR *name)       /* a file that is not there yet, beside PROGMAN.INI */
{
    int n = 0, k, dir; unsigned kind; strcpy(path, group_ini()); dir = strlen(path) - 11;
    for (; *name && n < 8; name++) { char c = (char)(DWORD)AnsiUpper((LPSTR)(DWORD)(u8)*name); if (c >= 'A' && c <= 'Z' || c >= '0' && c <= '9') path[dir + n++] = c; }
    if (!n) { memcpy(path + dir, "GROUP", 5); n = 5; }
    strcpy(path + dir + n, ".GRP"); if (n > 6) n = 6;
    for (k = 1; k < 100; k++) { char oem[80]; AnsiToOem(path, oem); if (_dos_getfileattr(oem, &kind)) return; wsprintf(path + dir + n, "%d.GRP", k); }
}

int group_new(char FAR *name, char FAR *file)
{
    static char path[80], base[80]; static u8 sorted[MAX_GROUPS]; OFSTRUCT o; char key[8]; int i, ok = 1, there = 0; char title[31]; HGLOBAL mem; Head FAR *h; HDC dc;
    groups_read(sorted); copy(title, name, sizeof title);
    for (i = 0; i < MAX_GROUPS && grp[i].path[0]; i++) ;
    if (i == MAX_GROUPS) { say(text(S_GROUP_FULL), MB_OK | MB_ICONEXCLAMATION); return 0; }
    if (*file) {                                /* with that name; it may be there already */
        char *p; int dot = 0; copy(path, file, 64); for (p = path; *p; p++) if (*p == '.') dot = 1; else if (*p == '\\' || *p == ':') dot = 0; else if (*p == ' ') *p = '_';
        if (!dot) strcat(path, ".GRP");
        there = OpenFile(path, &o, OF_EXIST) != HFILE_ERROR;
        if (!there) { for (p = path; *p && *p != '\\' && *p != ':'; p++) ; if (!*p) { strcpy(base, path); strcpy(path, group_ini()); strcpy(path + strlen(path) - 11, base); } OpenFile(path, &o, OF_PARSE); }
        OemToAnsi(o.szPathName, o.szPathName); copy(path, o.szPathName, 68);
        for (ok = 0; ok < MAX_GROUPS; ok++) if (!lstrcmpi(grp[ok].path, path)) return ok + 1;
    } else make_path(path, title);
    if (!there) {
        if (!(mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 128))) return 0;
        out = GlobalLock(mem); h = (Head FAR *)out; dc = GetDC(NULL); _fmemcpy(h->magic, "PMCC", 4); h->cx = h->cy = 32; h->format = GetDeviceCaps(dc, BITSPIXEL) + 256 * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc);
        h->items = 1; pos = HEAD + 2; h->name = put_text(title); h->size = pos; add_up(); ok = write_file(path); GlobalUnlock(mem); GlobalFree(mem);
        if (!ok) return 0;
    }
    wsprintf(key, "Group%d", i + 1); if (!WritePrivateProfileString("Groups", key, path, group_ini())) { failed(group_ini()); return 0; }
    set_order(0, i + 1);
    groups_read(sorted); if (!grp[i].mem) { failed(path); return 0; }
    if (there && title[0] && lstrcmp(group_name(i), title)) group_rename(i, title), groups_read(sorted); else shell_changed();
    return i + 1;
}
