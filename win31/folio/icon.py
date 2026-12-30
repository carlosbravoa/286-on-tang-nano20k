#!/usr/bin/env python3
"""icon.py - draws folio.ico and buttons.bmp, 13 buttons of 16x16 in black and white.  Needs Pillow.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, struct
from PIL import Image, ImageDraw
here = os.path.dirname(os.path.abspath(__file__)); B = []
def but(f): im = Image.new('1', (16, 16), 1); f(ImageDraw.Draw(im)); B.append(im); return f
@but
def openf(d): d.line((1, 13, 1, 3, 5, 3, 6, 5, 12, 5, 12, 7), 0); d.polygon(((1, 13), (4, 8), (15, 8), (12, 13)), None, 0)
@but
def save(d): d.rectangle((1, 1, 14, 14), None, 0); d.rectangle((4, 1, 11, 6), None, 0); d.rectangle((8, 2, 9, 5), 0); d.rectangle((3, 9, 12, 14), None, 0); d.line((5, 11, 10, 11), 0); d.point((14, 1), 1)
def letters(f):
    def g(d):
        for y, r in enumerate(f.split()): [d.point((x, y + 2), 0) for x, c in enumerate(r) if c == '#']
    return g
but(letters('................ ...#######...... ....##..##..... ....##...##.... ....##...##.... ....##..##..... ....######...... ....##..##..... ....##...##.... ....##...##.... ....##..##..... ...#######......'))
but(letters('................ .......#####.... .........##..... .........#...... ........##...... ........##...... ........#....... .......##....... .......##....... .......#........ ......##........ ....#####.......'))
but(letters('................ ...####..####... ....##....#..... ....##....#..... ....##....#..... ....##....#..... ....##....#..... ....##....#..... .....#...##..... ......####...... ................ ................ ...##########...'))
def lines(*w):
    def g(d): [d.line((a, 2 + i * 2, b, 2 + i * 2), 0) for i, (a, b) in enumerate(w)]
    return g
but(lines((1, 14), (1, 9), (1, 14), (1, 8), (1, 13), (1, 7))); but(lines((1, 14), (4, 11), (1, 14), (4, 11), (2, 13), (5, 10))); but(lines((1, 14), (6, 14), (1, 14), (7, 14), (2, 14), (8, 14))); but(lines(*[(1, 14)] * 6))
@but
def bullets(d): [(d.rectangle((1, y, 3, y + 2), 0), d.line((6, y + 1, 14, y + 1), 0)) for y in (2, 7, 12)]
@but
def numbers(d):
    [d.line((6, y, 14, y), 0) for y in (3, 8, 13)]; d.line((2, 1, 2, 5), 0); d.point((1, 2), 0)
    d.line((1, 7, 2, 7), 0); d.point((3, 8), 0); d.point((2, 9), 0); d.line((1, 10, 3, 10), 0); d.line((1, 12, 3, 12), 0); d.point((3, 13), 0); d.point((2, 13), 0); d.line((1, 14, 3, 14), 0)
def dent(right):
    def g(d): [d.line((a, y, 14, y), 0) for a, y in ((1, 2), (7, 5), (7, 8), (7, 11), (1, 14))]; d.polygon(((1, 6), (1, 10), (4, 8)) if right else ((4, 6), (4, 10), (1, 8)), 0)
    return g
but(dent(0)); but(dent(1))
s = Image.new('1', (16 * len(B), 16), 1); [s.paste(b, (16 * i, 0)) for i, b in enumerate(B)]; w = s.width; row = (w + 31) // 32 * 4; a = b''
for y in range(15, -1, -1): a += bytes(sum(bool(s.getpixel((x + i, y))) << 7 - i for i in range(8)) for x in range(0, w, 8)).ljust(row, b'\0')
open(here + '/buttons.bmp', 'wb').write(b'BM' + struct.pack('<IHHI', 62 + len(a), 0, 0, 62) + struct.pack('<IiiHHIIiiII', 40, w, 16, 1, 1, 0, len(a), 0, 0, 2, 0) + b'\0\0\0\0\xff\xff\xff\0' + a)
P = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
im = Image.new('L', (32, 32), 16); d = ImageDraw.Draw(im)
d.polygon(((6, 3), (20, 3), (26, 9), (26, 30), (6, 30)), 7); d.polygon(((4, 1), (18, 1), (24, 7), (24, 28), (4, 28)), 15, 0); d.polygon(((18, 1), (18, 7), (24, 7)), 8, 0)
d.rectangle((7, 6, 14, 8), 4); [d.line((7, y, e, y), 7) for y, e in ((11, 21), (13, 20), (15, 21), (17, 17), (20, 21), (22, 19), (24, 14))]
d.line((29, 9, 17, 23), 0, 4); d.line((29, 9, 18, 22), 9, 2); d.polygon(((18, 19), (21, 22), (15, 25)), 11, 0); d.point((15, 25), 0); d.point((16, 24), 0)
a = m = b''
for y in range(31, -1, -1):
    r = [im.getpixel((x, y)) for x in range(32)]; a += bytes((0 if r[i] == 16 else r[i]) << 4 | (0 if r[i + 1] == 16 else r[i + 1]) for i in range(0, 32, 2)); m += bytes(sum((r[x + i] == 16) << 7 - i for i in range(8)) for x in range(0, 32, 8))
h = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, len(a) + len(m), 0, 0, 16, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in P); open(here + '/folio.ico', 'wb').write(struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', 32, 32, 16, 0, 1, 4, len(h) + len(a) + len(m), 22) + h + a + m)
