/* list.c - the files of a place: large icons, list or details
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   All entries are in one block of memory, in the order in which they are shown.  The icons out of programs are fetched when there is nothing else to do. */
#include "files.h"
#include <dos.h>
#include <stdlib.h>
#define MAX_ENT 2400                            /* fits in 64 KB */
#define ROW 17
#define ICON_W 80
#define ICON_H 58
#define LIST_W 122
#define NO_PIC 0xFFFFu

int nent, nsel; Entry FAR *ent; static HGLOBAL mem; static int room;
typedef struct { u16 number; char dir[66]; } Where; static Where FAR *where; static HGLOBAL where_mem; static int nwhere;      /* for the bin; there, date and time are those of the removal and pic is the place in this table */
static int cur = -1, anchor, top, cols = 1, per = 1, seen = 1 /* rows or columns that fit whole */, marked = -1, laying, focus;
static HICON large[NDYN]; static int ndyn, full;
static POINT from, at; static int mode; enum { NONE, PRESSED, BAND };
static u32 disks[26][2]; static u8 disk_known[26];
u32 FAR *disk_size(int d)
{
    struct diskfree_t f;
    if (!disk_known[d]) { u32 k; disk_known[d] = 1; disks[d][0] = disks[d][1] = 0; if (!_dos_getdiskfree(d + 1, &f)) { k = (u32)f.sectors_per_cluster * f.bytes_per_sector; disks[d][0] = k >= 1024 ? k / 1024 * f.total_clusters : k * f.total_clusters / 1024; disks[d][1] = k >= 1024 ? k / 1024 * f.avail_clusters : k * f.avail_clusters / 1024; } }
    return disks[d];
}

u32 disk_free(int d) { return disks[d][0] ? disks[d][1] : 0xFFFFFFFFUL; }        /* what is known now, without asking DOS: the first time DOS reads the whole FAT, and that takes seconds on a large disk */
int disk_idle(void) { if (!is_fixed(here) || disk_known[here[0] - 'A']) return 0; disk_size(here[0] - 'A'); status(); return 1; }

/* ---- the columns ---- */
enum { C_NAME, C_SIZE, C_TYPE, C_DATE, C_FROM, C_GONE, C_ALL, C_FREE };
static int width[] = { 122, 62, 92, 112, 130, 112, 74, 74 }, title[] = { S_NAME, S_SIZE, S_TYPE, S_DATE, S_FROM, S_GONE, S_ALL, S_FREE };
static u8 in_folder[] = { C_NAME, C_SIZE, C_TYPE, C_DATE }, bin_cols[] = { C_NAME, C_FROM, C_GONE, C_SIZE }, in_computer[] = { C_NAME, C_TYPE, C_ALL, C_FREE };
static u8 *columns(void) { return IS_COMPUTER(here) ? in_computer : IS_BIN(here) ? bin_cols : in_folder; }
#define NCOL 4

static void cell_text(int i, int c, char *s)
{
    Entry FAR *e = &ent[i]; char FAR *x; *s = 0;
    switch (c) {
    case C_NAME: if (e->kind == K_BIN || e->kind == K_BINFULL) strcpy(s, text(S_BIN)); else if (IS_COMPUTER(here)) drive_name(e->name[0] - 'A', s); else pretty(s, e->name); break;
    case C_SIZE: if (!(e->attr & _A_SUBDIR)) kb_text(e->size, s); break;
    case C_TYPE:
        if (e->kind != K_FILE && e->kind < NKIND) { strcpy(s, text(S_KIND + e->kind)); break; }
        for (x = e->name; *x && *x != '.'; x++) ;
        if (*x) { char t[4]; copy(t, x + 1, sizeof t); wsprintf(s, text(S_SOME_FILE), (LPSTR)t); } else strcpy(s, text(S_KIND)); break;
    case C_DATE: case C_GONE: date_text(e->date, s); strcat(s, "  "); time_text(e->time, s + strlen(s)); break;
    case C_FROM: if (where && e->pic < nwhere) { char t[68]; copy(t, where[e->pic].dir, sizeof t); show_path(s, t); } break;
    case C_ALL: case C_FREE: if (e->kind == K_DISK && disk_known[e->name[0] - 'A']) { u32 v = disk_size(e->name[0] - 'A')[c == C_FREE]; if (v < 4000000UL) size_text(v << 10, s); else { comma(v >> 10, s); strcat(s, " MB"); } } break;
    }
}

