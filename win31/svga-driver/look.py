#!/usr/bin/env python3
"""look.py DIR - draws the second set of pictures of the driver, the one for "look=vela", and look.rc that names them.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

Drawn here from nothing, of the same sizes as those of Windows, which decide the size of title bars and scroll bars.
The number of a picture is that of Windows plus 4000 (the driver's own two sets have plus 0 and plus 2000)."""
import struct, sys, os
BLACK, NAVY, GREY, FACE, RED, YELLOW, BLUE, WHITE = 0, 4, 7, 8, 9, 11, 12, 15
PAL = [(0,0,0),(128,0,0),(0,128,0),(128,128,0),(0,0,128),(128,0,128),(0,128,128),(128,128,128),(192,192,192),(255,0,0),(0,255,0),(255,255,0),(0,0,255),(255,0,255),(0,255,255),(255,255,255)]

class Pic:
    def __init__(s, w, h, c): s.w, s.h, s.p = w, h, [[c] * w for _ in range(h)]
    def box(s, x, y, w, h, c):
        for j in range(y, y + h):
            for i in range(x, x + w):
                if 0 <= i < s.w and 0 <= j < s.h: s.p[j][i] = c
    def frame(s, x, y, w, h, c): s.box(x, y, w, 1, c); s.box(x, y + h - 1, w, 1, c); s.box(x, y, 1, h, c); s.box(x + w - 1, y, 1, h, c)
    def art(s, x, y, rows, c):                  # '#' is a point of color c; a dict says the color of each letter
        for j, r in enumerate(rows.split()):
            for i, k in enumerate(r):
                if k != '.': s.box(x + i, y + j, 1, 1, c[k] if isinstance(c, dict) else c)
    def bits(s, depth):                         # rows from the bottom up, each a multiple of 4 bytes
        o = b''
        for r in reversed(s.p):
            v = 0
            for c in r: v = v << depth | c
            n = (len(r) * depth + 31) // 32 * 32; o += (v << n - len(r) * depth).to_bytes(n // 8, 'big')
        return o
    def bmp(s, depth):
        pal = b''.join(bytes((b, g, r, 0)) for r, g, b in (PAL if depth == 4 else [(0,0,0),(255,255,255)])); d = s.bits(depth); off = 54 + len(pal)
        return struct.pack('<2sIHHI', b'BM', off + len(d), 0, 0, off) + struct.pack('<IiiHHIIiiII', 40, s.w, s.h, 1, depth, 0, len(d), 0, 0, 0, 0) + pal + d

def raised(p, x, y, w, h, down=0):              # a thin edge of light and shadow
    p.box(x, y, w, h, FACE)
    if down: p.box(x, y, w, 1, GREY); p.box(x, y, 1, h, GREY)
    else: p.box(x, y, w - 1, 1, WHITE); p.box(x, y, 1, h - 1, WHITE); p.box(x + w - 1, y, 1, h, GREY); p.box(x, y + h - 1, w, 1, GREY)

UP = '...#... ..###.. .#####. #######'
def turn(a, how):
    r = a.split()
    if how == 'DN': r = r[::-1]
    if how in ('LF', 'RG'): r = [''.join(x) for x in zip(*r)]
    if how == 'RG': r = [x[::-1] for x in r]
    return ' '.join(r)

MIN = '######## ########'
MAX = '########## ########## #........# #........# #........# #........# #........# #........# ##########'
RES = '..######## ..######## ..#......# ########.# ########.# #......#.# #......### #......#.. ########..'
WINDOW = 'kkkkkkkkkkkk kbbbbbbbbwbk kkkkkkkkkkkk kwwwwwwwwwwk kwggggggwwwk kwwwwwwwwwwk kwgggggggwwk kwwwwwwwwwwk kwggggwwwwwk kwwwwwwwwwwk kkkkkkkkkkkk'
PAGE = 'kkkkkkk.. kwwwwwkk. kwggwwkkk kwwwwwwwk kwgggggwk kwwwwwwwk kwgggggwk kwwwwwwwk kwggggwwk kwwwwwwwk kkkkkkkkk'
INK = dict(k=BLACK, w=WHITE, b=NAVY, g=GREY)

def arrow(way, state):
    p = Pic(17, 17, BLACK); raised(p, 1, 1, 15, 15, state == 'D'); a = turn(UP, way); r = a.split(); x, y = (17 - len(r[0])) // 2, (17 - len(r)) // 2
    if state == 'D': x += 1; y += 1
    if state == 'I': p.art(x + 1, y + 1, a, WHITE)
    p.art(x, y, a, GREY if state == 'I' else BLACK); return p.bmp(4)
def caption(a, x, y, down):
    p = Pic(19, 18, BLACK); raised(p, 1, 0, 18, 18, down); p.art(x + down, y + down, a, BLACK); return p.bmp(4)
def sysmenu():                                  # the box at the left of a title: of a window, and of a window inside another
    p = Pic(36, 18, FACE); p.art(3, 4, WINDOW, INK); p.art(22, 4, PAGE, INK); return p.bmp(4)

TICK = '......# .....## #...### ##.###. #####.. .###... ..#....'
def checks():                                   # plain, marked, pressed, pressed and marked; a box, a circle, a box in between
    p = Pic(56, 39, 1)
    for i in range(4):
        x, down, on = i * 14, i > 1, i & 1
        p.frame(x, 0, 13, 13, 0); down and p.frame(x + 1, 1, 11, 11, 0)
        if on: p.art(x + 3, 3, TICK, 0)
        for b in range(13):
            for a in range(13):
                d = (a - 6) ** 2 + (b - 6) ** 2
                if (20 if down else 29) < d <= 40 or on and d <= 6: p.box(x + a, 13 + b, 1, 1, 0)
        if on:
            p.frame(x, 26, 13, 13, 0); down and p.frame(x + 1, 27, 11, 11, 0)
            for b in range(2, 11):
                for a in range(2, 11):
                    if (a + b) & 1: p.box(x + a, 26 + b, 1, 1, 0)
    return p.bmp(1)
