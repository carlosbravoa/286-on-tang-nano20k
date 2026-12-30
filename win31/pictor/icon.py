#!/usr/bin/env python3
"""icon.py - draws pictor.ico and tools.bmp, the buttons (24 of 20x20, 16 colours).  Needs Pillow.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import math, os, struct
from PIL import Image, ImageDraw
P = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]
BLACK, DRED, DGREEN, OLIVE, NAVY, PURPLE, TEAL, GREY, LIGHT, RED, GREEN, YELLOW, BLUE, PINK, CYAN, WHITE = range(16)
here = os.path.dirname(os.path.abspath(__file__)); icons = []
def icon(f): im = Image.new('L', (20, 20), LIGHT); f(ImageDraw.Draw(im)); icons.append(im); return f
def handle(d, tip, a=YELLOW, b=OLIVE):          # a stick from the upper right
    d.line((8, 11, 16, 3), a, 3); d.line((9, 13, 17, 5), b); d.polygon(((6, 11), (9, 14), (3, 17)), tip, BLACK)
@icon
def brush(d): d.line((9, 10, 16, 3), DRED, 3); d.line((10, 11, 17, 4), BLACK); d.polygon(((7, 9), (11, 13), (8, 15), (2, 17), (5, 12)), BLUE, BLACK)
@icon
def pencil(d): handle(d, WHITE); d.point(((3, 17), (4, 16), (3, 16), (4, 17)), BLACK); d.line((15, 2, 18, 5), RED)
@icon
def air(d): d.rectangle((9, 8, 15, 17), CYAN, BLACK); d.rectangle((10, 5, 14, 7), GREY, BLACK); [d.point((x, y), BLUE) for x, y in ((7, 6), (5, 5), (5, 7), (3, 4), (3, 6), (3, 8), (1, 3), (1, 5), (1, 7), (1, 9))]
@icon
def eraser(d): d.polygon(((3, 13), (11, 5), (17, 5), (9, 13)), PINK, BLACK); d.polygon(((3, 13), (9, 13), (9, 17), (3, 17)), WHITE, BLACK); d.polygon(((9, 13), (17, 5), (17, 9), (9, 17)), PURPLE, BLACK)
@icon
def fill(d): d.polygon(((4, 9), (10, 3), (16, 9), (10, 15)), WHITE, BLACK); d.line((10, 1, 10, 8), BLACK); d.polygon(((5, 9), (15, 9), (10, 14)), BLUE); d.polygon(((3, 9), (5, 9), (3, 15), (1, 15)), BLUE)
@icon
def gradient(d):
    d.rectangle((2, 4, 17, 15), WHITE, BLACK)
    for x in range(3, 17):
        for y in range(5, 15):
            if (((x * 5 + y * 3) % 8) + .5) / 8 < 1 - (x - 3) / 13: d.point((x, y), BLUE)
@icon
def line(d): d.line((3, 16, 16, 3), BLACK, 2)
@icon
def rect(d): d.rectangle((3, 5, 16, 14), LIGHT, BLACK); d.rectangle((4, 6, 15, 13), LIGHT, BLUE)
@icon
def ellipse(d): d.ellipse((2, 4, 17, 15), LIGHT, BLACK); d.ellipse((3, 5, 16, 14), LIGHT, BLUE)
@icon
def text(d): d.rectangle((4, 3, 15, 5), BLACK); d.rectangle((9, 3, 10, 16), BLACK); d.rectangle((7, 15, 12, 16), BLACK); d.line((4, 3, 4, 7), BLACK); d.line((15, 3, 15, 7), BLACK)
@icon
def pick(d): d.line((4, 15, 11, 8), BLACK, 3); d.line((4, 15, 10, 9), CYAN); d.rectangle((12, 3, 16, 7), DRED, BLACK); d.line((9, 6, 13, 10), BLACK, 2); d.point((2, 17), BLACK)
def dots(d, p): [d.point(q, BLACK if i % 4 < 2 else WHITE) for i, q in enumerate(p)]
@icon
def selr(d): dots(d, [(x, 4) for x in range(3, 17)] + [(16, y) for y in range(5, 15)] + [(x, 15) for x in range(16, 2, -1)] + [(3, y) for y in range(14, 4, -1)])
@icon
def sele(d):
    q = []; [q.append(p) for p in ((round(9.5 + 7 * math.cos(a / 60)), round(9.5 + 5.5 * math.sin(a / 60))) for a in range(377)) if p not in q]; dots(d, q)
@icon
def lasso(d): d.ellipse((3, 3, 17, 11), None, BLACK); d.line((5, 10, 4, 13), BLACK); d.ellipse((3, 12, 6, 15), None, BLACK); d.line((4, 15, 6, 18), BLACK)
@icon
def wand(d): d.line((3, 17, 11, 9), BLACK, 2); [d.line(l, c) for l, c in (((14, 2, 14, 4), YELLOW), ((14, 8, 14, 10), YELLOW), ((10, 6, 12, 6), YELLOW), ((16, 6, 18, 6), YELLOW), ((11, 3, 12, 4), RED), ((16, 8, 17, 9), RED), ((17, 3, 16, 4), RED))]; d.point((14, 6), WHITE)
@icon
def move(d):
    d.line((9, 2, 9, 17), BLACK, 2); d.line((2, 9, 17, 9), BLACK, 2)
    for p in (((9, 1), (6, 4), (13, 4)), ((9, 18), (6, 15), (13, 15)), ((1, 9), (4, 6), (4, 13)), ((18, 9), (15, 6), (15, 13))): d.polygon(p, BLACK)
@icon
def hand(d): d.polygon(((6, 17), (2, 11), (3, 9), (6, 12), (6, 4), (8, 4), (8, 2), (10, 2), (10, 3), (12, 3), (12, 5), (14, 5), (14, 13), (12, 17)), WHITE, BLACK); d.line((8, 5, 8, 9), BLACK); d.line((10, 4, 10, 9), BLACK); d.line((12, 5, 12, 9), BLACK)
@icon
def zoom(d): d.ellipse((2, 2, 12, 12), CYAN, BLACK); d.line((11, 11, 17, 17), BLACK, 3); d.line((5, 7, 9, 7), BLACK); d.line((7, 5, 7, 9), BLACK)
@icon
def new(d): d.polygon(((4, 3), (12, 3), (16, 7), (16, 17), (4, 17)), WHITE, BLACK); d.line((10, 7, 10, 13), BLACK, 2); d.line((7, 10, 13, 10), BLACK, 2)
@icon
def twice(d): d.rectangle((3, 3, 12, 13), WHITE, BLACK); d.rectangle((7, 7, 16, 17), YELLOW, BLACK)
@icon
def gone(d): d.line((5, 5, 14, 14), RED, 3); d.line((5, 14, 14, 5), RED, 3)
@icon
def up(d): d.polygon(((9, 3), (3, 10), (16, 10)), DGREEN, BLACK); d.rectangle((7, 10, 12, 16), DGREEN, BLACK); d.line((8, 10, 11, 10), DGREEN)
@icon
def down(d): d.polygon(((9, 16), (3, 9), (16, 9)), DGREEN, BLACK); d.rectangle((7, 3, 12, 9), DGREEN, BLACK); d.line((8, 9, 11, 9), DGREEN)
@icon
def merge(d): d.rectangle((3, 3, 16, 7), YELLOW, BLACK); d.line((9, 8, 9, 12), BLACK, 2); d.polygon(((6, 11), (13, 11), (9, 14)), BLACK); d.rectangle((3, 15, 16, 17), BLUE, BLACK)
def dib(im, double):
    w, h = im.size; o = b''
    for y in range(h - 1, -1, -1): r = [im.getpixel((x, y)) for x in range(w)]; r += [0] * (-w % 8); o += bytes(r[i] << 4 | r[i + 1] for i in range(0, len(r), 2))
    return struct.pack('<IiiHHIIiiII', 40, w, h * (2 if double else 1), 1, 4, 0, len(o), 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in P), o
s = Image.new('L', (20 * len(icons), 20)); [s.paste(im, (20 * i, 0)) for i, im in enumerate(icons)]
if __name__ == '__main__':
    a, o = dib(s, 0); open(os.path.join(here, 'tools.bmp'), 'wb').write(b'BM' + struct.pack('<IHHI', 14 + len(a) + len(o), 0, 0, 14 + len(a)) + a + o)
    im = Image.new('L', (32, 32), 255); d = ImageDraw.Draw(im)          # a palette with a brush; 255 is outside
    d.ellipse((1, 6, 29, 30), OLIVE, BLACK); d.ellipse((2, 6, 28, 28), YELLOW, BLACK); d.ellipse((16, 20, 22, 25), 255, BLACK)
    for x, y, c in ((5, 14, RED), (9, 9, BLUE), (16, 7, GREEN), (7, 20, PURPLE), (12, 24, WHITE)): d.ellipse((x, y, x + 4, y + 4), c, BLACK)
    d.line((18, 15, 29, 3), DRED, 3); d.line((20, 16, 31, 4), BLACK); d.polygon(((13, 21), (16, 14), (20, 17)), CYAN, BLACK)
    x = im.point(lambda v: 0 if v == 255 else v); a, o = dib(x, 1); m = b''.join(sum((im.getpixel((x, y)) == 255) << (31 - x) for x in range(32)).to_bytes(4, 'big') for y in range(31, -1, -1)); q = a + o + m
    open(os.path.join(here, 'pictor.ico'), 'wb').write(struct.pack('<HHHBBBBHHII', 0, 1, 1, 32, 32, 16, 0, 1, 4, len(q), 22) + q)
