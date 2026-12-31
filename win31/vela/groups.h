/* groups.h - the group files of Program Manager.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#define MAX_GROUPS 40
typedef struct { char path[68]; HGLOBAL mem; char FAR *p; u16 size, date, time; int slot, n; u8 order[MAX_ITEMS]; } Group;     /* mem 0: not there */
extern Group grp[MAX_GROUPS];                   /* number k is the line Group(k+1) of PROGMAN.INI */

typedef struct { char magic[4]; u16 sum, size, show; int rect[4], pt[2]; u16 name, cx, cy, format, unused, items; u16 item[1]; } Head;
typedef struct { int pt[2]; u16 index, cb_header, cb_and, cb_xor, header, and, xor, name, command, icon_path; } Def;
typedef struct { u16 id, item, size; char data[1]; } Tag;       /* size: with these three */
#define HEAD 34                                 /* bytes before the numbers of the items */
#define T_FIRST 0x8000u                         /* data: PMCC */
#define T_PATH  0x8101u                         /* the directory of the program */
#define T_KEY   0x8102u                         /* two bytes: its shortcut key */
#define T_SMALL 0x8103u                         /* starts minimised */
#define T_LAST  0xFFFFu

/* groups.c */
char *group_ini(void);                          /* the path of PROGMAN.INI */
int  groups_read(u8 *sorted);                   /* reads what has changed; how many there are, and their numbers by name */
void group_forget(Group *g);                    /* it is read again the next time */
char FAR *group_at(Group *g, u16 where); Def FAR *group_item(Group *g, int i);
char FAR *group_name(int g); int group_named(char FAR *name);  /* -1: none */
Tag FAR *group_tag(Group *g, int i, u16 id);    /* 0: none */
int  group_get(int g, int i, Shortcut *s);      /* 0: there is none; 1; 2: it starts minimised */

/* grpedit.c: they change the files; 0: it could not be done, and the user has been told */
int  group_new(char FAR *name, char FAR *path); /* its number + 1; path "": made from the name */
BOOL group_rename(int g, char FAR *name); BOOL group_delete(int g);
BOOL item_put(int g, int i, Shortcut *s, int key, int small, POINT FAR *at);     /* i -1: a new one, with that key and size; else these stay */
BOOL item_delete(int g, int i);