/* ---- where they are ---- */
static void cell(int i, RECT *r)
{
    if (view == V_ICONS) { r->left = i % cols * ICON_W; r->top = (i / cols - top) * ICON_H; r->right = r->left + ICON_W; r->bottom = r->top + ICON_H; }
    else if (view == V_LIST) { r->left = (i / per - top) * LIST_W; r->top = i % per * ROW; r->right = r->left + LIST_W; r->bottom = r->top + ROW; }
    else { r->left = 0; r->top = (i - top) * ROW; r->right = 2000; r->bottom = r->top + ROW; }
}
static int lines_of(int n) { return view == V_ICONS ? (n + cols - 1) / cols : view == V_LIST ? (n + per - 1) / per : n; }
static int line_of(int i) { return view == V_ICONS ? i / cols : view == V_LIST ? i / per : i; }
static int first_seen(void) { return view == V_ICONS ? top * cols : view == V_LIST ? top * per : top; }
static int last_seen(void) { int n = (seen + 1) * (view == V_ICONS ? cols : view == V_LIST ? per : 1) + first_seen(); return n < nent ? n : nent; }
static int name_width(HDC dc, int i) { char s[40]; int w; cell_text(i, C_NAME, s); w = LOWORD(GetTextExtent(dc, s, strlen(s))); return w; }

static void forget_pics(void)
{
    int i; if (!IS_BIN(here)) for (i = 0; i < nent; i++) if (ent[i].pic != NO_PIC) ent[i].pic = 0;
    for (i = 0; i < NDYN; i++) if (large[i]) { DestroyIcon(large[i]); large[i] = 0; }
    ndyn = full = 0;
}
static void lay_out(void)
{
    RECT r; int lines, most; if (laying || !list) return;
    laying = 1; if (full) forget_pics();
    do {                                        /* a bar that comes or goes changes the size */
        GetClientRect(list, &r); most = r.right;
        width[C_FROM] = max(r.right - width[C_NAME] - width[C_GONE] - width[C_SIZE], 92); cols = view == V_ICONS && r.right >= ICON_W ? r.right / ICON_W : 1; per = view == V_LIST && r.bottom >= ROW ? r.bottom / ROW : 1;
        seen = view == V_ICONS ? r.bottom / ICON_H : view == V_LIST ? r.right / LIST_W : r.bottom / ROW; if (seen < 1) seen = 1;
        lines = lines_of(nent) - seen; if (lines < 0) lines = 0; if (top > lines) top = lines;
        SetScrollRange(list, SB_VERT, 0, view == V_LIST ? 0 : lines, FALSE); SetScrollRange(list, SB_HORZ, 0, view == V_LIST ? lines : 0, FALSE);
        SetScrollPos(list, view == V_LIST ? SB_HORZ : SB_VERT, top, TRUE); GetClientRect(list, &r);
    } while (r.right < most);
    laying = 0;
}
static void scroll_to(int t)
{
    int most = lines_of(nent) - seen, d; if (t > most) t = most; if (t < 0) t = 0;
    d = top - t; if (!d) return;
    top = t; if (full) forget_pics();
    SetScrollPos(list, view == V_LIST ? SB_HORZ : SB_VERT, top, TRUE);
    if (view == V_LIST) ScrollWindow(list, d * LIST_W, 0, NULL, NULL); else if (abs(d) < 200) ScrollWindow(list, 0, d * (view == V_ICONS ? ICON_H : ROW), NULL, NULL); else InvalidateRect(list, NULL, FALSE);
    UpdateWindow(list);
}
static void show(int i) { int l = line_of(i); if (i < 0) return; if (l < top) scroll_to(l); else if (l >= top + seen) scroll_to(l - seen + 1); }

static int hit(POINT p)                         /* on the icon or the name */
{
    int i, w; RECT r; HDC dc; HFONT f;
    if (p.x < 0 || p.y < 0) return -1;
    if (view == V_ICONS) { if (p.x / ICON_W >= cols) return -1; i = (p.y / ICON_H + top) * cols + p.x / ICON_W; } else if (view == V_LIST) { if (p.y / ROW >= per) return -1; i = (p.x / LIST_W + top) * per + p.y / ROW; } else i = p.y / ROW + top;
    if (i < 0 || i >= nent) return -1;
    cell(i, &r); dc = GetDC(list); f = SelectObject(dc, plain); w = name_width(dc, i); SelectObject(dc, f); ReleaseDC(list, dc);
    if (view == V_ICONS) { if (w > ICON_W - 6) w = ICON_W - 6; if (w < 40) w = 40; return abs(p.x - r.left - ICON_W / 2) <= w / 2 + 2 && p.y - r.top >= 3 && p.y - r.top < 53 ? i : -1; }
    if (w > (view == V_LIST ? LIST_W : width[C_NAME]) - 26) w = (view == V_LIST ? LIST_W : width[C_NAME]) - 26;
    return p.x - r.left < 26 + w ? i : -1;
}

