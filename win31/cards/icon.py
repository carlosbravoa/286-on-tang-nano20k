#!/usr/bin/env python3
"""icon.py - draws freecell.ico and spider.ico (32x32, 16 colours).  Needs Pillow.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, struct
from PIL import Image, ImageDraw
P = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
BLACK, DRED, GREEN, GREY, NAVY, RED, YELLOW, BLUE, WHITE = 0, 1, 2, 7, 4, 9, 11, 12, 15
here = os.path.dirname(os.path.abspath(__file__))
def save(name, im):
    o = b''.join(bytes((im.getpixel((x, y)) % 255) << 4 | im.getpixel((x + 1, y)) % 255 for x in range(0, 32, 2)) for y in range(31, -1, -1))
    m = b''.join(sum((im.getpixel((x, y)) == 255) << (31 - x) for x in range(32)).to_bytes(4, 'big') for y in range(31, -1, -1))
    q = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, len(o) + len(m), 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in P) + o + m
    open(os.path.join(here, name), 'wb').write(struct.pack('<HHHBBBBHHII', 0, 1, 1, 32, 32, 16, 0, 1, 4, len(q), 22) + q)
def sheet(d, x, y, w=17, h=23): d.rectangle((x + 1, y, x + w - 2, y + h - 1), BLACK); d.rectangle((x, y + 1, x + w - 1, y + h - 2), BLACK); d.rectangle((x + 1, y + 1, x + w - 2, y + h - 2), WHITE)
im = Image.new('L', (32, 32), 255); d = ImageDraw.Draw(im)              # four cards, a suit each
for x, y, s in ((0, 1, 'd'), (5, 3, 'c'), (10, 5, 'h'), (15, 7, 's')):
    sheet(d, x, y)
    c = RED if s in 'dh' else BLACK; cx, cy = x + 8, y + 11
    if s == 'd': d.polygon(((cx - 5, y + 4), (cx - 3, y + 1), (cx - 1, y + 4), (cx - 3, y + 7)), c)
    if s == 'c': d.rectangle((x + 2, y + 5, x + 3, y + 6), c)
d.polygon(((23, 11), (17, 19), (18, 22), (21, 22), (23, 20), (25, 22), (28, 22), (29, 19)), BLACK); d.polygon(((23, 20), (20, 26), (26, 26)), BLACK)
d.line((12, 8, 12, 12), RED); d.line((14, 8, 14, 12), RED); d.line((11, 9, 11, 11), RED); d.line((13, 9, 13, 14), RED)
save('freecell.ico', im)
im = Image.new('L', (32, 32), 255); d = ImageDraw.Draw(im)              # a spider on a card
sheet(d, 3, 1, 26, 30)
for s in (-1, 1):
    for a, b, c, e in ((5, -2, 10, -8), (6, 0, 11, -1), (6, 2, 11, 6), (5, 4, 9, 12)): X = 15.5; d.line([(X + s * 2, 16), (X + s * a, 16 + b), (X + s * c, 16 + e)], BLACK)
d.ellipse((11, 15, 20, 25), BLACK); d.ellipse((12, 10, 19, 16), BLACK); d.line((15, 2, 15, 10), GREY); d.point(((14, 12), (17, 12)), RED); d.polygon(((15, 18), (16, 18), (17, 20), (16, 22), (15, 22), (14, 20)), RED)
save('spider.ico', im)
