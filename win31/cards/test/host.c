/* host.c - the rules on this computer, for rules.py.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later */
#include "../table.h"
static Move all[MOVES];
void begin(u32 s, u8 l) { moves = all; start(s, l); }
int try_move(int from, int to, int n, int how) { Move m; m.from = (u8)from; m.to = (u8)to; m.n = (u8)n; m.how = 0; if (!legal(&m)) return 0; apply(&m, (u8)how); return 1; }