/* ---- drawing ---- */
static HICON kind_icon[NKIND];
static HICON big(int kind) { static char *names[NKIND] = { "FILE", "FOLDER", "PROGRAM", "DOSPROG", "TEXT", "DOC", "PICTURE", "SOUND", "HELP", "FONT", "SETTINGS", "SYSTEM", "ARCHIVE", "FLOPPY", "DISK", "CD", "NET", "COMPUTER", "BIN", "BINFULL" }; if (!kind_icon[kind]) kind_icon[kind] = LoadIcon(inst, names[kind]); return kind_icon[kind]; }

void icon_of(HDC dc, int x, int y, int kind) { DrawIcon(dc, x, y, big(kind)); }

static void draw(HDC dc, int i)
{
    Entry FAR *e = &ent[i]; RECT r, t; char s[90]; int n, w, on = e->sel || i == marked, k, dyn = !IS_BIN(here) && e->pic && e->pic != NO_PIC; COLORREF back = GetSysColor(COLOR_WINDOW), ink = GetSysColor(COLOR_WINDOWTEXT);
    cell(i, &r); SetBkColor(dc, back); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &r, "", 0, NULL); cell_text(i, C_NAME, s); n = strlen(s); w = LOWORD(GetTextExtent(dc, s, n));
    if (view == V_ICONS) {
        DrawIcon(dc, r.left + (ICON_W - 32) / 2, r.top + 3, dyn && large[e->pic - 1] ? large[e->pic - 1] : big(e->kind));
        if (w > ICON_W - 6) w = ICON_W - 6; t.left = r.left + (ICON_W - w) / 2 - 2; t.top = r.top + 39; t.bottom = t.top + 14;
    } else {
        icon_draw(dc, dyn ? SLOT_DYN + e->pic - 1 : e->kind, r.left + 2, r.top);
        if (w > (view == V_LIST ? LIST_W : width[C_NAME]) - 26) w = (view == V_LIST ? LIST_W : width[C_NAME]) - 26; t.left = r.left + 20; t.top = r.top + 1; t.bottom = t.top + 14;
    }
    t.right = t.left + w + 4;
    if (on) { SetBkColor(dc, focus || i == marked ? GetSysColor(COLOR_HIGHLIGHT) : RGB(192, 192, 192)); SetTextColor(dc, focus || i == marked ? GetSysColor(COLOR_HIGHLIGHTTEXT) : 0); ExtTextOut(dc, 0, 0, ETO_OPAQUE, &t, "", 0, NULL); } else SetTextColor(dc, ink);
    draw_text(dc, s, t.left + 2, t.top, w);
    if (i == cur && focus) { SetBkColor(dc, 0xFFFFFFL); SetTextColor(dc, 0); DrawFocusRect(dc, &t); }
    if (view == V_DETAILS) {
        u8 *c = columns(); int x = width[C_NAME]; SetBkColor(dc, back); SetTextColor(dc, ink);
        for (k = 1; k < NCOL; k++) {
            w = width[c[k]]; cell_text(i, c[k], s); n = strlen(s);
            if (n) { if (c[k] == C_SIZE || c[k] == C_ALL || c[k] == C_FREE) TextOut(dc, x + w - 10 - LOWORD(GetTextExtent(dc, s, n)), r.top + 1, s, n); else draw_text(dc, s, x + 6, r.top + 1, w - 10); }
            x += w;
        }
    }
}
static void paint(HDC dc, RECT *what)
{
    int i, end = last_seen(); RECT r, c, all; HFONT f = SelectObject(dc, plain); HBRUSH b = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
    GetClientRect(list, &all);
    for (i = first_seen(); i < end; i++) { cell(i, &r); if (IntersectRect(&c, &r, what)) draw(dc, i); }
    if (view == V_DETAILS) { r = all; r.top = (nent - top) * ROW; FillRect(dc, &r, b); }
    else if (view == V_LIST) {
        r = all; r.top = per * ROW; FillRect(dc, &r, b); r = all; r.left = (lines_of(nent) - top) * LIST_W; FillRect(dc, &r, b);
        if (nent % per) { r.right = r.left; r.left -= LIST_W; r.top = nent % per * ROW; FillRect(dc, &r, b); }
    } else {
        r = all; r.left = cols * ICON_W; FillRect(dc, &r, b); r = all; r.top = (lines_of(nent) - top) * ICON_H; FillRect(dc, &r, b);
        if (nent % cols) { r.bottom = r.top; r.top -= ICON_H; r.left = nent % cols * ICON_W; FillRect(dc, &r, b); }
    }
    DeleteObject(b); SelectObject(dc, f);
}
static void redraw(int i) { HDC dc; HFONT f; if (i < first_seen() || i >= last_seen()) return; dc = GetDC(list); f = SelectObject(dc, plain); draw(dc, i); SelectObject(dc, f); ReleaseDC(list, dc); }

