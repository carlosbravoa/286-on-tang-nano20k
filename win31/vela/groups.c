/* groups.c - the program groups of Program Manager, read from its files
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   PROGMAN.INI names them.  A file is kept in memory as it is, and read again when it has changed.  Its layout is in the
   Programmer's Reference of the SDK ("Group File Format"). */
#include "vela.h"
#include <dos.h>
#include <fcntl.h>
#include <shellapi.h>
#include "groups.h"

Group grp[MAX_GROUPS]; static int free_slot = SLOT_GRP;

char FAR *group_at(Group *g, u16 where) { return g->p + (where < g->size ? where : g->size); }      /* there is a 0 after the file */
Def FAR *group_item(Group *g, int i)            /* 0: there is none */
{
    Head FAR *h = (Head FAR *)group_at(g, 0); u16 p;
    if (i >= h->items || HEAD + 2 * i + 2 > g->size) return 0;
    p = h->item[i]; return p && p < g->size && g->size - p >= sizeof(Def) ? (Def FAR *)group_at(g, p) : 0;
}
char FAR *group_name(int g) { return group_at(&grp[g], ((Head FAR *)group_at(&grp[g], 0))->name); }
int group_named(char FAR *name) { int i; for (i = 0; i < MAX_GROUPS; i++) if (grp[i].mem && !lstrcmpi(group_name(i), name)) return i; return -1; }

void group_forget(Group *g) { if (g->mem) { GlobalUnlock(g->mem); GlobalFree(g->mem); } g->mem = 0; g->slot = 0; g->n = 0; }

static void load(Group *g)                      /* if it is new or has changed */
{
    HFILE f = _lopen(g->path, OF_READ | OF_SHARE_DENY_NONE); unsigned date = 0, time = 0; long size; char FAR *p; int i, k;
    if (f == HFILE_ERROR) { group_forget(g); return; }
    _dos_getftime(f, &date, &time);
    if (g->mem && g->date == date && g->time == time) { _lclose(f); return; }
    group_forget(g); size = _llseek(f, 0, 2); _llseek(f, 0, 0);
    if (size >= 34 && size < 65000L && (g->mem = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, size + 16)) != 0) {
        p = g->p = GlobalLock(g->mem); g->size = (u16)size; g->date = date; g->time = time;
        if (_lread(f, p, g->size) != g->size || _fmemcmp(p, "PMCC", 4)) group_forget(g);
    }
    _lclose(f);
    if (!g->mem) return;
    for (i = 0; i < MAX_ITEMS; i++) if (group_item(g, i)) {   /* in the order of the alphabet */
        char FAR *s = group_at(g, group_item(g, i)->name);
        for (k = g->n++; k && lstrcmpi(group_at(g, group_item(g, g->order[k - 1])->name), s) > 0; k--) g->order[k] = g->order[k - 1];
        g->order[k] = i;
    }
}

char *group_ini(void)
{
    static char ini[80]; GetWindowsDirectory(ini, 66); if (ini[strlen(ini) - 1] != '\\') strcat(ini, "\\");
    strcat(ini, "PROGMAN.INI"); return ini;
}

int groups_read(u8 *sorted)
{
    char name[8]; int i, k, n = 0; static char path[68];
    for (i = 1; i <= MAX_GROUPS; i++) {
        Group *g = &grp[i - 1];
        wsprintf(name, "Group%d", i); GetPrivateProfileString("Groups", name, "", path, sizeof path, group_ini());
        if (strcmp(path, g->path)) { group_forget(g); strcpy(g->path, path); }
        if (!path[0]) continue;
        load(g);
        if (!g->mem) continue;
        for (k = n++; k && lstrcmpi(group_name(sorted[k - 1]), group_name(i - 1)) > 0; k--) sorted[k] = sorted[k - 1];
        sorted[k] = i - 1;
    }
    return n;
}
void groups_menu(Menu *m) { static u8 sorted[MAX_GROUPS]; int i, n = groups_read(sorted); for (i = 0; i < n; i++) menu_add(m, group_name(sorted[i]), ART_GROUP, ID_GROUP + sorted[i], M_SUB); }

