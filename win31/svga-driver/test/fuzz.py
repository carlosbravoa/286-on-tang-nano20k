# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""fuzz.py BASE NEW kind,kind.. seconds seed - see world.py"""
import sys, time, traceback, collections
from world import *
base, new, kinds, secs, seed = sys.argv[1], sys.argv[2], sys.argv[3].split(','), float(sys.argv[4]), int(sys.argv[5])
R = random.Random(seed); NR = np.random.default_rng(seed)
WH = 96
def quiet(f): return f
A = Side(base + '/OBJ/DISPLAY.DRV', enable=False); A.c.anyport = True
A.c.write(*A.d.addr('PaletteTranslationTable'), bytes(range(256))); A.c.write(*A.d.addr('PaletteIndexTable'), bytes(range(256)))
B = Side(new + '/OBJ/DISPLAY.DRV')
refs = {640: Bmp(A.c, 640, WH, 8), 1000: Bmp(A.c, 1000, 64, 8)}
targets = [('screen', B.screen, 640, [0, 56, 160, 256, 360, 384]), ('screen', B.screen, 640, [0, 56, 160, 256, 360, 384]),
           ('small', Bmp(B.c, 640, WH, 8), 640, [0]), ('huge', Bmp(B.c, 1000, 200, 8), 1000, [0, 16, 40, 104, 136])]