void list_header(HDC dc, int x, int y, int w)   /* painted by the window around it */
{
    u8 *c = columns(); int k, end = x + w; RECT r;
    for (k = 0; k <= NCOL && x < end; k++) {
        int wide = k < NCOL ? width[c[k]] : end - x; char *s = k < NCOL ? text(title[c[k]]) : "";
        if (x + wide > end) wide = end - x;
        SetRect(&r, x, y, x + wide, y + 18); FillRect(dc, &r, GetStockObject(LTGRAY_BRUSH)); if (wide > 4) draw_box(dc, x, y, wide, 18, 0);
        if (wide > 24) {
            draw_text(dc, s, x + 6, y + 2, wide - (!IS_COMPUTER(here) && c[k] == sort_by ? 24 : 10));
            if (!IS_COMPUTER(here) && c[k] == sort_by && k < NCOL) { int n, a = x + 12 + LOWORD(GetTextExtent(dc, s, strlen(s))); if (a < x + wide - 12) for (n = 0; n < 4; n++) paint_line(dc, a + n, y + (sort_down ? 7 + n : 10 - n), 7 - 2 * n, 1, GRAY_BRUSH); }
        }
        x += wide;
    }
}
void list_sort_at(int x)                        /* a click on the header */
{
    u8 *c = columns(); int k; if (IS_COMPUTER(here)) return;
    for (k = 0; k < NCOL; k++) { if (x < width[c[k]]) { if (sort_by == c[k]) sort_down = !sort_down; else { sort_by = c[k]; sort_down = 0; } list_sort(); return; } x -= width[c[k]]; }
}

/* ---- the order ---- */
static int by_name(char FAR *a, char FAR *b) { while (*a && *a == *b) a++, b++; return (int)(u8)*a - (int)(u8)*b; }
static char FAR *ending(char FAR *s) { while (*s && *s != '.') s++; return s; }
static int before(Entry FAR *a, Entry FAR *b)   /* < 0: a comes first */
{
    int r = 0;
    if ((a->attr ^ b->attr) & _A_SUBDIR && !IS_BIN(here)) return a->attr & _A_SUBDIR ? -1 : 1;
    switch (sort_by) {
    case C_SIZE: r = a->size < b->size ? -1 : a->size > b->size; break;
    case C_TYPE: r = by_name(ending(a->name), ending(b->name)); break;
    case C_DATE: case C_GONE: r = a->date != b->date ? a->date < b->date ? -1 : 1 : a->time < b->time ? -1 : a->time > b->time; break;
    case C_FROM: if (where && IS_BIN(here) && a->pic < nwhere && b->pic < nwhere) r = by_name(where[a->pic].dir, where[b->pic].dir); break;
    }
    if (!r) r = by_name(a->name, b->name);
    return sort_down ? -r : r;
}
static void sort(void)                          /* by merging numbers, then the entries are moved once */
{
    HGLOBAL h; u16 FAR *a, FAR *b, FAR *t; int w, i, j, k, m, e; Entry x;
    if (nent < 2 || IS_COMPUTER(here) || !(h = GlobalAlloc(GMEM_MOVEABLE, 4L * nent))) return;
    a = (u16 FAR *)GlobalLock(h); b = a + nent; for (i = 0; i < nent; i++) a[i] = i;
    for (w = 1; w < nent; w *= 2) {
        for (i = 0; i < nent; i += 2 * w) {
            m = min(i + w, nent); e = min(i + 2 * w, nent); j = i; k = m;
            if (m < e && before(&ent[a[m - 1]], &ent[a[m]]) <= 0) { _fmemcpy(b + i, a + i, (e - i) * 2); continue; }     /* in order already */
            for (t = b + i; j < m || k < e; ) *t++ = j < m && (k >= e || before(&ent[a[j]], &ent[a[k]]) <= 0) ? a[j++] : a[k++];
        }
        t = a; a = b; b = t;
    }
    for (i = 0; i < nent; i++) if (a[i] != i) {     /* round each ring of places */
        x = ent[i]; for (j = i; (k = a[j]) != i; j = k) { ent[j] = ent[k]; a[j] = j; }
        ent[j] = x; a[j] = j;
    }
    GlobalUnlock(h); GlobalFree(h);
}

/* ---- reading ---- */
static Entry FAR *add(void)
{
    if (nent == MAX_ENT) return 0;
    if (nent == room) {
        HGLOBAL h; if (mem) GlobalUnlock(mem); room = min(room + 200, MAX_ENT); h = mem ? GlobalReAlloc(mem, (long)room * sizeof(Entry), GMEM_MOVEABLE) : GlobalAlloc(GMEM_MOVEABLE, (long)room * sizeof(Entry));
        if (!h) { room = nent; if (mem) ent = (Entry FAR *)GlobalLock(mem); return 0; }
        mem = h; ent = (Entry FAR *)GlobalLock(mem);
    }
    _fmemset(&ent[nent], 0, sizeof(Entry)); return &ent[nent++];
}
static int add_gone(int number, Rec *r)         /* something in the bin */
{
    Entry FAR *e; char *p; if (nwhere == 900 || !(e = add())) return 0;
    p = last(r->path); copy(e->name, p, 13); e->attr = r->attr; e->size = r->size; e->date = r->date; e->time = r->time; e->kind = kind_of(e->name, r->attr);
    *p = 0; if (p - r->path > 3) p[-1] = 0;
    e->pic = nwhere; where[nwhere].number = number; copy(where[nwhere].dir, r->path, 66); nwhere++; return 1;
}
int bin_entry(int i, char *dir) { Where FAR *w = &where[ent[i].pic]; if (dir) copy(dir, w->dir, 66); return w->number; }

