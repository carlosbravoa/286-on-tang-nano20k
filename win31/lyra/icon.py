#!/usr/bin/env python3
"""icon.py - draws lyra.ico (32x32, 16 colours).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import math, os, struct
P = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
px = [[None]*32 for _ in range(32)]
def dot(x, y, r, c, edge=0):
    for j in range(32):
        for i in range(32):
            if math.hypot(i - x, j - y) <= r and (not edge or px[j][i] is None): px[j][i] = c
arms = []                                       # the two arms of a lyre, that open upwards
for k in range(120):
    t = k / 119; y = 26 - 22 * t; w = 3 + 8.6 * math.sin(math.pi * min(1, t * 1.15) * .62) + (2.2 * (t - .8) * 5 if t > .8 else 0); arms.append((15.5 - w, y)); arms.append((15.5 + w, y))
for x, y in arms: dot(x, y, 2.6, 0)
for x, y in arms: dot(x, y, 1.6, 11)
for x, y in arms: dot(x - .6, y - .3, .7, 15)
for x in range(4, 28):
    for y, c in ((6, 0), (7, 11), (8, 3), (9, 0)): px[y][x] = c
for i, x in enumerate((11, 14, 17, 20)):
    for y in range(9, 25): px[y][x] = (14, 10, 13, 9)[i]
for x in range(7, 25):
    for y in range(24, 30):
        r = math.hypot((x - 15.5) / 8.6, (y - 26.5) / 3)
        if r <= 1: px[y][x] = 0 if r > .8 else 11 if y < 27 else 3
xor = b''; mask = b''
for y in range(31, -1, -1):
    v = [c or 0 for c in px[y]]; xor += bytes(v[i] << 4 | v[i + 1] for i in range(0, 32, 2))
    mask += int(''.join('1' if c is None else '0' for c in px[y]), 2).to_bytes(4, 'big')
img = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, len(xor) + len(mask), 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in P) + xor + mask
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lyra.ico'), 'wb').write(struct.pack('<HHHBBBBHHII', 0, 1, 1, 32, 32, 16, 0, 1, 4, len(img), 22) + img)
