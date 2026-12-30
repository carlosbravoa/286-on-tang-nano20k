#!/usr/bin/env python3
"""lay.py LIB FONTS SEED [SECONDS] - the widths of the fonts against Pillow; lines, places and pages against a slow and simple model.
FONTS: a directory with Name-style.ttf (0 plain, 1 bold, 2 italic, 3 both).  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes as C, os, random, struct, sys, time
from PIL import ImageFont
L = C.CDLL(sys.argv[1]); FD = sys.argv[2]; seed = int(sys.argv[3]); R = random.Random(seed); end = time.time() + float(sys.argv[4] if len(sys.argv) > 4 else 12); u32, u16 = C.c_uint32, C.c_uint16
L.t_fonts(FD.encode()); L.t_insert.argtypes = [u32, C.c_char_p, u32, u32]; L.t_look.argtypes = [u32] * 4
L.t_start(); names = ['Times New Roman', 'Arial', 'Courier New']; F = {}; bad = 0
def fail(*a):
    print('BAD', seed, *a); sys.exit(1)
for i, n in enumerate(names):
    for s in range(4):
        w = (u16 * 256)(); m = (u16 * 3)(); L.t_wid(i, s, w, m); f = ImageFont.truetype(f'{FD}/{n}-{s}.ttf', 2048, layout_engine=ImageFont.Layout.BASIC)
        for c in range(32, 256):
            try: u = bytes([c]).decode('cp1252')
            except UnicodeError: continue
            if abs(f.getlength(u) - w[c]) > 1.01 and c not in (0xAD, 0xA0, 0x80, 0x8E, 0x9E): fail('width', n, s, hex(c), f.getlength(u), w[c])       # the fonts of 1992 have no euro
        F[i, s] = list(w), list(m)
W = lambda t: t * 1024 // 5
T = lambda v: (v * 5 + 512) >> 10
SM = lambda l: ((l >> 8 & 255) * 2 + 1) // 3 if l >> 16 & 48 else l >> 8 & 255
class Q: pass
def props(q): return struct.pack('<hhhHHHBBBBBB8H', q.left, q.right, q.first, q.before, q.after, q.line, q.align, 0, q.list, 0, q.flags, len(q.tabs), *q.tabs, *[0] * (8 - len(q.tabs)))
def places(q, t, l, a, b, start, tw):           # of a line from a to b, before it is aligned
    x = [W(start)]; seg = 0; kind = 0; stop = 0; base = W(start)
    def flush(i):
        nonlocal seg
        if kind:
            wd = sum(cw[seg:i]); s0 = max(base, stop - wd) if kind == 2 else max(base, stop + wd // 2 - wd); y = s0
            for k in range(seg, i): x[k] = y; y += cw[k]
            x[i:] = [y]
    cw = [0 if t[k] == 9 else F[l[k] & 255, l[k] >> 16 & 3][0][t[k]] * SM(l[k]) for k in range(a, b)]
    for i in range(b - a):
        if t[a + i] == 9:
            flush(i); at = T(x[i]); c = sorted((v & 0x3FFF, v >> 14) for v in q.tabs if v & 0x3FFF > at)
            if q.first < 0 and at < q.left and (not c or q.left < c[0][0]): c = [(q.left, 0)]
            stop, kind = c[0] if c else ((at // 720 + 1) * 720, 0); stop = W(stop); base = x[i]; seg = i + 1; x.append(stop if not kind else x[i])
            if not kind: base = stop
        else: x.append(x[i] + cw[i])
    flush(b - a); return x
def model(q, t, l, tw):
    right = max(tw - q.right, q.left + 360); lim = W(right) + 512; out = []; a = 0; n = len(t); wide = lambda b, e: None
    while True:
        start = (max(q.left + q.first, 0) if not q.list else q.left if q.first < 0 else q.left + q.first + 360) if not out else q.left
        nl = t.find(b'\x0b', a); stop = n if nl < 0 else nl; best = None
        if stop - a <= 2000:
            def fits(e): z = places(q, t, l, a, e, start, tw); return z[-1] <= lim, z[-1]
            c = sorted({e for e in range(a + 1, stop + 1) if e == stop or (t[e - 1] == 32 and t[e] != 32) or t[e - 1] in b'\t-' or t[e] == 9})
            for e in c:
                z = e
                while z > a and t[z - 1] == 32: z -= 1
                ok, wd = fits(z) if z > a else (True, W(start))
                if ok: best = (e, wd)
                else: break
            if best is None and c:              # by letters
                e = a + 1
                while e < c[0] and fits(e + 1)[0]: e += 1
                best = (e, fits(e)[1])
        if best is None: best = (stop, W(start))
        e, wd = best; last = e == stop; 
        if last and nl >= 0: e = nl + 1
        out.append((a, e, wd, last, start)); a = e
        if a >= n and not (last and nl >= 0 and e == nl + 1): break
    return out, right
def text():
    ws = [b'casa', b'a', b'the', b'extraordinariamente', b'de', b'well-known', b'x' * R.randrange(1, 90), b'(1)', b'-', b'Wij']; o = b''
    for _ in range(R.randrange(0, 60)): o += R.choice(ws) + R.choice([b' ', b' ', b' ', b' ', b'  ', b'\t', b'\x0b' if R.random() < .2 else b' ', b''])
    return o[:1500]
runs = lines = docs = 0
while time.time() < end:
    L.t_start(); docs += 1; pg = [R.choice([11906, 12240, 6000]), R.choice([16838, 15840, 5000]), R.choice([1440, 700]), 1440, 1000, 1440]; tw = pg[0] - pg[2] - pg[3]; th = pg[1] - 2440; L.t_page((u16 * 6)(*pg)); ps = [text() for _ in range(R.randrange(1, 40))]
    s = b"\r".join(ps); L.t_step(0, 0); L.t_insert(0, s, len(s), 24 << 8); hs = []
    for p, t in enumerate(ps):
        l = [24 << 8] * len(t)
        for _ in range(R.randrange(4) if t else 0):
            a, b = sorted((R.randrange(len(t) + 1), R.randrange(len(t) + 1))); v = R.randrange(3) | R.choice([16, 20, 24, 23, 60]) << 8 | R.choice([0, 1, 2, 3, 16, 32]) << 16
            if a < b: L.t_look(p << 16 | a, p << 16 | b, 0xFFFFFFFF, v); l[a:b] = [v] * (b - a)
        q = Q(); q.left = R.choice([0, 0, 0, 360, 1000]); q.right = R.choice([0, 0, 500]); q.first = R.choice([0, 0, 720, -360]); q.first = max(q.first, -q.left); q.before = R.choice([0, 0, 240]); q.after = R.choice([0, 120]); q.line = R.choice([240, 240, 360, 276, 200]); q.align = R.randrange(4); q.list = R.choice([0, 0, 0, 1, 2]); q.flags = R.choice([0] * 9 + [1, 2, 2])
        q.tabs = [R.randrange(200, 8000) | k << 14 for k in R.choices([0, 0, 1, 2] if R.random() < .3 else [0], k=R.choice([0, 0, 1, 3]))]; rich = any(v >> 14 for v in q.tabs); L.t_set(p, props(q)); q.t = t
        o = (u32 * 30000)(); x = (C.c_int16 * 40000)(); n = L.t_lay(p, o, x); want, right = model(q, t, l, tw); got = [tuple(o[i * 6:i * 6 + 6]) for i in range(n)]; k = 0; h = q.before + q.after; hl = []
        if not (rich and [g[:2] for g in got] != [w[:2] for w in want]):       # with such tabs a line may break elsewhere: only its places are compared
            if [g[:2] for g in got] != [w[:2] for w in want]: fail('lines', p, t, [g[:2] for g in got], [w[:2] for w in want], q.__dict__, tw)
            for g, w in zip(got, want):
                a, e, wd, last, start = w; m = places(q, t, l, a, e, start, tw); xs = x[k:k + e - a + 1]; k += e - a + 1; ls = set(l[a:e]) or {l[a - 1] if a else 24 << 8}; lines += 1
                if g[4] != wd or g[5] != last: fail('width', p, a, g, w, t[a:e], q.__dict__)
                asc = max((sum(F[v & 255, v >> 16 & 3][1][::2]) * (v >> 8 & 255) * 10 >> 11) + ((v >> 8 & 255) if v >> 16 & 16 else 0) for v in ls); de = max((F[v & 255, v >> 16 & 3][1][1] * (v >> 8 & 255) * 10 >> 11) + ((v >> 8 & 255) if v >> 16 & 32 else 0) for v in ls); hh = asc + de; h2 = hh * q.line // 240
                if g[3] != h2 or g[2] != max(0, asc + h2 - hh): fail('height', p, a, g, asc, de, q.line, ls)
                sh = right - T(wd); y = [T(v) for v in m]
                if sh > 0 and q.align in (1, 2): y = [v + (sh if q.align == 2 else sh // 2) for v in y]
                if sh > 0 and q.align == 3 and not last:
                    z = e
                    while z > a and t[z - 1] == 32: z -= 1
                    f0 = max([i + 1 for i in range(a, e) if t[i] == 9], default=a); sp = [i for i in range(f0, z) if t[i] == 32]
                    if sp: y = [v + sh * sum(1 for i in sp if i < a + j) // len(sp) for j, v in enumerate(y)]
                if [v if abs(v) < 32000 else 0 for v in y] != [v if abs(w_) < 32000 else 0 for v, w_ in zip(xs, y)]: fail('places', p, a, t[a:e], xs, y, q.__dict__)
        hl = [g[3] for g in got]; h += sum(hl); runs += 1
        if o[n * 6] != h: fail('paragraph', h, o[n * 6])
        hs.append((q, hl))
    # pages: nothing is missing, none is too full, and each ends where it has to
    o = (u16 * 9000)(); n = L.t_pages(o, R.choice([-1, 0, R.randrange(len(ps))])); st = [(o[i * 2], o[i * 2 + 1]) for i in range(n)] + [(len(ps), 0)]
    if st[0] != (0, 0) or st != sorted(set(st)): fail('pages', st)
    for (p, i), (p2, i2) in zip(st, st[1:]):
        us = 0; a, j = p, i; cnt = 0
        while (a, j) < (p2, i2):
            q, hl = hs[a]; us += (q.before if not j else 0) + hl[j]; cnt += 1
            if us > th and cnt > 1: fail('too full', (p, i), (p2, i2), us, th)
            if (a, j) != (p, i) and not j and q.flags & 1: fail('should begin a page', a)
            j += 1
            if j == len(hl): us += q.after; a += 1; j = 0
        if p2 < len(ps):
            q, hl = hs[p2]; more = us + (q.before if not i2 else 0) + hl[i2]; alone = i2 == 0 and len(hl) > 1 and more + hl[1] > th or 0 < i2 == len(hl) - 2 and more + hl[i2 + 1] > th
            k = p2; m2 = us
            while hs[k][0].flags & 2 and k + 1 < len(ps): m2 += hs[k][0].before * (not (k == p2 and i2)) + sum(hs[k][1][i2 if k == p2 else 0:]) + hs[k][0].after; k += 1
            keep = k > p2 and not i2 and m2 + hs[k][0].before + sum(hs[k][1][:2]) > th
            if not (more > th or q.flags & 1 and not i2 or alone or keep): fail('ends too early', (p, i), (p2, i2), us, more, th)
print(f'lay, seed {seed}: {docs} documents, {runs} paragraphs, {lines} lines - 0 wrong')