static int read_all(void)                       /* 0, or the error of DOS */
{
    struct find_t f; char p[MAXP]; Entry FAR *e; int d; unsigned r;
    nent = 0;
    if (IS_COMPUTER(here)) {
        for (d = 0; d < 26; d++) if (drive_kind(d) && (e = add()) != 0) { e->name[0] = d + 'A'; e->name[1] = ':'; e->kind = drive_kind(d); }
        if ((e = add()) != 0) { e->name[0] = '*'; e->kind = bin_full() ? K_BINFULL : K_BIN; }
        return 0;
    }
    if (IS_BIN(here)) {
        if (!where) { where_mem = GlobalAlloc(GMEM_MOVEABLE, 900L * sizeof(Where)); if (!where_mem) return 8; where = (Where FAR *)GlobalLock(where_mem); }
        nwhere = 0; bin_each(add_gone); return 0;
    }
    join(p, here, "*.*");
    for (r = _dos_findfirst(p, ALL_FILES, &f); !r; r = _dos_findnext(&f)) {
        if (f.name[0] == '.' || f.attrib & (_A_HIDDEN | _A_SYSTEM) && !hidden || f.attrib & _A_VOLID) continue;
        if (!(e = add())) break;
        _fmemcpy(e->name, f.name, 13); e->attr = f.attrib; e->size = f.size; e->date = f.wr_date; e->time = f.wr_time; e->kind = kind_of(f.name, f.attrib);
    }
    if (r) { r = why(); if (r == 18) r = 0; if (r == 2) r = nent || strlen(here) <= 3 ? 0 : 3; }        /* no more files; an empty disk */
    return r;
}

static void count_selected(void) { int i; nsel = 0; for (i = 0; i < nent; i++) nsel += ent[i].sel; }
static int find(char FAR *name) { int i; for (i = 0; i < nent; i++) if (ent[i].name[0] == *name && !_fstrcmp(ent[i].name, name)) return i; return -1; }

int list_read(int keep)                         /* keep: the same place again; what was selected stays so, and nothing is drawn if nothing has changed */
{
    HGLOBAL old = mem; Entry FAR *o = ent; int n = nent, i, k, r, c = cur, t = top, s = nsel, same; char was[13];
    if (IS_COMPUTER(here) || !keep) memset(disk_known, 0, sizeof disk_known); else if (here[0] != '*') disk_known[here[0] - 'A'] = 0;
    rename_stop(); list_typed(); if (IS_COMPUTER(here) && !keep) drives_look();
    if (!keep) { forget_pics(); r = read_all(); if (r) nent = 0; cur = nent ? 0 : -1; anchor = 0; top = nsel = 0; sort(); lay_out(); InvalidateRect(list, NULL, FALSE); return r; }
    was[0] = 0; if (c >= 0 && c < n) _fstrcpy(was, o[c].name);
    mem = 0; ent = 0; room = 0; r = read_all(); if (r) { nent = 0; } sort();
    for (same = n == nent, i = 0; same && i < n; i++) if (_fmemcmp(&ent[i], &o[i], 22)) same = 0;      /* up to the icon */
    if (same && !IS_BIN(here)) for (i = 0; i < n; i++) ent[i] = o[i];
    else {
        if (!same) { for (i = 0; i < n; i++) o[i].pic = 0; ndyn = NDYN; full = 1; }
        if (s) for (i = 0; i < n; i++) if (o[i].sel && (k = find(o[i].name)) >= 0) ent[k].sel = 1;
    }
    if (old) { GlobalUnlock(old); GlobalFree(old); }
    count_selected(); k = was[0] ? find(was) : -1; cur = k >= 0 ? k : c < nent ? c : nent - 1; if (cur < 0 && nent) cur = 0; anchor = cur; top = t;
    lay_out(); if (!same) InvalidateRect(list, NULL, FALSE);
    return r;
}
void list_sort(void)
{
    char was[13]; was[0] = 0; if (cur >= 0) _fstrcpy(was, ent[cur].name);
    sort(); if (was[0]) cur = find(was); anchor = cur; InvalidateRect(list, NULL, FALSE); show(cur); status(); InvalidateRect(frame, NULL, FALSE);
}
void list_view(void) { rename_stop(); forget_pics(); top = 0; lay_out(); show(cur); InvalidateRect(list, NULL, FALSE); }