mono = (Bmp(A.c, 700, 90, 1), Bmp(B.c, 700, 90, 1))
col = (Bmp(A.c, 700, 90, 8), Bmp(B.c, 700, 90, 8))
fonts = [Font(R, h, a, b) for h, a, b in ((16, 8, 8), (13, 3, 14), (16, 2, 16), (20, 5, 30), (8, 8, 8), (35, 10, 40), (12, 7, 7), (33, 17, 33), (3, 1, 5))]
def pal(): return R.choice([0, 255, 7, 248, R.randrange(256), R.randrange(256)])
def rx(w): return R.choice([0, w - 1, 255, 256, 257, R.randrange(w), R.randrange(w), R.randrange(w)])
def ry(h): return R.choice([0, h - 1, 44, 45, 46, 47, R.randrange(h), R.randrange(h), R.randrange(h)])
def rbrush():
    k = R.randrange(5)
    if k == 0: c = pal(); return brush([c] * 64, [255 * (c >> 7)] * 8, 0, 8 | c >> 7)
    m = [R.randrange(256) for _ in range(8)]
    if k == 1: a, b = pal(), pal(); return brush([(a, b)[(i + i // 8) & 1] for i in range(64)], m, 0)
    if k == 2: a, b = pal(), pal(); return brush([a if m[i >> 3] >> (7 - (i & 7)) & 1 else b for i in range(64)], m, 2, 0, bytes(m))
    if k == 3: return brush([R.randrange(256) for i in range(64)], m, 0)
    if R.random() < .5: return brush([255 * (m[i >> 3] >> (7 - (i & 7)) & 1) for i in range(64)], m, 3, 4)
    return brush([pal() for i in range(64)], m, 0)
def box(W, H):
    if R.random() < .1: return 0, 0, W, H
    x, y = rx(W), ry(H); return x, y, R.randint(1, min(W - x, R.choice([1, 2, 3, 4, 9, 40, 300, W]))) if W - x else 1, R.randint(1, min(H - y, R.choice([1, 2, 9, H])))

# every kind returns (description, f(side index, side, y offset, pdevice) -> value to compare)
def bitblt(W, H):
    x, y, w, h = box(W, H); rop = R.choice([0xF0, 0x5A, 0xCC, 0x55, 0, 255, 0x88, 0xEE, 0x66, 0xB8, 0xE2, 0xCA] + [R.randrange(256)] * 8)
    kind = R.choice(['none', 'self', 'self', 'mono', 'color', 'tocolor', 'tomono', 'color'])
    if kind == 'none': rop = R.choice([0xF0, 0xF0, 0xF0, 0x5A, 0x55, 0, 255, 0x0F, 0xA0, 0x50, 0x5F, 0xA5, 0xFA, 0xAA])
    br, dm = rbrush(), drawmode(R.randint(1, 16), R.choice([1, 2, 2, 3]), pal(), pal())
    sw, sh = (W, H) if kind in ('self', 'tocolor', 'tomono') else (700, 90)
    if kind in ('tocolor', 'tomono'):
        w, h = min(w, 700), min(h, 90); sx, sy = x, y; dx, dy = R.randint(0, 700 - w), R.randint(0, 90 - h)
    else:
        w, h = min(w, sw), min(h, sh); dx, dy = x, y; sx, sy = R.randint(0, sw - w), R.randint(0, sh - h)
        if kind == 'self' and R.random() < .6:
            sx = min(max(0, dx + R.choice([0, 0, 1, -1, 2, -2, 8, R.randint(-20, 20)])), sw - w); sy = min(max(0, dy + R.choice([0, 0, 1, -1, R.randint(-20, 20)])), sh - h)
    def f(i, s, o, dev):
        d = {'tocolor': col[i].ptr, 'tomono': mono[i].ptr}.get(kind, dev); q = {'mono': mono[i].ptr, 'color': col[i].ptr, 'none': None}.get(kind, dev)
        od = 0 if kind in ('tocolor', 'tomono') else o; os = o if kind in ('self', 'tocolor', 'tomono') else 0
        return s.d('BitBlt', d, dx, dy + od, q, sx, sy + os, w, h, ('d', rop << 16), s.mem('brush', br), s.mem('dm', dm)) & 0xFFFF
    return f'bitblt {kind} dst {dx},{dy} src {sx},{sy} ext {w}x{h} rop {rop:02x} bk {dm[2]} brush {br[:16].hex()} style {br[72]}', f
def clipr(W, H, o):
    return (0, o, W, H + o)
def rclip(W, H):
    if R.random() < .4: return 0, 0, W, H
    x, y, w, h = box(W, H); return x, y, x + w, y + h
def text(W, H):
    k = R.randrange(len(fonts)); fo = fonts[k]; n = R.choice([1, 2, 5, 20, 80, 0]); st = bytes(R.choice([R.randint(30, 128), R.randint(32, 126), 32, 65]) for _ in range(n))
    x, y = R.randint(-60, W), R.randint(-10, H); c = rclip(W, H); op = R.choice([0, 0, 2, 4, 6, 6, 2]); ob = rclip(W, H)
    if R.random() < .4: ob = (max(0, x), max(0, y), min(W, max(1, x + 200)), min(H, max(1, y + fo.h)))
    dx = None; kw = {}
    if R.random() < .35: dx = struct.pack(f'<{max(n, 1)}h', *[max(0, fo.wid[min(max(b - fo.first, 0), len(fo.wid) - 1)] + R.choice([0, 0, 1, -1, 5, -4, 12])) for b in st] or [0])
    else:
        if R.random() < .3: kw['ce'] = R.choice([1, 2, 7, -1, -2])
        if R.random() < .3: be = R.randint(0, 9); rem = R.randint(0, 4); kw.update(tbe=be * 5 + rem, be=be, rem=rem, cnt=5, err=3)
    dm = drawmode(13, R.choice([1, 2]), pal(), pal(), **kw)
    ext = R.random() < .05
    def f(i, s, o, dev):
        return s.d('ExtTextOut', dev, x, y + o, s.mem('clip', rect(c[0], c[1] + o, c[2], c[3] + o)), s.mem('str', st or b' '), -n if ext else n, fo.on(s),
                   s.mem('dm', dm), s.mem('xf', bytes(24)), s.mem('dx', dx) if dx else None, s.mem('ob', rect(ob[0], ob[1] + o, ob[2], ob[3] + o)) if op else None, op)
    return f'text font {k} ({fo.h}) at {x},{y} clip {c} opt {op} box {ob} dx {dx and struct.unpack(f"<{len(dx)//2}h", dx)} {kw} bk {dm[2]} {st!r}', f
def pen(): return color(pal()) + struct.pack('<H', R.choice([0, 0, 0, 1, 2, 3, 4]))
def lines(W, H):
    n = R.randint(2, 6); near = R.random() < .4
    pt = [(R.randint(-50, W + 50), R.randint(-30, H + 30)) for _ in range(n)]
    if near:
        x, y = rx(W), ry(H); pt = [(x + R.randint(-30, 30), y + R.randint(-30, 30)) for _ in range(n)]
    for i in range(1, n):
        if R.random() < .3: pt[i] = (pt[i][0], pt[i - 1][1]) if R.random() < .5 else (pt[i - 1][0], pt[i][1])
        elif R.random() < .15: d = R.randint(-60, 60); pt[i] = (pt[i - 1][0] + d, pt[i - 1][1] + d * R.choice([1, -1]))
    c = rclip(W, H); p = pen(); dm = drawmode(R.randint(1, 16), R.choice([1, 2]), pal(), pal())
    def f(i, s, o, dev):
        return s.d('Output', dev, 18, n, s.mem('pts', b''.join(struct.pack('<hh', a, b + o) for a, b in pt)), s.mem('pen', p), None, s.mem('dm', dm), s.mem('clip', rect(c[0], c[1] + o, c[2], c[3] + o))) & 0xFFFF
    return f'lines {pt} clip {c} pen {p.hex()} rop {dm[0]} bk {dm[2]}', f
def scans(W, H):
    usepen = R.random() < .2; p, br = pen(), rbrush(); dm = drawmode(R.randint(1, 16), R.choice([1, 2]), pal(), pal()); L = []
    y0 = R.randint(0, H - 1)
    for j in range(R.randint(1, 12)):
        if y0 + j >= H: break
        xs = sorted(R.sample(range(0, W + 1), 2 * R.randint(1, 3))); L.append((y0 + j, xs))
    brack = R.random() < .8
    def f(i, s, o, dev):
        a = (s.mem('pen', p) if usepen else None, None if usepen else s.mem('brush', br), s.mem('dm', dm), None); r = []
        if brack: r.append(s.d('Output', dev, 80, 0, None, *a) & 0xFFFF)
        for y, xs in L:
            r.append(s.d('Output', dev, 4, 1 + len(xs) // 2, s.mem('pts', struct.pack('<hh', 0, y + o) + struct.pack(f'<{len(xs)}h', *xs)), *a) & 0xFFFF)
        if brack: r.append(s.d('Output', dev, 81, 0, None, *a) & 0xFFFF)
        return r
    return f'scans {L} {"pen " + p.hex() if usepen else "brush " + br.hex()} rop {dm[0]} bk {dm[2]} brack {brack}', f
def pixel(W, H):
    x, y = rx(W), ry(H); g = R.random() < .4; c = color(pal()); dm = drawmode(R.randint(1, 16))
    def f(i, s, o, dev): return s.d('Pixel', dev, x, y + o, ('d', struct.unpack('<I', c)[0]), None if g else s.mem('dm', dm)) & (0xFFFFFFFF if g else 0xFFFF)
    return f'pixel {x},{y} get {g} {c.hex()} rop {dm[0]}', f
def scanlr(W, H):
    x, y = rx(W), ry(H); st = R.randrange(4); cc = R.randrange(3)
    def f(i, s, o, dev): return s.d('ScanLR', dev, x, y + o, ('d', struct.unpack('<I', color(cc))[0]), st) & 0xFFFF
    return f'scanlr {x},{y} color {cc} style {st}', f
def border(W, H):
    bh, bv = R.randint(1, 4), R.randint(1, 4); w, h = 0, 0
    while w < 2 * bh or h < 2 * bv: x, y, w, h = box(W, H)
    c = rclip(W, H); br = rbrush(); dm = drawmode(13, 2, pal(), pal()); rop = R.choice([0xF0, 0x5A, 0x55])
    def f(i, s, o, dev):
        return s.d('FastBorder', s.mem('ob', rect(x, y + o, x + w, y + h + o)), bh, bv, ('d', rop << 16), dev, s.mem('brush', br), s.mem('dm', dm), s.mem('clip', rect(c[0], c[1] + o, c[2], c[3] + o))) & 0xFFFF
    return f'border {x},{y} {w}x{h} thick {bh},{bv} clip {c} rop {rop:x} brush {br.hex()}', f
def stretch(W, H):
    x, y, w, h = box(W, H); kind = R.choice(['self', 'color', 'mono', 'tocolor']); c = rclip(W, H)
    sw, sh = (700, 90) if kind in ('color', 'mono') else (W, H); sx, sy, q, r = box(sw, sh)
    k = R.random()
    if k < .3: q, r = max(1, w // 2), max(1, h // 2)
    elif k < .5: q, r = min(sw, w * 2), min(sh, h * 2)
    elif k < .6: r = min(h, sh)
    sx, sy = min(sx, sw - q), min(sy, sh - r)
    if kind == 'tocolor': w = min(w, 700); h = min(h, 90); x = min(x, 700 - w); y = min(y, 90 - h); c = (0, 0, 700, 90)
    dm = drawmode(13, R.choice([1, 2, 3]), pal(), pal()); rop = R.choice([0xCC, 0xCC, 0xCC, 0xEE, 0x88, 0x66, 0x33]); dm2 = R.choice([3, 3, 1, 2])
    if kind == 'self': sy = 0; r = min(r, 40); y = max(y, 40); h = min(h, H - y)   # no overlap: not defined
    def f(i, s, o, dev):
        d = col[i].ptr if kind == 'tocolor' else dev; q_ = {'color': col[i].ptr, 'mono': mono[i].ptr}.get(kind, dev)
        od = 0 if kind == 'tocolor' else o; os = o if kind in ('self', 'tocolor') else 0
        return s.d('StretchBlt', d, x, y + od, w, h, q_, sx, sy + os, q, r, ('d', rop << 16), s.mem('brush', bytes(83)), s.mem('dm', dm), s.mem('clip', rect(c[0], c[1] + od, c[2], c[3] + od))) & 0xFFFF
    return f'stretch {kind} dst {x},{y} {w}x{h} src {sx},{sy} {q}x{r} clip {c} rop {rop:x} bk {dm[2]}', f

def run(kind, stats):
    name, tgt, W, ys = R.choice(targets); H = refs[W].h; o = R.choice(ys); desc, f = globals()[kind](W, H)
    few = kind == 'scanlr'
    a = NR.integers(0, 3 if few else 256, (H, W), np.uint8)
    if few: a[:, :] = np.repeat(a[:, :(W + 99) // 100], 100, 1)[:, :W]
    full = NR.integers(0, 256, (tgt.h, W), np.uint8); full[o:o + H] = a
    m, cc = NR.integers(0, 2, (90, 700), np.uint8), NR.integers(0, 256, (90, 700), np.uint8)
    for t, v in ((refs[W], a), (tgt, full), (mono[0], m), (mono[1], m), (col[0], cc), (col[1], cc)): t.put(v)
    try: ra = f(0, A, 0, refs[W].ptr)
    except Fault as e:
        stats['reference failed'] += 1
        if stats['reference failed'] < 4: stats[f'{desc} ref ' + str(e)[:200]] += 1
        return
    try: rb = f(1, B, o, tgt.ptr)
    except Fault as e: return f'{name}+{o} {desc}\n    FAULT {e}'
    full[o:o + H] = refs[W].get(); g = tgt.get(); bad = []
    if ra != rb: bad.append(f'returned {rb}, not {ra}')
    if not (g == full).all(): ij = np.argwhere(g != full); bad.append(f'{len(ij)} points differ, y {ij[:, 0].min()}..{ij[:, 0].max()} x {ij[:, 1].min()}..{ij[:, 1].max()}; first {ij[0].tolist()} is {g[tuple(ij[0])]}, not {full[tuple(ij[0])]}')
    if not (mono[0].get() == mono[1].get()).all(): bad.append('mono bitmap differs')
    if not (col[0].get() == col[1].get()).all(): bad.append('colour bitmap differs')
    if bad: return f'{name}+{o} {desc}\n    ' + '; '.join(bad)

for kind in kinds:
    t0 = time.time(); n = 0; st = collections.Counter(); err = []
    while time.time() - t0 < secs / len(kinds) and len(err) < 40:
        n += 1; e = run(kind, st)
        if e: err.append(e)
    print(f'== {kind}: {n} run, {len(err)} wrong {dict(st)}')
    for e in err[:int(sys.argv[6]) if len(sys.argv) > 6 else 3]: print('  ' + e[:900])
