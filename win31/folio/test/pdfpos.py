#!/usr/bin/env python3
"""pdfpos.py - where every letter of a PDF of Folio stands, worked out from its commands and widths.  pdfpos.py OLD.so NEW.so FONTS DIR SEED N: the two libraries
write the same documents; the letters must be the same, in the same places.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, random, re, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc

def letters(f):
    b = open(f, 'rb').read(); wid = {}; out = []
    for m in re.finditer(rb'/Widths\[([\d ]+)\]', b): wid[len(wid)] = [int(x) for x in m.group(1).split()]
    for page, m in enumerate(re.finditer(rb'/FlateDecode/Length (\d+)>>stream\n', b)):
        font = size = tw = 0; stack = []; x = y = lx = ly = 0
        for t in re.finditer(rb'\((?:\\.|[^\\)])*\)|/F\d+|[^\s()]+', zlib.decompress(b[m.end():m.end() + int(m.group(1))])):
            t = t.group()
            if t == b'BT': x = y = lx = ly = 0; stack = []
            elif t == b'Td': lx += float(stack[-2]); ly += float(stack[-1]); x, y = lx, ly; stack = []
            elif t == b'Tf': font = int(stack[-2][2:]); size = float(stack[-1]); stack = []
            elif t == b'Tw': tw = float(stack[-1]); stack = []
            elif t == b'Tj':
                for c in re.findall(rb'\\[0-7]{3}|\\.|.', stack[-1][1:-1], re.S):
                    c = int(c[1:], 8) if len(c) == 4 else c[-1]; out.append((page, font, size, c, x, y)); x += wid[font][c - 32] * size / 1000 + (tw if c == 32 else 0)
                stack = []
            elif t in (b'rg', b're', b'f', b'cm', b'ET'): stack = []
            else: stack.append(t)
    return out

if __name__ == '__main__':
    A, B = Doc(sys.argv[1], sys.argv[3]), Doc(sys.argv[2], sys.argv[3]); T, seed, N = sys.argv[4], int(sys.argv[5]), int(sys.argv[6]); os.makedirs(T, exist_ok=True); R = random.Random(seed); n = bad = 0; far = 0
    for i in range(N):
        f = sys.argv[7 + i] if len(sys.argv) > 7 + i else f'{T}/{seed}.rtf'
        if f.startswith(T): A.random(R, R.randrange(5, 120)); A.save(f, 'rtf')
        for D, k in ((A, 'a'), (B, 'b')): D.L.t_fresh(); assert not D.load(f); D.save(f'{T}/{seed}{k}.pdf', 'pdf')
        a, b = letters(f'{T}/{seed}a.pdf'), letters(f'{T}/{seed}b.pdf'); n += len(a)
        if [p[:4] for p in a] != [p[:4] for p in b]: bad += 1; print('BAD letters', seed, i, len(a), len(b)); continue
        for p, q in zip(a, b):
            d = max(abs(p[4] - q[4]), abs(p[5] - q[5])) / 20
            if d > far: far = d; w = (i, p, q)
    print(f'pdfpos, seed {seed}: {N} documents, {n} letters, the furthest {far:.2f} points away, {bad} wrong', w if far > .3 else '')