/* ---- when there is nothing else to do ---- */
int list_idle(void)                             /* 1: did something */
{
    int i, end, d; RECT r; char p[MAXP]; HICON h;
    if (IS_COMPUTER(here)) { for (i = 0; i < nent; i++) if (ent[i].kind == K_DISK && !disk_known[d = ent[i].name[0] - 'A']) { disk_size(d); if (view == V_DETAILS) redraw(i); return 1; } return 0; }
    if (IS_BIN(here)) return 0;
    if (full || !is_fixed(here)) return 0;
    for (i = first_seen(), end = last_seen(); i < end; i++) {
        Entry FAR *e = &ent[i]; if (e->pic || e->kind != K_PROGRAM && (e->kind != K_PICTURE || _fstrcmp(ending(e->name), ".ICO"))) continue;
        if (ndyn == NDYN) { full = 1; return 0; }
        join(p, here, e->name); OemToAnsi(p, p); h = ExtractIcon(inst, p, 0);
        if ((WORD)h <= 1) { e->pic = NO_PIC; if ((WORD)h == 1 && e->kind == K_PROGRAM) { e->kind = K_DOSPROG; redraw(i); } return 1; }
        if (view == V_ICONS) large[ndyn] = h; else { icon_from_handle(SLOT_DYN + ndyn, h); DestroyIcon(h); }
        e->pic = ++ndyn; cell(i, &r); redraw(i); return 1;
    }
    return 0;
}

/* ---- what is selected ---- */
static void mark(int i, int on) { if (ent[i].sel != on) { ent[i].sel = on; nsel += on ? 1 : -1; redraw(i); } }
static void set_cur(int i) { int o = cur; if (o == i) return; cur = i; if (o >= 0 && o < nent) redraw(o); if (i >= 0) redraw(i); }
static void only(int i) { int k; set_cur(i); if (nsel) for (k = 0; k < nent; k++) if (k != i) mark(k, 0); if (i >= 0) mark(i, 1); anchor = i; status(); }
static void range(int a, int b) { int k, lo = min(a, b), hi = max(a, b); if (a < 0) lo = 0; for (k = 0; k < nent; k++) mark(k, k >= lo && k <= hi); set_cur(b); status(); }
void list_select(int how) { int i; for (i = 0; i < nent; i++) mark(i, how == 2 ? !ent[i].sel : how); status(); }        /* 0 none, 1 all, 2 the others */
int list_one(void) { int i; if (nsel == 1) { if (cur >= 0 && ent[cur].sel) return cur; for (i = 0; i < nent; i++) if (ent[i].sel) return i; } return -1; }
u32 list_bytes(int selected) { int i; u32 s = 0; for (i = 0; i < nent; i++) if (!selected || ent[i].sel) s += ent[i].size; return s; }
int list_path(int i, char *to)
{
    if (i < 0 || i >= nent) return 0;
    if (IS_COMPUTER(here)) { if (ent[i].name[0] == '*') strcpy(to, "*"); else { to[0] = ent[i].name[0]; strcpy(to + 1, ":\\"); } }
    else if (IS_BIN(here)) copy(to, ent[i].name, MAXP); else join(to, here, ent[i].name);
    return 1;
}
HGLOBAL list_files(void)                        /* the selected ones, as they are dropped */
{
    u32 size = sizeof(Drop) + 2; int i, len = strlen(here) + 1; HGLOBAL h; char FAR *p; char s[MAXP];
    if (!nsel || IS_COMPUTER(here) || IS_BIN(here)) return 0;
    for (i = 0; i < nent; i++) if (ent[i].sel) size += len + _fstrlen(ent[i].name) + 1;
    if (size > 65000UL || !(h = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE | GMEM_ZEROINIT, size))) { say(text(S_MEMORY), MB_OK | MB_ICONEXCLAMATION); return 0; }
    p = (char FAR *)GlobalLock(h); ((Drop FAR *)p)->first = sizeof(Drop); p += sizeof(Drop);
    for (i = 0; i < nent; i++) if (ent[i].sel) { join(s, here, ent[i].name); OemToAnsi(s, s); _fstrcpy(p, s); p += strlen(s) + 1; }
    GlobalUnlock(h); return h;
}
void list_pick(char FAR *name) { int i = find(name); if (i >= 0) { only(i); show(i); } }
static void name_box(int i, RECT *r) { cell(i, r); if (view == V_ICONS) { r->left += 1; r->right -= 1; r->top += 37; r->bottom = r->top + 18; } else { r->left += 18; r->right = r->left + 100; } }
void list_rename(char FAR *name)                /* 0: the selected one */
{
    int i = name ? find(name) : list_one(); char p[MAXP]; RECT r; if (i < 0 || IS_COMPUTER(here) || IS_BIN(here)) return;
    if (name) only(i); show(i); UpdateWindow(list); list_path(i, p); name_box(i, &r); rename_here(list, &r, p);
}

