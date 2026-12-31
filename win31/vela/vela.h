/* vela.h - Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "common.h"
#include "velahook.h"

/* the icons of icons.c */
#define NSLOT 200
#define SLOT_WIN 0                              /* 32 for the windows */
#define SLOT_ART 32                             /* 16 of our own, in the order of art.h */
#define SLOT_GRP 48                             /* the rest for the program groups */
enum { ART_LOGO = SLOT_ART, ART_PROGRAMS, ART_FILES, ART_SETTINGS, ART_HELP, ART_RUN, ART_OFF, ART_WINDOW, ART_GROUP, ART_DOCS };

/* menu.c */
#define M_LINE 1
#define M_SUB  2
#define M_GREY 4
#define M_MARK 8                                /* with a check mark */
#define MAX_ITEMS 64
#define MAX_TEXT 40
typedef struct { char text[MAX_TEXT]; int id, icon; u8 flags; } Item;
typedef struct { Item item[MAX_ITEMS]; int n, sel, w, h, row, cols, colw, per, banner; HWND win; RECT r; } Menu;
void menu_add(Menu *m, char FAR *text, int icon, int id, int flags);
extern int menu_right;                          /* it was chosen with the right button */
int  menu_track(int id, int x, int y, int below);       /* its lower (below: upper) left corner; what was chosen, or 0 */
void menu_cancel(void);
BOOL menu_init(void); void menu_close(void);
void fill_menu(Menu *m, int id);                /* vela.c: what is in the menu with that number */

/* a program or document with its name and icon */
typedef struct { char name[MAX_TEXT], command[128], dir[68], icon[68]; int index; } Shortcut;   /* icon: file, "" for that of the program */

/* groups.c */
#define ID_GROUP 1000                           /* + group: its menu */
#define ID_ITEM  2000                           /* + group * MAX_ITEMS + item */
void groups_menu(Menu *m); void group_menu(Menu *m, int g); void group_run(int id); BOOL group_item_at(int id, Shortcut *s); int group_key(int key);

/* desktop.c */
BOOL desk_open(int high); void desk_close(void); void desk_down(void); void desk_words(void); void desk_focus(int on); void desk_key(UINT msg, WPARAM k);
void desk_menu(Menu *m, int id); void desk_add(Shortcut FAR *s);
BOOL shortcut_dialog(Shortcut *s); void name_of(char FAR *to, char FAR *path);
HICON icon_of(Shortcut FAR *s, u8 FAR *own);      /* own: destroy it afterwards */

/* shell.c */
extern HWND pm;                                 /* installers take it for Program Manager */
extern int is_shell;                            /* Windows started this instead of Program Manager */
BOOL shell_open(void); void shell_close(void); void shell_startup(char FAR *args); int shell_on(void); BOOL shell_set(int on);
void shell_changed(void);                       /* the groups are not what they were */
void run_shortcut(Shortcut *s, int show, int key);

/* vela.c */
extern HWND bar, root /* has the keyboard for the taskbar, the menus and the desktop; not seen */; extern int cx_screen, cy_screen;
HINSTANCE run(char FAR *line, char FAR *dir, int show);
DWORD WINAPI DoEnvironmentSubst(LPSTR, WORD);    /* SHELL.DLL */
void take_focus(void); void background(void); void files_window(char FAR *what);     /* VELAFILE, with that on its command line */
 int say(char *what, int kind); int dialog(int id, DLGPROC f); void put_dialog(HWND d, int middle);