def mono(w, h, x, y, a): p = Pic(w, h, 1); p.art(x, y, a, 0); return p.bmp(1)

# ---- the icons of messages: drawn 8 times larger, each point then takes the color that covers most of it
def icon(f):
    N = 8; pts = [[None] * 32 for _ in range(32)]
    for y in range(32):
        for x in range(32):
            n = {}
            for j in range(N):
                for i in range(N): c = f(x + (i + .5) / N, y + (j + .5) / N); n[c] = n.get(c, 0) + 1
            pts[y][x] = max(n, key=n.get)
    p = Pic(32, 32, 0); m = Pic(32, 32, 0)
    for y in range(32):
        for x in range(32):
            c = pts[y][x]; p.p[y][x] = 0 if c is None else c; m.p[y][x] = int(c is None)
    d = struct.pack('<IiiHHIIiiII', 40, 32, 64, 1, 4, 0, 640, 0, 0, 0, 0) + b''.join(bytes((b, g, r, 0)) for r, g, b in PAL) + p.bits(4) + m.bits(1)
    return struct.pack('<HHHBBBBHHII', 0, 1, 1, 32, 32, 16, 0, 0, 0, len(d), 22) + d
def seg(x, y, ax, ay, bx, by):                  # how far a point is from a line
    t = max(0, min(1, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2 or 1))); return ((x - ax - t * (bx - ax)) ** 2 + (y - ay - t * (by - ay)) ** 2) ** .5
def shadowed(shape):                            # a grey shadow two points away
    return lambda x, y: shape(x, y) if shape(x, y) is not None else GREY if shape(x - 2, y - 2) is not None else None
def stop(x, y):
    d = seg(x, y, 14.5, 14.5, 14.5, 14.5)
    if d > 14.3: return None
    if min(seg(x, y, 9.5, 9.5, 19.5, 19.5), seg(x, y, 19.5, 9.5, 9.5, 19.5)) < 2: return WHITE
    return BLACK if d > 13.2 else RED
def warn(x, y):
    d = min(seg(x, y, 14.5, 4 + k * 1.2, 14.5 - k * .62, 4 + k * 1.2) if x < 14.5 else seg(x, y, 14.5, 4 + k * 1.2, 14.5 + k * .62, 4 + k * 1.2) for k in range(18))
    if d > 2.6: return None
    if d > 1.6: return BLACK
    return BLACK if seg(x, y, 14.5, 10.5, 14.5, 17) < 1.6 or seg(x, y, 14.5, 21.8, 14.5, 21.8) < 1.7 else YELLOW
def bubble(mark):
    def f(x, y):
        def inside(g): return ((x - 14.5) / (14.3 - g)) ** 2 + ((y - 12.5) / (12.3 - g)) ** 2 <= 1 or (18 < y < 29 - 2.2 * g and 13 + g * .6 < x < 22 - g * 1.2 - (y - 20) * .75)
        if not inside(0): return None
        return BLACK if not inside(1) else NAVY if mark(x, y) else WHITE
    return shadowed(f)
def i_mark(x, y): return seg(x, y, 14.5, 6.3, 14.5, 6.3) < 1.8 or seg(x, y, 14.5, 11.3, 14.5, 17.5) < 1.5 or seg(x, y, 12.6, 11, 14.5, 11) < .9 or seg(x, y, 12.2, 18.2, 16.8, 18.2) < .9
def q_mark(x, y):
    d = seg(x, y, 14.5, 9, 14.5, 9)
    return 2.4 < d < 5 and not (x < 14.5 and y > 9.6) or seg(x, y, 14.5, 12.8, 14.5, 14.6) < 1.35 or seg(x, y, 14.5, 18.8, 14.5, 18.8) < 1.7

def pictures():
    n = {}
    for i, w in enumerate(('UP', 'DN', 'RG', 'LF')): n[32753 - i] = arrow(w, 'N'); n[32743 - i] = arrow(w, 'D'); n[32737 - i] = arrow(w, 'I')
    for a, b, art, x, y in (32749, 32746, MIN, 5, 12), (32748, 32745, MAX, 5, 4), (32747, 32744, RES, 5, 4): n[a] = caption(art, x, y, 0); n[b] = caption(art, x, y, 1)
    n[32754] = sysmenu(); n[32759] = checks(); n[32738] = mono(7, 9, 0, 3, turn(UP, 'DN')); n[32739] = mono(7, 11, 1, 2, turn(UP, 'RG'))
    return n, {32513: icon(shadowed(stop)), 32514: icon(bubble(q_mark)), 32515: icon(shadowed(warn)), 32516: icon(bubble(i_mark))}

if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True); bmps, icons = pictures(); rc = []
    for kind, e, l in ('bitmap', 'bmp', bmps), ('icon', 'ico', icons):
        for k, b in sorted(l.items()):
            open(f'{d}/{k}.{e.upper()}', 'wb').write(b); rc.append(f'{k + 4000} {kind} "../{os.path.basename(d).lower()}/{k}.{e}"')
    open(d + '/LOOK.RC', 'w', newline='').write('\r\n'.join(rc) + '\r\n')
