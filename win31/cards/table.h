/* table.h - what the card games share.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

   state.c, freecell.c and spider.c know the rules and nothing of Windows: the tests compile them on Linux.  table.c is the
   window; each game is state.c, table.c and its own rules. */
#ifndef TABLE_H
#define TABLE_H
typedef unsigned char u8; typedef unsigned short u16;
#ifdef HOST
typedef unsigned int u32;
#define FAR
#else
typedef unsigned long u32;
#define FAR __far
#endif

/* a card: suit * 13 + rank, suits clubs, diamonds, hearts, spades, rank 0 to 12; 128 more: face down */
#define DOWN 128
#define RANK(c) (((c) & 127) % 13)
#define SUIT(c) (((c) & 127) / 13)
#define RED(c) (SUIT(c) == 1 || SUIT(c) == 2)
#define PILES 20
#define DEEP 104
#define NONE 255
extern u8 card[PILES][DEEP], count[PILES];
#define TOP(p) (card[p][count[p] - 1])

/* moves.  to NONE: ten cards from the stock, one to each column */
typedef struct { u8 from, to, n, how; } Move;
#define FLIP 1                          /* a card was turned over where they came from */
#define AUTO 2                          /* it followed by itself: undone together with the one before it */
#define MOVES 5000
extern Move FAR *moves; extern u16 nmoves; extern u16 acts;     /* MOVES of them; acts: all that the player did, undoing too */
extern u32 seed; extern u8 level;

void start(u32 seed, u8 level);
u8   legal(const Move *m);
void apply(Move *m, u8 how);            /* and remembers it */
u8   take_back(Move *m);                /* the last one; 0: none.  m: what it was */

/* the rules: freecell.c or spider.c */
extern const u8 n_piles, n_cols, g_home;        /* g_home: the first of those where cards end; n_cols: columns side by side */
void g_deal(void);                      /* from seed and level */
u8   g_lift(u8 p, u8 i);                /* the cards from i on can be taken together */
u8   g_drop(u8 p, u8 i, u8 to);         /* and be put there */
u8   g_pick(u8 p, u8 i, u8 *to);        /* pile p was chosen at card i, and then *to: from which card on to move, or NONE */
u8   g_auto(Move *m);                   /* what follows by itself */
u8   g_twice(u8 p, u8 i, Move *m);      /* a double click */
u8   g_hint(u16 k, Move *m);            /* the k-th idea, the best first */
u8   g_won(void);
u8   g_can_deal(void);
/* where a pile is, for a table of w x h and cards of cw x ch; dy: between cards that are face down, and face up */
typedef struct { int x, y, dx, down, up; u8 place; } Spot;      /* place: PLAIN, an outline when empty; HEAP: only the last card is seen; STACK; ROW */
enum { PLAIN, HEAP, STACK, ROW };       /* STACK: the stock, one back for each ten cards; ROW: heaps that overlap, their first card is seen */
void g_spot(u8 p, int w, int h, int cw, int ch, Spot *s);
#endif