/* ---- something dragged over it ---- */
void list_mark(int i) { int o = marked; if (o == i) return; marked = i; if (o >= 0 && o < nent) redraw(o); if (i >= 0) redraw(i); }
int list_target(POINT p, char *to)
{
    int i = hit(p); list_mark(-1);
    if (i >= 0 && !(ent[i].sel && dragging)) {
        int k = ent[i].kind;
        if (IS_COMPUTER(here) || k == K_FOLDER && !IS_BIN(here)) { list_path(i, to); list_mark(i); return T_PLACE; }
        if (!IS_BIN(here) && (k == K_PROGRAM || k == K_DOSPROG)) { list_path(i, to); list_mark(i); return T_PROGRAM; }
    }
    if (IS_COMPUTER(here)) return T_NONE;
    strcpy(to, here); return T_PLACE;
}

/* ---- the mouse and the keys ---- */
static void open(int i)
{
    char p[MAXP]; if (!list_path(i, p) || IS_BIN(here)) { MessageBeep(0); return; }
    if (IS_COMPUTER(here) || ent[i].attr & _A_SUBDIR) go(p, 0); else launch(p, 0);
}
static void band(void) { RECT r; HDC dc = GetDC(list); r.left = min(from.x, at.x); r.right = max(from.x, at.x) + 1; r.top = min(from.y, at.y); r.bottom = max(from.y, at.y) + 1; SetBkColor(dc, 0xFFFFFFL); SetTextColor(dc, 0); DrawFocusRect(dc, &r); ReleaseDC(list, dc); }
static void band_done(void)
{
    RECT b, r, c; int i, end = last_seen(); b.left = min(from.x, at.x); b.right = max(from.x, at.x) + 1; b.top = min(from.y, at.y); b.bottom = max(from.y, at.y) + 1;
    for (i = first_seen(); i < end; i++) { cell(i, &r); if (view == V_ICONS) { r.left += 20; r.right -= 20; r.top += 3; r.bottom -= 5; } else r.right = r.left + 80; if (IntersectRect(&c, &r, &b)) { mark(i, 1); set_cur(i); } }
    status();
}
static char typed[13];
void list_typed(void) { typed[0] = 0; }          /* something else has been done: the next letter begins a name */
static void letter(char c)                      /* the next name that begins with what is typed */
{
    static u32 when; u32 now = GetTickCount(); int i, k, n; char s[2], o[2];
    s[0] = c; s[1] = 0; AnsiUpper(s); AnsiToOem(s, o); if (now - when > 900) typed[0] = 0;
    when = now; n = strlen(typed); if (n == 12) return;
    if (!(n == 1 && typed[0] == o[0])) { typed[n++] = o[0]; typed[n] = 0; }     /* the same letter again: the next one */
    for (k = n == 1 ? 1 : 0; k <= nent; k++) { i = (max(cur, 0) + k) % max(nent, 1); if (i < nent && !_fmemcmp(ent[i].name, typed, n)) { only(i); show(i); return; } }
    if (n > 1) { typed[0] = 0; letter(c); }     /* no such name: it begins a new one */
}
static void key(WPARAM k)
{
    int to = cur, step = view == V_LIST ? per : view == V_ICONS ? 1 : 0, down = view == V_ICONS ? cols : 1, page = view == V_ICONS ? seen * cols : view == V_LIST ? seen * per : seen; POINT p; RECT r;
    switch (k) {
    case VK_UP: to -= down; break;
    case VK_DOWN: to += down; break;
    case VK_LEFT: to -= step; break;
    case VK_RIGHT: to += step; break;
    case VK_PRIOR: to = max(to - page, 0); break;
    case VK_NEXT: to = min(to + page, nent - 1); break;
    case VK_HOME: to = 0; break;
    case VK_END: to = nent - 1; break;
    case VK_SPACE: if (cur >= 0) { if (GetKeyState(VK_CONTROL) < 0) mark(cur, !ent[cur].sel); else mark(cur, 1); status(); } return;
    case VK_RETURN: if (nsel == 1) open(list_one()); else if (cur >= 0 && !nsel) open(cur); return;
    case VK_BACK: PostMessage(frame, WM_COMMAND, ID_UP, 0); return;
    case VK_F10: if (GetKeyState(VK_SHIFT) >= 0) return;
        if (cur >= 0 && nsel) { cell(cur, &r); p.x = r.left + 24; p.y = r.top + 12; } else p.x = p.y = 4;
        ClientToScreen(list, &p); context(nsel ? 1 : 0, p); return;
    default: return;
    }
    list_typed(); if (!nent) return;
    if (cur < 0) to = 0;
    if (to < 0 || to >= nent) { if (nsel || cur < 0) return; to = cur; }
    if (GetKeyState(VK_SHIFT) < 0) range(anchor, to); else if (GetKeyState(VK_CONTROL) < 0) set_cur(to); else only(to);
    show(to);
}
static void bar(int what, int pos)
{
    int page = max(seen - 1, 1);
    switch (what) { case SB_LINEUP: scroll_to(top - 1); break; case SB_LINEDOWN: scroll_to(top + 1); break; case SB_PAGEUP: scroll_to(top - page); break; case SB_PAGEDOWN: scroll_to(top + page); break; case SB_THUMBPOSITION: case SB_THUMBTRACK: scroll_to(pos); break; }
}

