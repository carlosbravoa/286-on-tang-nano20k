/* cards.h - numbers of the menu and the texts, and the pictures.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#define M_NEW 10
#define M_CHOOSE 11
#define M_AGAIN 12
#define M_UNDO 13
#define M_HINT 14
#define M_DEAL 15
#define M_STATS 16
#define M_BACK 17
#define M_ANIMATE 18
#define M_EXIT 19
#define M_LEVEL 20              /* and the number of suits */
#define M_HOW 30
#define M_LANGUAGE 31
#define M_ABOUT 32
#define M_ESCAPE 33
/* menus, dialogs and texts: English, and Spanish after it */
#define ENGLISH 100
#define SPANISH 200
#define D_ABOUT 0
#define D_HOW 1
#define D_CHOOSE 2
#define D_BACK 3
#define ID_NUMBER 50
#define T_NAME 1
#define T_NOCARDS 2
#define T_MEMORY 3
#define T_GIVEUP 4
#define T_STUCK 5
#define T_WON 6
#define T_EMPTY 7
#define T_STATS 8
#define T_CAPTION 10            /* and the level */
#ifndef RC_INVOKED
/* pics.c: the pictures, those of Windows' Solitaire: 1 to 52 the cards, 54 to 65 the backs */
#define CH 96
#define FULL 71
#define SLIM 60
#define BACKS 12
extern int cw;                          /* width of a card: FULL or SLIM */
int  pics_open(HINSTANCE inst);
void pics_width(int w);
int  pic_in(HDC dc, int id);            /* puts a picture in dc; 0: it cannot be read */
void pics_close(void);
#endif
