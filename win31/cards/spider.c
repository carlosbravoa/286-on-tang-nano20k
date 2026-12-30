/* spider.c - the rules of Spider, with one, two or four suits.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
   Piles: 0 to 9 the columns, 10 the stock, 11 to 18 the suits that are done */
#include "table.h"

#define STOCK 10
#define DONE 11
const u8 n_piles = 19, n_cols = 10, g_home = DONE;

void g_deal(void)                       /* level: 1, 2 or 4 suits */
{
    static const u8 suits[5][4] = { { 3, 3, 3, 3 }, { 3, 3, 3, 3 }, { 2, 3, 2, 3 }, { 0, 1, 2, 3 }, { 0, 1, 2, 3 } };
    u8 d[104], i, k, t; u32 r = seed;
    for (i = 0; i < 104; i++) d[i] = suits[level][i / 13 & 3] * 13 + i % 13;
    for (i = 104; i > 1; i--) { r = r * 1103515245ul + 12345; k = (u8)((u16)(r >> 16) % i); t = d[k]; d[k] = d[i - 1]; d[i - 1] = t; }
    for (i = 0; i < 54; i++) card[i % 10][count[i % 10]++] = d[i] | (i < 44 ? DOWN : 0);
    for (; i < 104; i++) card[STOCK][count[STOCK]++] = d[i] | DOWN;
}
static u8 run(u8 p)                     /* the first of those that go together at the end of a column */
{
    u8 i = count[p] - 1; while (i && !(card[p][i - 1] & DOWN) && card[p][i - 1] == card[p][i] + 1 && RANK(card[p][i]) != 12) i--; return i;
}
u8 g_lift(u8 p, u8 i) { return p < STOCK && i < count[p] && !(card[p][i] & DOWN) && i >= run(p); }
u8 g_drop(u8 p, u8 i, u8 to)
{
    if (p == to || !g_lift(p, i)) return 0;
    if (to >= DONE) return !count[to] && count[p] - i == 13;
    return to < STOCK && (!count[to] || RANK(TOP(to)) == RANK(card[p][i]) + 1);
}
u8 g_pick(u8 p, u8 i, u8 *to)
{
    u8 k; if (p >= STOCK || *to >= STOCK || !count[p]) return NONE;
    if (count[*to]) { for (k = run(p); k < count[p]; k++) if (g_drop(p, k, *to)) return k; return NONE; }
    return g_drop(p, i, *to) ? i : NONE;
}
static u8 idea(Move *m, u8 p, u8 i, u8 to) { m->from = p; m->to = to; m->n = count[p] - i; m->how = 0; return 1; }
u8 g_auto(Move *m)
{
    u8 p, i, t;
    for (p = 0; p < STOCK; p++) if (count[p] >= 13 && (i = run(p)) == count[p] - 13) { for (t = DONE; count[t]; t++) ; return idea(m, p, i, t); }
    return 0;
}
u8 g_can_deal(void) { u8 p; for (p = 0; p < STOCK; p++) if (!count[p]) return 0; return count[STOCK] >= 10; }
static u8 best(u8 p, u8 i, u8 kind, u8 from)    /* a column for it, from one on: 0 of the same suit, 1 of another, 2 empty */
{
    u8 t; for (t = from; t < STOCK; t++) if (g_drop(p, i, t) && (count[t] ? SUIT(TOP(t)) != SUIT(card[p][i]) : 2) == kind) return t; return NONE;
}
u8 g_twice(u8 p, u8 i, Move *m)
{
    u8 kind, t; if (p >= STOCK || !count[p]) return 0; if (i < run(p)) i = run(p);
    for (kind = 0; kind < 3; kind++) if ((t = best(p, i, kind, 0)) != NONE) return idea(m, p, i, t);
    return 0;
}
u8 g_hint(u16 k, Move *m)
{
    u8 kind, p, i, t;
    for (kind = 0; kind < 3; kind++) for (p = 0; p < STOCK; p++) if (count[p]) {
        i = run(p); if (kind == 2 && !i) continue;      /* from an empty column to another */
        if (kind == 1 && i && !(card[p][i - 1] & DOWN) && RANK(card[p][i - 1]) == RANK(card[p][i]) + 1) continue;      /* it already is on such a one */
        for (t = 0; (t = best(p, i, kind, t)) != NONE; t++) { if (!k--) return idea(m, p, i, t); if (kind == 2) break; }
    }
    if (g_can_deal() && !k) { m->from = STOCK; m->to = NONE; m->n = 10; m->how = 0; return 1; }
    return 0;
}
u8 g_won(void) { u8 p; for (p = DONE; p < DONE + 8; p++) if (!count[p]) return 0; return 1; }

void g_spot(u8 p, int w, int h, int cw, int ch, Spot *s)
{
    int gap = (w - 10 * cw) / 11, x, i, a = 0, b = 0, room; if (gap > 14) gap = 14; if (gap < 1) gap = (w - cw - 2) / 9 - cw;        /* less than 0: they overlap */
    x = (w - 10 * cw - 9 * gap) / 2; if (x < 0) x = 0; s->dx = 0; s->down = s->up = 0; s->place = PLAIN;
    i = h < 560 ? 44 : ch + 5;          /* on a low window the bottom row shows only its upper half */
    if (p < STOCK) {
        s->x = x + p * (cw + gap); s->y = 5; s->down = 8; s->up = 22; room = h - i - 6 - s->y - ch;
        for (i = 0; i + 1 < count[p]; i++) if (card[p][i] & DOWN) a++; else b++;
        while (a * s->down + b * s->up > room && s->up > 7) { s->up--; if (s->down > 4 && s->up < 16) s->down = 4; }
    } else if (p == STOCK) { s->x = x + 9 * (cw + gap); s->y = h - i; s->dx = -12; s->place = STACK; }
    else { s->x = x + (p - DONE) * 20; s->y = h - i; s->place = ROW; }
}
