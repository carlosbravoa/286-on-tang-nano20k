/* groups.c - the program groups of Program Manager, read from its files
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   PROGMAN.INI names them.  A file is kept in memory as it is, and read again when it has changed.  Its layout is in the
   Programmer's Reference of the SDK ("Group File Format"). */
#include "vela.h"
#include <dos.h>
#include <fcntl.h>
#include <shellapi.h>
#define MAX_GROUPS 40

typedef struct { char path[68]; HGLOBAL mem; char FAR *p; u16 size, date, time; int slot, n; u8 order[MAX_ITEMS]; } Group;
static Group grp[MAX_GROUPS]; static int ngroups, free_slot = SLOT_GRP;

typedef struct { char magic[4]; u16 sum, size, show; int rect[4], pt[2]; u16 name, cx, cy, format, unused, items; u16 item[1]; } Head;
typedef struct { int pt[2]; u16 index, cb_header, cb_and, cb_xor, header, and, xor, name, command, icon_path; } Def;
typedef struct { u16 id, item, size; char data[1]; } Tag;

static char FAR *at(Group *g, u16 where) { return g->p + (where < g->size ? where : g->size); }     /* there is a 0 after the file */
static Def FAR *item(Group *g, int i)           /* 0: there is none */
{
    Head FAR *h = (Head FAR *)at(g, 0); u16 p;
    if (i >= h->items || 34 + 2 * i + 2 > g->size) return 0;
    p = h->item[i]; return p && p < g->size && g->size - p >= sizeof(Def) ? (Def FAR *)at(g, p) : 0;
}

static void forget(Group *g) { if (g->mem) { GlobalUnlock(g->mem); GlobalFree(g->mem); } g->mem = 0; g->slot = 0; g->n = 0; }

static void load(Group *g)                      /* if it is new or has changed */
{
    HFILE f = _lopen(g->path, OF_READ | OF_SHARE_DENY_NONE); unsigned date = 0, time = 0; long size; char FAR *p; int i, k;
    if (f == HFILE_ERROR) { forget(g); return; }
    _dos_getftime(f, &date, &time);
    if (g->mem && g->date == date && g->time == time) { _lclose(f); return; }
    forget(g); size = _llseek(f, 0, 2); _llseek(f, 0, 0);
    if (size >= 34 && size < 65000L && (g->mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size + 16)) != 0) {
        p = g->p = GlobalLock(g->mem); g->size = (u16)size; g->date = date; g->time = time;
        if (_lread(f, p, g->size) != g->size || _fmemcmp(p, "PMCC", 4)) forget(g);
    }
    _lclose(f);
    if (!g->mem) return;
    for (i = 0; i < MAX_ITEMS; i++) if (item(g, i)) {   /* in the order of the alphabet */
        char FAR *s = at(g, item(g, i)->name);
        for (k = g->n++; k && lstrcmpi(at(g, item(g, g->order[k - 1])->name), s) > 0; k--) g->order[k] = g->order[k - 1];
        g->order[k] = i;
    }
}

void groups_menu(Menu *m)
{
    char ini[80], name[8]; int i, k, n = 0; static char path[68]; static u8 sorted[MAX_GROUPS];
    GetWindowsDirectory(ini, 66); if (ini[strlen(ini) - 1] != '\\') strcat(ini, "\\");
    strcat(ini, "PROGMAN.INI"); ngroups = 0;
    for (i = 1; i <= MAX_GROUPS; i++) {
        Group *g = &grp[i - 1];
        wsprintf(name, "Group%d", i); GetPrivateProfileString("Groups", name, "", path, sizeof path, ini);
        if (strcmp(path, g->path)) { forget(g); strcpy(g->path, path); }
        if (!path[0]) continue;
        load(g); ngroups = i;
        if (!g->mem) continue;
        for (k = n++; k && lstrcmpi(at(&grp[sorted[k - 1]], ((Head FAR *)at(&grp[sorted[k - 1]], 0))->name), at(g, ((Head FAR *)at(g, 0))->name)) > 0; k--) sorted[k] = sorted[k - 1];
        sorted[k] = i - 1;
    }
    for (i = 0; i < n; i++) menu_add(m, at(&grp[sorted[i]], ((Head FAR *)at(&grp[sorted[i]], 0))->name), ART_GROUP, ID_GROUP + sorted[i], M_SUB);
}

void group_menu(Menu *m, int number)
{
    Group *g = &grp[number]; int i, old; Def FAR *d;
    if (!g->mem) return;
    if (!g->slot && g->n) {                     /* its icons, the first time */
        if (free_slot + g->n > NSLOT) { for (i = 0; i < MAX_GROUPS; i++) grp[i].slot = 0; free_slot = SLOT_GRP; }
        g->slot = free_slot; free_slot += g->n;
        for (i = 0; i < g->n; i++) {
            u8 FAR *h; d = item(g, g->order[i]); h = (u8 FAR *)at(g, d->header);
            old = d->cb_and == 128 && d->cb_header >= 12 && *(int FAR *)(h + 4) == 32 && *(int FAR *)(h + 6) == 32 && d->and < g->size && g->size - d->and >= 128 && d->xor < g->size && g->size - d->xor >= d->cb_xor
                  && d->cb_xor >= 128 * (u16)h[10] * h[11];
            icon_from_group(g->slot + i, (u8 FAR *)at(g, d->and), (u8 FAR *)at(g, d->xor), old ? h[10] : 0, h[11]);
        }
    }
    for (i = 0; i < g->n; i++) menu_add(m, at(g, item(g, g->order[i])->name), g->slot + i, ID_ITEM + number * MAX_ITEMS + g->order[i], 0);
}

/* The command in a group is "working directory\program arguments"; where the program is stands in a tag at the end. */
static int find(int id, Shortcut *s, char *line, int most, char *dir, int room)       /* 0: there is none; 1; 2: it starts minimised */
{
    Group *g = &grp[(id - ID_ITEM) / MAX_ITEMS]; int i = (id - ID_ITEM) % MAX_ITEMS, small = 0, k; Def FAR *d; u16 p;
    char FAR *c; char *cut;
    if (!g->mem || !(d = item(g, i))) return 0;
    line[0] = 0;
    for (p = ((Head FAR *)at(g, 0))->size; p < g->size && g->size - p >= 6; ) {
        Tag FAR *t = (Tag FAR *)at(g, p);
        if (t->id == 0xFFFFu || t->size < 6) break;
        if (t->item == i && t->id == 0x8101u) copy(line, t->data, 100);
        if (t->item == i && t->id == 0x8103u) small = 1;
        if (t->size > g->size - p) break;
        p += t->size;
    }
    c = at(g, d->command); copy(dir, c, room);
    for (k = 0, cut = dir; dir[k] && dir[k] != ' '; k++) if (dir[k] == '\\' || dir[k] == ':') cut = dir + k + 1;
    k = cut - dir; copy(line + strlen(line), c + k, most - strlen(line));
    *cut = 0; if (k > 3 && dir[k - 1] == '\\') dir[k - 1] = 0;
    if (s) { copy(s->name, at(g, d->name), sizeof s->name); copy(s->icon, at(g, d->icon_path), sizeof s->icon); s->index = d->index; }
    return 1 + small;
}
void group_run(int id) { static char line[200], dir[128]; int r = find(id, 0, line, sizeof line, dir, sizeof dir); if (r) run(line, dir, r == 2 ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL); }
BOOL group_item(int id, Shortcut *s) { memset(s, 0, sizeof *s); return find(id, s, s->command, sizeof s->command, s->dir, sizeof s->dir); }
