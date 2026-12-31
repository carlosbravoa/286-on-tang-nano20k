/* files.h - the file windows.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "../common.h"
#include <shellapi.h>
#include "res.h"

/* the pictures, in the order of pics.py: first the kinds of files, which have a large one too */
enum { K_FILE, K_FOLDER, K_PROGRAM, K_DOSPROG, K_TEXT, K_DOC, K_PICTURE, K_SOUND, K_HELP, K_FONT, K_SETTINGS, K_SYSTEM, K_ARCHIVE, K_FLOPPY, K_DISK, K_CD, K_NET, K_COMPUTER, K_BIN, K_BINFULL, NKIND,
       P_OPEN = NKIND, P_UP, P_CUT, P_COPY, P_PASTE, P_DELETE, P_PROPS, P_VICONS, P_VLIST, P_VDETAILS, NART };
#define SLOT_ART 0
#define ART_WINDOW K_PROGRAM
#define SLOT_DYN NART                           /* icons out of programs */
#ifdef FIND
#define NDYN 0                                  /* Find has none */
#else
#define NDYN 66
#endif
#define NSLOT (SLOT_DYN + NDYN)

/* A place is "" for the computer, "*" for the recycle bin, or a directory: "C:\", "C:\WINDOWS".  In the letters of DOS (OEM), capitals. */
#define MAXP 80
#define DOS_MAX 66                              /* the longest path that DOS takes */
#define ALL_FILES (_A_SUBDIR | _A_HIDDEN | _A_SYSTEM | _A_RDONLY | _A_ARCH)
#define IS_COMPUTER(p) (!*(p))
#define IS_BIN(p) (*(p) == '*')

/* dos.c */
void join(char *to, char *dir, char FAR *name); char *last(char *path); void parent(char *path);
void pretty(char FAR *to, char FAR *name);      /* README.TXT: Readme.txt, in the letters of Windows */
void show_path(char *to, char *place);          /* C:\WINDOWS\SYSTEM: C:\Windows\System */
int  drive_kind(int d); int is_fixed(char *place); void drive_name(int d, char *to); void drives_look(void);
int  kind_of(char FAR *name, int attr); int why(void); int is_there(char *path); int valid_name(char *name);
void comma(u32 v, char *to); void size_text(u32 v, char *to); void kb_text(u32 v, char *to); void date_text(u16 d, char *to); void time_text(u16 t, char *to); void formats(void);
int  running(char *path); int launch(char *path, char *with);

/* files.c */
extern HWND frame, tree, list, address; extern char here[MAXP]; extern int view, sort_by, sort_down, hidden, early, busy, in_tree /* had the keyboard last */;
enum { V_ICONS, V_LIST, V_DETAILS };
int  say(char *what, int kind); void complain(int code, char *path);    /* of DOS */
int  go(char *place, int from_tree); void status(void); void context(int which, POINT screen);
enum { TOO_LONG = 1000, IN_USE, BIN_FULL };          /* more reasons for complain() */
int  dialog(int id, DLGPROC f); void center(HWND d);
void rename_here(HWND pane, RECT *r, char *path); void rename_stop(void);
void notify(char *one, char *two);              /* places that have changed, to all file windows */
#define CHANGED (WM_USER + 40)                  /* wParam, lParam: atoms of the places */

/* list.c */
typedef struct { char name[13]; u8 attr; u32 size; u16 date, time; u8 kind, sel; u16 pic; } Entry;     /* pic: 1.. an icon out of the program, 0xFFFF: it has none */
extern int nent, nsel; extern Entry FAR *ent;
BOOL list_open(HINSTANCE before); void list_close(void); int list_read(int keep); void list_view(void); void list_sort(void);
int  list_path(int i, char *to); int list_one(void); HGLOBAL list_files(void); u32 list_bytes(int only); void list_select(int how); void list_rename(char FAR *name); void list_pick(char FAR *name); void list_typed(void);
int  list_target(POINT p, char *to); void list_mark(int i); void list_header(HDC dc, int x, int y, int w); void list_sort_at(int x); int list_idle(void);
void icon_of(HDC dc, int x, int y, int kind);     /* a large one */
u32 disk_free(int d); int disk_idle(void);
u32 FAR *disk_size(int d);                      /* KB: all, free */
int  bin_entry(int i, char *dir);               /* its number in the bin, and where it was */

/* tree.c */
BOOL tree_open(HINSTANCE before); void tree_close(void); void tree_start(void); void tree_follow(char *place); void tree_changed(char *place); int tree_path(char *to);
int  tree_target(POINT p, char *to); void tree_mark(int i); int tree_idle(void); void tree_rename(void); void tree_keep(void); HGLOBAL tree_files(void); void tree_scroll(int by);

/* drag.c */
enum { T_NONE, T_PLACE, T_PROGRAM, T_OTHER };
void drag_begin(HWND pane, HGLOBAL files); int drag_message(UINT msg, WPARAM a, LPARAM b); extern int dragging;
void dropped(HGLOBAL files, int kind, char *to);
typedef struct { u16 first; POINT at; u16 outside; } Drop;      /* as SHELL.DLL reads it; then the names, each with a 0, and another 0.  In the letters of Windows */

/* ops.c */
enum { COPY, MOVE, ERASE, TRASH, COUNT };
int  files_do(int what, HGLOBAL files, char *to); int do_restore(void); int do_erase(void); void do_empty(void);
int  make_folder(char *in, char *name); void count(HGLOBAL files, u32 *bytes, u32 *files_in, u32 *folders);
extern char src[MAXP + 20], dst[MAXP + 20]; int walk(int what, int attr, u32 size, u16 date, u16 time); int fail(int code, char *path);

/* bin.c */
#define BIN_DIR "VELABIN"
typedef struct { u8 used, attr; char stored[13], path[67]; u16 date, time; u32 size; u8 more[6]; } Rec;   /* 96 bytes, in VELABIN\INDEX */
int  bin_full(void); int bin_put(int attr, u32 size, u16 date, u16 time); int bin_each(int (*what)(int number, Rec *r)); int bin_restore(int number); int bin_erase(int number); void bin_empty(void); int in_bin(char *path);

/* props.c */
void properties(void);
