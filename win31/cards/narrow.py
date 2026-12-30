#!/usr/bin/env python3
"""narrow.py SOL.EXE > narrow.h - which 11 of the 71 columns of each card to leave out, so that ten fit side by side.
Looks for those whose neighbours change least, the same from the left as from the right; the letter in the corner stays whole.  Needs Pillow.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import io, struct, sys
from PIL import Image
def pictures(path):                     # the bitmaps in a program for Windows 3
    b = open(path, 'rb').read(); ne = struct.unpack_from('<I', b, 60)[0]; q = ne + struct.unpack_from('<H', b, ne + 36)[0]; sh = struct.unpack_from('<H', b, q)[0]; q += 2; out = {}
    while (t := struct.unpack_from('<HH', b, q))[0]:
        q += 8
        for _ in range(t[1]):
            o, l, f, d = struct.unpack_from('<HHHH', b, q); q += 12
            if t[0] == 0x8002: out[d & 0x7FFF] = b[o << sh:(o + l) << sh]
    return out
def image(b):
    if b[0] == 12: head = 12 + (3 << struct.unpack_from('<H', b, 10)[0])
    else: head = 40 + 4 * (struct.unpack_from('<I', b, 32)[0] or 1 << struct.unpack_from('<H', b, 14)[0])
    return Image.open(io.BytesIO(b'BM' + struct.pack('<IHHI', 14 + len(b), 0, 0, 14 + head) + b)).convert('RGB')
def narrow(im, letter, K=5):
    px = im.load(); col = [[px[x, y] for y in range(96)] for x in range(71)]
    def diff(a, b): return sum(abs(p - q) for u, v in zip(col[a], col[b]) for p, q in zip(u, v))
    def join(a, b):                     # a and b become neighbours
        if b == a + 1: return 0
        hurt = sum(any(col[x][y] != (255, 255, 255) for y in range(3, 28)) for x in range(a + 1, b) if x < 13) if letter else 0
        return min(diff(a + 1, b), diff(a, b - 1)) + (b - a - 2) * 4000 + 60000 * hurt
    f = {(1, 0): (0, None)}
    for x in range(2, 35):
        for k in range(K + 1):
            c = [(f[x - 1 - g, k - g][0] + join(x - 1 - g, x), (x - 1 - g, k - g)) for g in range(4) if (x - 1 - g, k - g) in f]
            if c: f[x, k] = min(c)
    at = (34, K); keep = set()
    while at: keep.add(at[0]); at = f[at][1]
    return sorted(set(range(2, 35)) - keep)
if __name__ == '__main__':
    p = pictures(sys.argv[1]); print('/* narrow.h - made by narrow.py: columns to leave out of each card, and as many from the right, and the one in the middle */\nstatic const u8 out[65][5] = {')
    for i in range(1, 66): print('    { ' + ', '.join(map(str, narrow(image(p[i]), i < 53) if i != 53 else [2, 3, 4, 5, 6])) + ' },' + (' ' * 4 + '/* %d */' % i if i % 13 == 1 else ''))
    print('};')
