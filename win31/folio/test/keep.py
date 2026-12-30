#!/usr/bin/env python3
"""keep.py LIB FONTS SEED [SECONDS] - after changes, the lines and pages that are kept are as those made anew.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, random, struct, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc
D = Doc(sys.argv[1], sys.argv[2]); L = D.L; seed = int(sys.argv[3]); R = random.Random(seed); end = time.time() + float(sys.argv[4] if len(sys.argv) > 4 else 10); n = docs = 0
def pos():
    p = R.randrange(L.t_count()); ln = L.t_length(p); return p << 16 | R.randrange(ln + 1)
while time.time() < end:
    D.random(R, R.randrange(1, 150)); docs += 1; L.t_sync()
    if R.random() < .8:
        while L.t_some(50): pass
    for _ in range(12):
        for _ in range(R.choice([1, 1, 1, 2, 5])):
            k = R.random(); a, b = sorted((pos(), pos())); L.t_step(0, a)
            if k < .5: t = R.choice([b'x', b'hola ', b'\r', b'a\rb\rc', b'\r\r\r\r\r\r\r\r\r\r\r\rxx']); L.t_insert(a, t, len(t), 24 << 8)
            elif k < .65:
                b = min(b, (a >> 16) + R.randrange(4) << 16)
                if a < b: L.t_delete(a, b)
            elif k < .8: L.t_look(a, b, 0xFF00, R.choice([16, 24, 40]) << 8) if a < b else 0
            elif k < .9: L.t_props(a >> 16, min(b >> 16, (a >> 16) + 3), 1, R.randrange(4))
            else: L.t_undo(R.randrange(2))
            if R.random() < .7: L.t_sync(); L.t_some(R.randrange(1, 40)); L.t_id(a >> 16 if a >> 16 < L.t_count() else 0, 0)
        L.t_sync(); n += 1; e = L.t_same()
        if e: sys.exit(f'BAD {seed} after {n}: {["", "lines", "line", "height", "number of pages", "pages"][e]}')
print(f'keep, seed {seed}: {docs} documents, {n} times the same')
