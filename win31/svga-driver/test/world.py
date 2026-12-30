# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""world.py - the original driver drawing in a small bitmap in memory (the reference), and the new one
drawing the same on the screen (or in a bitmap of several segments), moved down so that the picture
lies across the end of a segment"""
import numpy as np, struct, random
from win286 import *

class Bmp:
    """a bitmap in the memory of a CPU"""
    def __init__(b, c, w, h, bpp, seglines=None):
        b.c, b.w, b.h, b.bpp = c, w, h, bpp
        b.wb = (w * bpp + 15) // 16 * 2
        total = b.wb * h; b.type = 0
        if total <= 65536: b.sl = scan = h; n = 1; idx = fill = 0
        else:
            b.sl = scan = 65536 // b.wb; fill = 65536 - scan * b.wb; idx = 8; n = -(-h // scan)
        b.sel = c.newsel(n); b.tiles = []
        for i in range(n):
            z = min(b.sl, h - i * b.sl) * b.wb; a = c.place(z); c.setdesc(b.sel + 8 * i, a, z, False); b.tiles.append((a, z))
        b.n = n
        b.hdr = c.alloc(40)
        c.write(b.hdr, 0, struct.pack('<HHHHBBHHIIHHHHH', 0, w, h, b.wb, 1, bpp, 0, b.sel, b.wb * h, 0, idx, scan, fill, 0, 0))
        b.ptr = (b.hdr, 0)
    def put(b, a):
        if b.bpp == 1: a = np.packbits(a, axis=1)
        r = np.zeros((b.h, b.wb), np.uint8); r[:, :a.shape[1]] = a; d = r.tobytes(); o = 0
        for t, z in b.tiles: b.c.u.mem_write(t, d[o:o + z]); o += z
    def get(b):
        r = np.frombuffer(b''.join(bytes(b.c.u.mem_read(t, z)) for t, z in b.tiles), np.uint8).reshape(b.h, b.wb)
        return np.unpackbits(r, axis=1)[:, :b.w].copy() if b.bpp == 1 else r[:, :b.w].copy()

class Screen:
    w, h, bpp, wb = 640, 480, 8, 640
    def __init__(b, c, hdr): b.c, b.hdr, b.ptr = c, hdr, (hdr, 0)
    def put(b, a): b.c.screen_put(a.tobytes())
    def get(b): return np.frombuffer(b.c.screen_get(), np.uint8).reshape(480, 640).copy()

class Side:
    """one driver, loaded, with places for what is passed to it"""
    def __init__(s, path, board=True, enable=True):
        s.c = c = CPU(board); s.d = Driver(c, path); assert s.d.init() == 1, 'init'
        s.scratch = {}
        if not enable: a, o = s.d.addr('ScratchSel'); c.write(a, o, struct.pack('<H', c.newsel()))
        if enable:
            h = c.alloc(200); assert s.d('Enable', (h, 0), 0, None, None, None) & 0xFFFF, 'Enable'
            s.screen = Screen(c, h)
    def mem(s, name, data):
        """a far pointer to a copy of data, at the very end of a segment"""
        k = (name, len(data))
        if k not in s.scratch: s.scratch[k] = s.c.alloc(len(data))
        s.c.write(s.scratch[k], 0, data); return s.scratch[k], 0
    def rd(s, p, n): return s.c.read(p[0], p[1], n)
    def mutable(s, name, data): return s.mem(name, data)

def color(i): return struct.pack('<BBBB', i & 255, {0: 2, 255: 3}.get(i & 255, (i >> 7 & 1)), 0, 255)   # index, flags: 1 = mono white
def drawmode(rop2=13, bk=2, bkc=255, tc=0, tbe=0, be=0, err=0, rem=0, cnt=0, ce=0):
    return struct.pack('<HH', rop2 - 1 if False else rop2, bk) + color(bkc) + color(tc) + struct.pack('<6h', tbe, be, err, rem, cnt, ce) + bytes(8)
def brush(pat, mono, style=3, accel=0, mask=bytes(8)):
    return bytes(pat) + bytes(mono) + struct.pack('<HB', style, accel) + mask
def rect(l, t, r, b): return struct.pack('<4h', l, t, r, b)

class Font:
    """a raster font of version 2.0 with random glyphs"""
    def __init__(f, rng, h, wmin, wmax, first=32, last=126):
        n = last - first + 1
        if wmin == wmax: f.wid = [wmin] * (n + 1)
        else: f.wid = [rng.randint(wmin, wmax) for _ in range(n)] + [8]
        f.h, f.first, f.last, f.fixed = h, first, last, wmin == wmax; f.default, f.brk = ord('?') - first, 0
        bits = b''; f.g = []; tab = b''; base = 118 + 4 * (n + 1)
        nr = np.random.default_rng(rng.randrange(1 << 30))
        for w in f.wid:
            g = nr.integers(0, 2, (h, w), np.uint8)
            if w is f.wid[-1]: g[:] = 0
            f.g.append(g); tab += struct.pack('<HH', w, base + len(bits)); bits += np.packbits(g, axis=1).T.tobytes()
        f.g[-1][:] = 0; k = (f.wid[-1] + 7) // 8 * h; bits = bits[:-k] + bytes(k)
        hd = bytearray(118); struct.pack_into('<H', hd, 0, 0x200)
        struct.pack_into('<HHHHHHH3BHBHHBHHBBBBH', hd, 66, 0, 10, 96, 96, h - 2, 0, 0, 0, 0, 0, 400, 0,
                         wmin if f.fixed else 0, h, 0 if f.fixed else 1, wmin, max(f.wid), first, last, f.default, f.brk, 0)
        struct.pack_into('<IIII', hd, 101, 0, 0, 0, base)
        f.data = bytes(hd) + tab + bits; f.base = base; f.seg = {}
    def on(f, side):
        if id(side) not in f.seg:
            s = side.c.alloc(len(f.data), f.data); side.c.write(s, 109, struct.pack('<HH', f.base, s)); f.seg[id(side)] = s
        return f.seg[id(side)], 66