void group_menu(Menu *m, int number)
{
    Group *g = &grp[number]; int i, old; Def FAR *d;
    if (!g->mem) return;
    if (!g->slot && g->n) {                     /* its icons, the first time */
        if (free_slot + g->n > NSLOT) { for (i = 0; i < MAX_GROUPS; i++) grp[i].slot = 0; free_slot = SLOT_GRP; }
        g->slot = free_slot; free_slot += g->n;
        for (i = 0; i < g->n; i++) {
            u8 FAR *h; d = group_item(g, g->order[i]); h = (u8 FAR *)group_at(g, d->header);
            old = d->cb_and == 128 && d->cb_header >= 12 && *(int FAR *)(h + 4) == 32 && *(int FAR *)(h + 6) == 32 && d->and < g->size && g->size - d->and >= 128 && d->xor < g->size && g->size - d->xor >= d->cb_xor
                  && d->cb_xor >= 128 * (u16)h[10] * h[11];
            icon_from_group(g->slot + i, (u8 FAR *)group_at(g, d->and), (u8 FAR *)group_at(g, d->xor), old ? h[10] : 0, h[11]);
        }
    }
    for (i = 0; i < g->n; i++) menu_add(m, group_at(g, group_item(g, g->order[i])->name), g->slot + i, ID_ITEM + number * MAX_ITEMS + g->order[i], 0);
}

Tag FAR *group_tag(Group *g, int i, u16 id)
{
    u16 p; for (p = ((Head FAR *)group_at(g, 0))->size; p < g->size && g->size - p >= 6; ) {
        Tag FAR *t = (Tag FAR *)group_at(g, p);
        if (t->id == T_LAST || t->size < 6 || t->size > g->size - p) break;
        if (t->item == i && t->id == id) return t;
        p += t->size;
    }
    return 0;
}

/* The command in a group is "working directory\program arguments"; where the program is stands in a tag at the end. */
int group_get(int number, int i, Shortcut *s)
{
    Group *g = &grp[number]; int k; Def FAR *d; Tag FAR *t; char FAR *c; char *cut; static char dir[128];
    memset(s, 0, sizeof *s);
    if (!g->mem || !(d = group_item(g, i))) return 0;
    if ((t = group_tag(g, i, T_PATH)) != 0) copy(s->command, t->data, min(t->size - 5, 100));
    c = group_at(g, d->command); copy(dir, c, sizeof dir);
    for (k = 0, cut = dir; dir[k] && dir[k] != ' '; k++) if (dir[k] == '\\' || dir[k] == ':') cut = dir + k + 1;
    k = cut - dir; copy(s->command + strlen(s->command), c + k, sizeof s->command - strlen(s->command));
    *cut = 0; if (k > 3 && dir[k - 1] == '\\') dir[k - 1] = 0;
    copy(s->dir, dir, sizeof s->dir); copy(s->name, group_at(g, d->name), sizeof s->name); copy(s->icon, group_at(g, d->icon_path), sizeof s->icon); s->index = d->index;
    return group_tag(g, i, T_SMALL) ? 2 : 1;
}

void group_run(int id)
{
    static Shortcut s; int g = (id - ID_ITEM) / MAX_ITEMS, i = (id - ID_ITEM) % MAX_ITEMS, r = group_get(g, i, &s); Tag FAR *t;
    if (!r) return;
    t = group_tag(&grp[g], i, T_KEY); run_shortcut(&s, r == 2 ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL, t ? *(int FAR *)t->data : 0);
}
BOOL group_item_at(int id, Shortcut *s) { return group_get((id - ID_ITEM) / MAX_ITEMS, (id - ID_ITEM) % MAX_ITEMS, s); }
int group_key(int key)                          /* the shortcut key of an item: runs it */
{
    int g, i; Tag FAR *t; static u8 sorted[MAX_GROUPS]; groups_read(sorted);
    for (g = 0; g < MAX_GROUPS; g++) if (grp[g].mem) for (i = 0; i < MAX_ITEMS; i++) if (group_item(&grp[g], i) && (t = group_tag(&grp[g], i, T_KEY)) != 0 && *(int FAR *)t->data == key) { group_run(ID_ITEM + g * MAX_ITEMS + i); return 1; }
    return 0;
}
