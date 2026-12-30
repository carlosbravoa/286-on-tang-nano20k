/* freecell.c - the rules of FreeCell.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
   Piles: 0 to 7 the columns, 8 to 11 the free cells, 12 to 15 one for each suit */
#include "table.h"

#define CELL 8
#define HOME 12
const u8 n_piles = 16, n_cols = 8, g_home = HOME;

void g_deal(void)                       /* the numbers of the games are those that everybody uses */
{
    u8 d[52], i, k; u32 r = seed;
    for (i = 0; i < 52; i++) d[i] = i;
    for (i = 0; i < 52; i++) {
        r = r * 214013ul + 2531011ul; k = (u8)((u16)((r >> 16) & 0x7FFF) % (52 - i));
        card[i & 7][count[i & 7]++] = (u8)((d[k] & 3) * 13 + (d[k] >> 2)); d[k] = d[51 - i];
    }
}
static u8 follows(u8 on, u8 c) { return RANK(on) == RANK(c) + 1 && RED(on) != RED(c); }
u8 g_lift(u8 p, u8 i)
{
    u8 k; if (i >= count[p] || p >= HOME) return 0;
    for (k = i + 1; k < count[p]; k++) if (!follows(card[p][k - 1], card[p][k])) return 0;
    return 1;
}
static u8 most(u8 to)                   /* so many cards can go to a column one by one, with the free cells and columns */
{
    u8 k, cells = 1, empty = 0; for (k = CELL; k < HOME; k++) cells += !count[k]; for (k = 0; k < CELL; k++) empty += !count[k] && k != to;
    return empty > 3 ? 52 : cells << empty;
}
u8 g_drop(u8 p, u8 i, u8 to)
{
    u8 n = count[p] - i, c = card[p][i];
    if (p == to || !g_lift(p, i)) return 0;
    if (to >= HOME) return n == 1 && SUIT(c) == to - HOME && RANK(c) == count[to];
    if (to >= CELL) return n == 1 && !count[to];
    return n <= most(to) && (!count[to] || follows(TOP(to), c));
}
u8 g_pick(u8 p, u8 i, u8 *to)
{
    u8 k, n = count[p]; if (!n) return NONE;
    if (*to >= HOME) { *to = HOME + SUIT(TOP(p)); return g_drop(p, n - 1, *to) ? n - 1 : NONE; }
    if (*to >= CELL) return g_drop(p, n - 1, *to) ? n - 1 : NONE;
    if (count[*to]) { for (k = 0; k < n; k++) if (g_drop(p, k, *to)) return k; return NONE; }
    for (; i < n; i++) if (g_drop(p, i, *to)) return i;
    return NONE;
}
static u8 idea(Move *m, u8 p, u8 i, u8 to) { m->from = p; m->to = to; m->n = count[p] - i; m->how = 0; return 1; }
u8 g_auto(Move *m)                      /* home, when no card on the table can need it any more */
{
    u8 p, c, r, s = 0;
    for (p = 0; p < HOME; p++) if (count[p]) {
        c = TOP(p); r = RANK(c); s = SUIT(c); if (r != count[HOME + s]) continue;
        if (r < 2 || (RED(c) ? count[HOME] >= r && count[HOME + 3] >= r : count[HOME + 1] >= r && count[HOME + 2] >= r)) return idea(m, p, count[p] - 1, HOME + s);
    }
    return 0;
}
u8 g_twice(u8 p, u8 i, Move *m)
{
    u8 k; (void)i; if (p >= HOME || !count[p]) return 0;
    k = HOME + SUIT(TOP(p)); if (g_drop(p, count[p] - 1, k)) return idea(m, p, count[p] - 1, k);
    if (p < CELL) for (k = CELL; k < HOME; k++) if (!count[k]) return idea(m, p, count[p] - 1, k);
    return 0;
}
u8 g_hint(u16 k, Move *m)
{
    u8 p, i, t, kind;
    for (kind = 0; kind < 5; kind++) for (p = 0; p < HOME; p++) if (count[p]) {
        if (kind == 0) { t = HOME + SUIT(TOP(p)); if (g_drop(p, count[p] - 1, t) && !k--) return idea(m, p, count[p] - 1, t); }
        else if (kind == 1) { for (t = 0; t < CELL; t++) if (count[t] && t != p) for (i = 0; i < count[p]; i++) if (g_drop(p, i, t) && !(i && follows(card[p][i - 1], card[p][i])) && !k--) return idea(m, p, i, t); }
        else if (kind == 2) { for (t = 0; t < CELL; t++) if (!count[t]) { for (i = 0; i < count[p] && !g_drop(p, i, t); i++) ; if (i < count[p] && (i || p >= CELL) && !k--) return idea(m, p, i, t); break; } }
        else if (kind == 4) {           /* a part of a run */
            u8 empty = 0;
            for (t = 0; t < CELL; t++) if (t != p && (count[t] || !empty++)) {
                for (i = 0; i < count[p] && !g_drop(p, i, t); i++) ;
                if (!count[t] && i < count[p] && (i || p >= CELL)) i++;         /* that one was the third kind */
                for (; i < count[p]; i++) if (i && follows(card[p][i - 1], card[p][i]) && g_drop(p, i, t) && !k--) return idea(m, p, i, t);
            }
        }
        else if (p < CELL) for (t = CELL; t < HOME; t++) if (!count[t]) { if (!k--) return idea(m, p, count[p] - 1, t); break; }
    }
    return 0;
}
u8 g_won(void) { return count[HOME] + count[HOME + 1] + count[HOME + 2] + count[HOME + 3] == 52; }
u8 g_can_deal(void) { return 0; }

void g_spot(u8 p, int w, int h, int cw, int ch, Spot *s)
{
    int gap = (w - 8 * cw) / 9, n = count[p], x; if (gap > 18) gap = 18; if (gap < 2) gap = 2;
    x = (w - 8 * cw - 7 * gap) / 2; if (x < 0) x = 0; s->dx = 0; s->down = s->up = 0; s->place = HEAP;
    s->x = x + (p < CELL ? p : p - CELL) * (cw + gap); s->y = 4;
    if (p < CELL) { s->y = ch + 12; s->up = 24; s->place = PLAIN; if (n > 1 && s->y + ch + 4 + (n - 1) * 24 > h) { s->up = (h - s->y - ch - 4) / (n - 1); if (s->up < 9) s->up = 9; } }
}
