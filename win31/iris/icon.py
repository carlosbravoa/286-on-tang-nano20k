#!/usr/bin/env python3
"""icon.py - draws iris.ico (32x32, 16 colours).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import math, os, struct
P = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
blades = [9, 11, 10, 14, 12, 13]                # six blades around the opening
px = [[None]*32 for _ in range(32)]
for y in range(32):
    for x in range(32):
        dx, dy = x - 15.5, y - 15.5; r = math.hypot(dx, dy)
        if r > 15.6: continue
        if r > 14.3: px[y][x] = 0; continue
        k = max(range(6), key=lambda i: dx*math.cos(i*math.pi/3) + dy*math.sin(i*math.pi/3)); a = k*math.pi/3
        inner = dx*math.cos(a) + dy*math.sin(a)
        if inner < 5.2: px[y][x] = 15 if inner < 4.2 else 0; continue
        turn = (math.atan2(dy, dx) - (r - 5)*0.045) % (2*math.pi); b = int(turn/(math.pi/3)) % 6
        edge = (turn % (math.pi/3))*r
        px[y][x] = 0 if edge < 1.0 else blades[b]
xor = b''; mask = b''
for y in range(31, -1, -1):
    v = [c or 0 for c in px[y]]; xor += bytes(v[i] << 4 | v[i + 1] for i in range(0, 32, 2))
    mask += int(''.join('1' if c is None else '0' for c in px[y]), 2).to_bytes(4, 'big')
img = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, len(xor) + len(mask), 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in P) + xor + mask
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'iris.ico'), 'wb').write(struct.pack('<HHHBBBBHHII', 0, 1, 1, 32, 32, 16, 0, 1, 4, len(img), 22) + img)