LRESULT CALLBACK __export ListProc(HWND w, UINT msg, WPARAM a, LPARAM b)
{
    PAINTSTRUCT p; int i; POINT m = MAKEPOINT(b);
    if (dragging && GetCapture() == w && drag_message(msg, a, b)) return 0;
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: BeginPaint(w, &p); paint(p.hdc, &p.rcPaint); EndPaint(w, &p); return 0;
    case WM_SIZE: lay_out(); if (view != V_DETAILS) InvalidateRect(w, NULL, FALSE); return 0;
    case WM_VSCROLL: case WM_HSCROLL: rename_stop(); bar(a, LOWORD(b)); return 0;
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_SETFOCUS: case WM_KILLFOCUS: focus = msg == WM_SETFOCUS; if (focus) in_tree = 0; for (i = first_seen(); i < last_seen(); i++) if (ent[i].sel || i == cur) redraw(i); status(); return 0;
    case WM_KEYDOWN: if (mode != NONE || busy) return 0; key(a); return 0;
    case WM_CHAR: if (a > ' ' && !busy) letter((char)a); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        SetFocus(w); if (mode != NONE) return 0; i = hit(m); from = at = m;
        if (a & MK_SHIFT && i >= 0) { range(anchor, i); }
        else if (a & MK_CONTROL && msg == WM_LBUTTONDOWN) { if (i >= 0) { mark(i, !ent[i].sel); set_cur(i); anchor = i; status(); if (!ent[i].sel) return 0; } }
        else if (i < 0) { if (nsel) list_select(0); }
        else if (!ent[i].sel) only(i); else set_cur(i);
        if (msg == WM_LBUTTONDOWN) { mode = i < 0 ? BAND : PRESSED; SetCapture(w); if (mode == BAND) band(); }
        return 0;
    case WM_MOUSEMOVE:
        if (mode == BAND && (m.x != at.x || m.y != at.y)) { band(); at = m; band(); }
        else if (mode == PRESSED && (abs(m.x - from.x) > 5 || abs(m.y - from.y) > 5)) { HGLOBAL h = list_files(); mode = NONE; ReleaseCapture(); if (h) drag_begin(w, h); }
        return 0;
    case WM_LBUTTONUP:
        i = mode; if (i == NONE) return 0;
        if (i == BAND) band();
        mode = NONE; ReleaseCapture(); if (i == BAND) band_done(); else if (!(a & (MK_CONTROL | MK_SHIFT)) && nsel > 1) only(cur);
        return 0;
    case WM_LBUTTONDBLCLK: if (mode != NONE) { mode = NONE; ReleaseCapture(); } if ((i = hit(m)) >= 0) { only(i); open(i); } return 0;
    case WM_RBUTTONUP: ClientToScreen(w, &m); context(nsel ? 1 : 0, m); return 0;
    case WM_DROPFILES: { char to[MAXP]; POINT q; DragQueryPoint((HDROP)a, &q); i = list_target(q, to); list_mark(-1); dropped((HGLOBAL)a, i, to); return 0; }
    }
    return DefWindowProc(w, msg, a, b);
}

BOOL list_open(HINSTANCE before)
{
    WNDCLASS c; memset(&c, 0, sizeof c); c.style = CS_DBLCLKS; c.lpfnWndProc = (WNDPROC)ListProc; c.hInstance = inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.lpszClassName = "VelaList";
    if (!before && !RegisterClass(&c)) return FALSE;
    list = CreateWindow("VelaList", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_HSCROLL | WS_CLIPSIBLINGS | WS_CLIPCHILDREN, 0, 0, 10, 10, frame, (HMENU)2, inst, NULL); if (!list) return FALSE;
    DragAcceptFiles(list, TRUE); return TRUE;
}
void list_close(void) { forget_pics(); if (mem) { GlobalUnlock(mem); GlobalFree(mem); } if (where_mem) { GlobalUnlock(where_mem); GlobalFree(where_mem); } }
