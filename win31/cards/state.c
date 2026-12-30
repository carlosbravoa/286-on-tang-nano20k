/* state.c - the cards on the table, and undoing.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include <string.h>
#include "table.h"

u8 card[PILES][DEEP], count[PILES]; Move FAR *moves; u16 nmoves, acts; u32 seed; u8 level;

void start(u32 s, u8 l) { memset(count, 0, sizeof count); nmoves = acts = 0; seed = s; level = l; g_deal(); }

u8 legal(const Move *m)
{
    if (m->from >= n_piles) return 0;
    if (m->to == NONE) return m->n == 10 && g_can_deal() && m->from == 10;
    return m->to < n_piles && m->to != m->from && m->n && m->n <= count[m->from] && g_drop(m->from, count[m->from] - m->n, m->to);
}

static void carry(u8 from, u8 to, u8 n) { memcpy(card[to] + count[to], card[from] + count[from] - n, n); count[to] += n; count[from] -= n; }

void apply(Move *m, u8 how)
{
    u8 k;
    if (nmoves == MOVES) {              /* the oldest are forgotten, but not half of what goes together */
        u16 i, d = MOVES / 4; while (d < nmoves && moves[d].how & AUTO) d++;
        for (i = d; i < nmoves; i++) moves[i - d] = moves[i]; nmoves -= d;
    }
    m->how = how;
    if (m->to == NONE) for (k = 0; k < 10; k++) { carry(m->from, k, 1); TOP(k) &= 127; }
    else { carry(m->from, m->to, m->n); if (count[m->from] && TOP(m->from) & DOWN) { TOP(m->from) &= 127; m->how |= FLIP; } }
    moves[nmoves++] = *m;
}

u8 take_back(Move *m)
{
    u8 k; if (!nmoves) return 0;
    *m = moves[--nmoves];
    if (m->to == NONE) for (k = 10; k--; ) { TOP(k) |= DOWN; carry(k, m->from, 1); }
    else { if (m->how & FLIP) TOP(m->from) |= DOWN; carry(m->to, m->from, m->n); }
    return 1;
}
