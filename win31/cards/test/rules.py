#!/usr/bin/env python3
"""rules.py FREECELL.SO SPIDER.SO [SEED [GAMES]] - the rules against others written apart in Python; known games; undoing.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes, random, sys
seed0 = int(sys.argv[3]) if len(sys.argv) > 3 else 1; games = int(sys.argv[4]) if len(sys.argv) > 4 else 60; R = random.Random(seed0); bad = 0
class Move(ctypes.Structure): _fields_ = [(k, ctypes.c_uint8) for k in ('frm', 'to', 'n', 'how')]
def check(ok, *what):
    global bad
    if not ok: bad += 1; print('WRONG', *what) if bad < 20 else None
class Game:
    def __init__(s, lib): s.L = ctypes.CDLL(lib); s.c = ((ctypes.c_uint8 * 104) * 20).in_dll(s.L, 'card'); s.n = (ctypes.c_uint8 * 20).in_dll(s.L, 'count'); s.N = ctypes.c_uint8.in_dll(s.L, 'n_piles').value; s.L.begin.argtypes = [ctypes.c_uint32, ctypes.c_uint8]; s.moves = ctypes.c_uint16.in_dll(s.L, 'nmoves')
    def t(s): return [list(s.c[p][:s.n[p]]) for p in range(s.N)]
    def ask(s, f, *a): m = Move(); return (m.frm, m.to, m.n) if f(*a, ctypes.byref(m)) & 255 else None
red = lambda c: c // 13 in (1, 2)
def fc(t, p, i, to):                            # may the cards from i on go there?
    q = t[p][i:]
    if p >= 12 or p == to or not q: return False
    if any(a % 13 != b % 13 + 1 or red(a) == red(b) for a, b in zip(q, q[1:])): return False
    if to >= 12: return len(q) == 1 and q[0] // 13 == to - 12 and q[0] % 13 == len(t[to])
    if to >= 8: return len(q) == 1 and not t[to]
    free = sum(not t[k] for k in range(8, 12)); empty = sum(not t[k] for k in range(8) if k != to)
    return len(q) <= (free + 1) * 2 ** empty and (not t[to] or (t[to][-1] % 13 == q[0] % 13 + 1 and red(t[to][-1]) != red(q[0])))
def sp(t, p, i, to):
    q = t[p][i:]
    if p >= 10 or p == to or not q or to == 10 or any(c & 128 for c in q): return False
    if any(a // 13 != b // 13 or a % 13 != b % 13 + 1 for a, b in zip(q, q[1:])): return False
    if to > 10: return len(q) == 13 and not t[to]
    return not t[to] or t[to][-1] % 13 == q[0] % 13 + 1
F, S = Game(sys.argv[1]), Game(sys.argv[2]); name = lambda c: 'A23456789TJQK'[c % 13] + 'CDHS'[c // 13]
known = {1: 'JD 2D 9H JC 5D 7H 7C 5H KD KC 9S 5S AD QC KH 3H 2S KS 9D QD JS AS AH 3C 4C 5C TS QH 4H AC 4D 7S 3S TD 4S TH 8H 2C JH 7D 6D 8S 8D QS 6C 3D 8C TC 6S 9C 2H 6H',
    617: '7D AD 5C 3S 5S 8C 2D AH TD 7S QD AC 6D 8H AS KH TH QC 3H 9D 6S 8D 3D TC KD 5H 9S 3C 8S 7H 4D JS 4C QS 9C 9H 7C 6H 2C 2S 4S TS 2H 5D JC 6C JH QH JD KS KC 4H'}
for k, v in known.items(): F.L.begin(k, 0); t = F.t(); check([name(t[i % 8][i // 8]) for i in range(52)] == v.split(), 'game', k)
longest = [0, 0]; hints = 0; won = 0; dealt = 0; dones = 0
for g in range(games):
    for G, rule, lv in ((F, fc, 0), (S, sp, (1, 2, 4)[g % 3])):
        G.L.begin(R.randrange(1, 1000001), lv); t = G.t(); deck = sorted(c & 127 for p in t for c in p)
        check(deck == (list(range(52)) if G is F else sorted([s * 13 + r for s in {1: [3] * 8, 2: [2, 3] * 4, 4: [0, 1, 2, 3] * 2}[lv] for r in range(13)])), 'cards', lv)
        if G is S: check([len(p) for p in t[:11]] == [6] * 4 + [5] * 6 + [50] and all((c & 128 == 0) == (i == len(p) - 1) for p in t[:10] for i, c in enumerate(p)), 'spider, the deal')
        hist = []; seen = set(); idle = 0
        for step in range(400):
            t = G.t(); can = [(p, i, to) for p in range(G.N) for i in range(len(t[p])) for to in range(G.N) if rule(t, p, i, to)]
            mine = [(p, i, to) for p in range(G.N) for i in range(len(t[p])) for to in range(G.N) if G.L.g_drop(p, i, to) & 255]; check(can == mine, 'what is allowed', lv, set(can) ^ set(mine))
            check(all(bool(G.L.g_lift(p, i) & 255) == any(rule([t[p][i:]] + [[]] * 18 if G is S else [t[p][i:]] + [[]] * 15, 0, 0, 1) for _ in (0,)) for p in range(8 if G is F else 10) for i in range(len(t[p]))), 'lifting')
            h = []
            while (m := G.ask(G.L.g_hint, len(h))) and len(h) < 200: h.append(m)
            hints += len(h); check(len(h) < 200 and len(set(h)) == len(h), 'the same idea twice', h)
            for m in h: check((m[1] == 255 and G is S and len(t[10]) and all(t[:10])) or (m[0], len(t[m[0]]) - m[2], m[1]) in can, 'an idea', m)
            if not h: check(not [1 for p, i, to in can if t[to] or i or p >= 8] if G is F else not [1 for p, i, to in can if t[to] and t[to][-1] // 13 == t[p][i] // 13 and not (i and t[p][i - 1] == t[p][i] + 1)], 'no idea, but there are moves', can)
            for _ in range(3):
                p = R.randrange(G.N); i = R.randrange(len(t[p]) + 1); b = ctypes.c_uint8(R.randrange(G.N)); i = min(i, max(0, len(t[p]) - 1)); k = G.L.g_pick(p, i, ctypes.byref(b)) & 255; check(k == 255 or (p, k, b.value) in can, 'picking', p, i, b.value, k)
                m = G.ask(G.L.g_twice, p, i); check(not m or (m[0], len(t[m[0]]) - m[2], m[1]) in can, 'double click', m)
            a = G.ask(G.L.g_auto)
            if a: check((a[0], len(t[a[0]]) - a[2], a[1]) in can and a[1] > (11 if G is F else 10), 'by itself', a)
            m = a or (h and (h[0] if R.random() < .6 else R.choice(h))) or None
            if not m: break
            check(G.L.try_move(*m, 2 if a else 0), 'a move', m); hist.append((t, bool(a))); u = G.t()
            w = [list(p) for p in t]
            if m[1] == 255: dealt += 1; [w[k].append(w[10].pop() & 127) for k in range(10)]
            else:
                w[m[1]] += w[m[0]][-m[2]:]; del w[m[0]][-m[2]:]; dones += G is S and m[1] > 10
                if w[m[0]]: w[m[0]][-1] &= 127
            check(u == w, 'what a move does', m); longest[G is S] = max(longest[G is S], max(map(len, u)))
            if G.L.g_won() & 255: won += 1; check(sum(map(len, u[12:16] if G is F else u[11:])) == (52 if G is F else 104), 'won'); break
            if R.random() < .05:
                for _ in range(R.randrange(1, 12)):
                    if hist: m = Move(); check(G.L.take_back(ctypes.byref(m)) & 255 and G.t() == hist.pop()[0], 'undoing')
        while hist: m = Move(); G.L.take_back(ctypes.byref(m)); check(G.t() == hist.pop()[0], 'undoing all')
        check(not G.L.take_back(ctypes.byref(Move())) & 255 and G.moves.value == 0, 'nothing more to undo')
print(f'rules, seed {seed0}: {games} games of each, {hints} ideas, {won} won, {dealt} deals, {dones} suits, longest piles {longest} - {bad} wrong'); sys.exit(bad > 0)
