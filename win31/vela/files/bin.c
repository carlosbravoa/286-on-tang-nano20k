/* bin.c - the recycle bin: a hidden directory VELABIN on each hard disk, with a list of what is in it
   Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   A file keeps its place on the disk, only its directory entry moves.  INDEX has a record of 96 bytes for each: where it was, and its name here. */
#include "files.h"
#include <dos.h>
#include <direct.h>
#include <io.h>
#include <fcntl.h>
#define MOST 2000                               /* on each disk; the number of an entry is disk * 2048 + record */

static void at(char *to, int d, char *name) { to[0] = d + 'A'; strcpy(to + 1, ":\\" BIN_DIR); if (name) { strcat(to, "\\"); strcat(to, name); } }
int in_bin(char *p) { int n = strlen(BIN_DIR); return p[1] == ':' && !strncmp(p + 3, BIN_DIR, n) && (!p[3 + n] || p[3 + n] == '\\'); }
int bin_full(void) { int d; char p[MAXP]; unsigned a; for (d = 2; d < 26; d++) if (drive_kind(d) == K_DISK) { at(p, d, "INDEX"); if (!_dos_getfileattr(p, &a)) return 1; } return 0; }

static int open_index(int d, int make)          /* -1: there is none */
{
    char p[MAXP]; int f; unsigned a;
    at(p, d, "INDEX"); if (!_dos_open(p, O_RDWR, &f)) return f;
    if (!make) return -1;
    at(p, d, 0); if (_dos_getfileattr(p, &a)) { if (mkdir(p)) return -1; _dos_setfileattr(p, _A_HIDDEN); }
    at(p, d, "INDEX"); return _dos_creat(p, _A_NORMAL, &f) ? -1 : f;
}
static int get(int f, int i, Rec *r) { unsigned n; return _llseek(f, (long)i * sizeof *r, 0) < 0 || _dos_read(f, r, sizeof *r, &n) || n < sizeof *r ? 0 : 1; }
static int put(int f, int i, Rec *r) { unsigned n; return _llseek(f, (long)i * sizeof *r, 0) < 0 || _dos_write(f, r, sizeof *r, &n) || n < sizeof *r ? 0 : 1; }
static int sane(Rec *r) { return r->used == 1 && !r->stored[12] && !r->path[66] && r->path[1] == ':' && r->path[2] == '\\' && r->stored[0] && !strchr(r->stored, '\\'); }

int bin_each(int (*what)(int, Rec *))           /* until it says 0 */
{
    int d, f, i, go_on = 1; Rec r;
    for (d = 2; d < 26 && go_on; d++) if (drive_kind(d) == K_DISK && (f = open_index(d, 0)) >= 0) { for (i = 0; go_on && i < MOST && get(f, i, &r); i++) if (sane(&r)) go_on = what(d * 2048 + i, &r); _dos_close(f); }
    return go_on;
}
static void tidy(int d)                         /* without anything in it, there is no index */
{
    int i, f = open_index(d, 0), used = 0; Rec r; char p[MAXP]; if (f < 0) return;
    for (i = 0; !used && get(f, i, &r); i++) used = sane(&r);
    _dos_close(f); if (!used) { at(p, d, "INDEX"); remove(p); }
}

int bin_put(int attr, u32 size, u16 date, u16 time)     /* src */
{
    int d = src[0] - 'A', f, i; Rec r; struct dosdate_t t; struct dostime_t h; char *e;
    f = open_index(d, 1); if (f < 0) return fail(why(), src);
    for (i = 0; i < MOST && get(f, i, &r) && r.used; i++) ;
    if (i == MOST) { _dos_close(f); return fail(BIN_FULL, src); }
    memset(&r, 0, sizeof r); r.used = 1; r.attr = attr; r.size = size; copy(r.path, src, sizeof r.path); _dos_getdate(&t); _dos_gettime(&h);
    r.date = (t.year - 1980) << 9 | t.month << 5 | t.day; r.time = h.hour << 11 | h.minute << 5 | h.second / 2;
    wsprintf(r.stored, "D%05u", i); if (!(attr & _A_SUBDIR) && (e = strchr(last(src), '.')) != 0) strcat(r.stored, e); at(dst, d, r.stored);
    if (is_there(dst)) { char s[MAXP + 20]; strcpy(s, src); strcpy(src, dst); if (attr & _A_SUBDIR) { r.stored[0] = 'E'; at(dst, d, r.stored); } else { _dos_setfileattr(src, _A_NORMAL); remove(src); } strcpy(src, s); }      /* left over from a list that was lost */
    if (!put(f, i, &r)) { i = why(); _dos_close(f); return fail(i ? i : 112, src); }
    { int ok; char s[MAXP]; strcpy(s, dst); ok = attr & _A_SUBDIR ? walk(MOVE, attr, size, date, time) : rename(src, dst) ? fail(why(), src) : 1; if (!ok && !is_there(s)) { r.used = 0; put(f, i, &r); } _dos_close(f); if (!ok) tidy(d); return ok; }
}
static int take(int number, Rec *r, int *f) { *f = open_index(number / 2048, 0); if (*f < 0) return fail(2, "INDEX"); if (get(*f, number % 2048, r) && sane(r)) return 1; _dos_close(*f); return fail(2, "INDEX"); }
static int gone(int number, Rec *r, int f) { r->used = 0; put(f, number % 2048, r); _dos_close(f); tidy(number / 2048); return 1; }

int bin_restore(int number)
{
    Rec r; int f, ok; char *p; struct find_t t; if (!take(number, &r, &f)) return 0;
    at(src, number / 2048, r.stored); if (_dos_findfirst(src, ALL_FILES, &t)) { fail(2, r.path); return gone(number, &r, f) - 1; }
    for (p = r.path + 3; *p; p++) if (*p == '\\') { *p = 0; if (!is_there(r.path) && mkdir(r.path)) { ok = why(); _dos_close(f); return fail(ok, r.path); } *p = '\\'; }        /* the way to it */
    strcpy(dst, r.path); ok = walk(MOVE, t.attrib, t.size, t.wr_date, t.wr_time); at(src, number / 2048, r.stored);
    if (is_there(src)) { _dos_close(f); return ok; }
    return gone(number, &r, f) && ok;
}
int bin_erase(int number)
{
    Rec r; int f; struct find_t t; if (!take(number, &r, &f)) return 0;
    at(src, number / 2048, r.stored); if (!_dos_findfirst(src, ALL_FILES, &t) && !walk(ERASE, t.attrib, t.size, 0, 0)) { _dos_close(f); return 0; }
    return gone(number, &r, f);
}
void bin_empty(void) { int d; unsigned a; for (d = 2; d < 26; d++) if (drive_kind(d) == K_DISK) { at(src, d, 0); if (!_dos_getfileattr(src, &a) && !walk(ERASE, a, 0, 0, 0)) return; } }
