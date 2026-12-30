#!/usr/bin/env python3
"""test16.py T16.EXE T16.map LIB [-p] [SEED [COUNT]] - the 286 code of the engine, run in a 286 in protected mode, paints the same as
the build for Linux?  -p: the clocks of this board that some things take, roughly.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import collections, concurrent.futures, ctypes, importlib.util, os, random, re, struct, sys
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(here, '../../svga-driver/test'))
import win286
from win286 import *
spec = importlib.util.spec_from_file_location('iris16', os.path.join(here, '../../iris/test/test16.py')); iris16 = importlib.util.module_from_spec(spec); spec.loader.exec_module(iris16)

class Cpu(iris16.Cpu):
    def i_KERNEL_15(s, n=6): z = s.arg(0) | s.arg(1) << 16; s.live = getattr(s, 'live', 0) + 1; return s.alloc(z, b'\xA5' * z)

class Engine:
    def __init__(d, exe, mp):
        c = d.c = Cpu(); c.fakes(); m = d.m = win286.Driver(c, exe); d.ds = m.ds; d.sym = {}; d.code = []; d.count = None
        for g, o, n in re.findall(r'(?m)^(\d{4}):([0-9a-f]{4})[*+s ]*\s+(\S+)$', open(mp).read()):
            d.sym[n] = (int(g), int(o, 16))
            if int(g) < d.m.ne.autods: d.code.append((int(g), int(o, 16), n))
        d.code.sort(); c.stack = d.ds; z = c.seg[d.ds][1]; a = c.read(d.ds, 0, z)
        c.alloc(z + 10240, a + bytes(10240), sel=d.ds); d.sp = z + 10240 - 16 & ~1; c.write(d.ds, 0x0A, struct.pack('<HHH', z, d.sp, d.sp))    # with room for the stack, after the data
        m.sym = d.name
        d.run('start_'); assert c.g('ax')
    def name(d, sg, ip): b = [x for x in d.code if x[0] == sg and x[1] <= ip]; return f'{sg}:{ip:04x} ({b[-1][2]}+{ip - b[-1][1]:x})' if b else f'{sg}:{ip:x}'
    def run(d, n, **k): d.c.call(d.m.sels[d.sym[n][0] - 1], d.sym[n][1], regs=dict(ds=d.ds, **k), sp=d.sp - 16)
    def script(d, s):
        i = d.c.alloc(len(s) * 2 + 2, struct.pack(f'<{len(s)}hH', *s, 0)); o = d.c.alloc(len(s) // 11 * 8 + 8); d.run('script_', ax=0, dx=i, bx=0, cx=o)
        return struct.unpack(f'<{len(s) // 11 * 4}H', d.c.read(o, 0, len(s) // 11 * 8))
    def watch(d): d.count = collections.Counter(); base = [d.c.seg[x][0] for x in d.m.sels[:d.m.ne.autods - 1]]; d.c.u.hook_add(UC_HOOK_BLOCK, lambda u, a, z, x: d.count.update([(a, z)])); d.base = base
    def spent(d):
        by = collections.Counter()
        for (a, z), t in d.count.items():
            for sg, b in enumerate(d.base):
                if 0 <= a - b < 65536: by[d.name(sg + 1, a - b).split('(')[-1].split('+')[0]] += t * sum(iris16.clocks(i) for i in d.c.md.disasm(d.c.read(d.m.sels[sg], a - b, z), a - b)); break
        d.count.clear(); return by

s16 = lambda v: (v + 32768) % 65536 - 32768
def job(seed):
    R = random.Random(seed); s = []; w, h = R.randrange(20, 170), R.randrange(20, 140); c = lambda: s16(R.choice((0, 0xFFFF, R.randrange(65536)))); add = lambda *a: s.extend((list(a) + [0] * 11)[:11])
    add(1, c(), c(), w, h, R.randrange(2), R.randrange(40, 160), R.randrange(40, 120), R.choice((1, 1, 2, 3, 8, 16, -2, -3, -8)), R.randrange(-50, 900), R.randrange(-50, 900)); px = lambda: R.randrange(-300, w * 16 + 300); py = lambda: R.randrange(-300, h * 16 + 300); X = lambda: R.randrange(-20, w + 20); Y = lambda: R.randrange(-20, h + 20)
    for _ in range(9):
        k = R.randrange(28)
        if k < 4:
            add(2, c(), c(), R.choice((1, 2, 6, 14, 33, 60, 100)), R.choice((0, 128, 255)), R.choice((90, 255)), R.choice((0, 0, 50)), (R.random() < .3) | R.randrange(4) << 1, px(), py())
            for _ in range(R.randrange(3)): add(3, 0, 0, px(), py(), px(), py())
            add(4)
        elif k == 4: add(5, c(), c(), R.randrange(w), R.randrange(h), 255, R.choice((0, 40)))
        elif k == 5: add(6, c(), c(), X(), Y(), X(), Y(), R.choice((120, 255)))
        elif k == 6: add(7, c(), c(), X(), Y(), X(), Y(), R.choice((120, 255)))
        elif k in (7, 8): add(8, c(), c(), X(), Y(), X(), Y(), R.randrange(4), R.choice((120, 255)), c(), c())
        elif k == 9: add(9)
        elif k == 10: add(10)
        elif k == 11: add(11); add(R.choice((11, 12)))
        elif k == 12: add(13, 0, 0, R.choice((100, 255)), R.randrange(3), R.random() < .8); add(14, 0, 0, R.randrange(12))
        elif k == 13: add(15, 0, 0, R.randrange(2), R.randrange(h), R.randrange(w), R.randrange(h + 1), R.randrange(w + 1))
        elif k == 14: add(16)
        elif k < 17: add(18, 0, 0, X(), Y(), X(), Y(), R.randrange(3), R.randrange(2))
        elif k == 17: add(19, 0, 0, R.randrange(w), R.randrange(h), R.choice((0, 40)), R.randrange(3)); add(21)
        elif k == 18: add(20, R.randrange(3), 0, *[f() for _ in range(4) for f in (X, Y)])
        elif k == 19: add(22, 0, 0, R.randrange(-w, w), R.randrange(-h, h))
        elif k == 20: add(23, 0, 0, X(), Y(), R.randrange(2))
        elif k in (21, 22): q = R.randrange(7); W, H = (h, w) if q in (4, 5) else (w, h) if q in (1, 2, 3) else (R.randrange(10, 200), R.randrange(10, 180)); add(24, 0, 0, q, W, H, R.randrange(-40, 40), R.randrange(-40, 40)); w, h = W, H
        elif k == 23: add(25, 0, 0, R.choice((1, -1, 3)), R.randrange(256))
        elif k == 24: add(26, *[R.randrange(-300, 400) for _ in range(9)])
        elif k == 25: add(27, 0, 0, R.randrange(1, 9), R.randrange(2))
        else: q = R.choice((0, 0, 1, 2)); add(30, 0, 0, q); add(31, 0, 0, R.randrange(2) if q < 2 else 0)
    return s
def one(exe, mp, lib, seed):
    try:
        s = job(seed); L = ctypes.CDLL(lib); L.start(); o = (ctypes.c_uint16 * (len(s) // 11 * 4 + 4))(); L.script((ctypes.c_int16 * (len(s) + 1))(*s, 0), o); a = Engine(exe, mp).script(s)
        for i in range(len(s) // 11):
            if tuple(o[4 * i:4 * i + 4]) != a[4 * i:4 * i + 4]: return seed, f'thing {i}: {s[11 * i:11 * i + 11]}: {[hex(x) for x in a[4 * i:4 * i + 4]]}, on Linux {[hex(x) for x in o[4 * i:4 * i + 4]]}'
        return seed, None
    except Fault as x: return seed, str(x)

def loops(a):                                   # each routine of hot.asm alone, on numbers of all kinds
    exe, mp, lib, seed = a; R = random.Random(seed); L = ctypes.CDLL(lib); L.start(); d = Engine(exe, mp); c = d.c; near = d.sym['_line'][1]; bad = []
    def points(n, k=4): return b''.join(bytes([R.randrange(a + 1) for _ in range(k - 1)] + [a]) for a in (R.choice((0, 0, 255, 255, R.randrange(256))) for _ in range(n)))
    def few(n): return bytes(R.choice((0, 0, 255, 255, 120, R.randrange(256))) for _ in range(n))
    for _ in range(40):
        n = R.randrange(1, 65)
        r = R.randrange(1, 9)
        for name in ('h_over', 'h_over4', 'h_scale', 'h_most', 'h_by', 'h_paint', 'h_dither', 'h_like', 'h_run', 'h_box'):
            args = {'h_over': [(few(3 * n), 0), (points(n), 1), n], 'h_over4': [(points(n), 1), (points(n), 0), n], 'h_scale': [(bytes(4 * n), 0), (points(n), 1), n, R.randrange(256)], 'h_most': [(few(n), 1), (few(n), 0), (bytes(n), 0), n],
                    'h_by': [(few(n), 0), (few(n), 1), n], 'h_paint': [(points(n), 1), (points(n), 0), (few(n), 0), n, (few(3), 0)], 'h_like': [(few(3 * n), 0), (bytes(n), 1), n, (few(3), 0), R.choice((0, 60))], 'h_run': [(few(n), 1), R.choice((0, 255)), n], 'h_box': [(few(3 * n + 3), 1), n, 3, r, 65535 // (2 * r + 1) + 1], 'h_dither': [(few(3 * n), 0), (bytes(n), 1), n, (bytes(R.randrange(64) * 3 for _ in range(8)), 0)]}[name]
            st = b''; at = near; got = []; h = []
            for x in args:
                if isinstance(x, int): st += struct.pack('<H', x); h.append(x); continue
                b, far = x; o = ctypes.create_string_buffer(b, len(b)); h.append(o)
                if far: sel = c.alloc(len(b), b); st += struct.pack('<HH', 0, sel); got.append((sel, 0, len(b), o))
                else: c.write(d.ds, at, b); st += struct.pack('<H', at); got.append((d.ds, at, len(b), o)); at += len(b) + 3
            v = getattr(L, name)(*h); a_ = hot(d, name, st) & 0xFFFF
            if name in ('h_run', 'h_most') and a_ != v: bad.append(f'{name} n={n}: {a_}, on Linux {v}')
            for i, (sel, at_, z, o) in enumerate(got):
                a_ = c.read(sel, at_, z)
                if a_ != o.raw: k = [j for j in range(z) if a_[j] != o.raw[j]]; bad.append(f'{name} n={n} argument {i}: {len(k)} differ, first at {k[0]}: {a_[k[0]]}, on Linux {o.raw[k[0]]}'); break
    return bad
def hot(d, name, st):                           # the caller takes the arguments off, so sp stays below them
    c = d.c; sp = d.sp - 64 - len(st); c.write(d.ds, sp, st); sg, o = d.sym['_' + name]; return c.call(d.m.sels[sg - 1], o, sp=sp)

def cost(a):                                    # everything on 128 x 128 points
    exe, mp, k = a; d = Engine(exe, mp); d.watch(); do = lambda t: sum(((list(x) + [0] * 11)[:11] for x in t), []); start = (1, 0, 0, 128, 128, 1, 128, 128, 1, 0, 0); full = (6, 77, 77, 0, 0, 127, 127, 255); grad = lambda k, op: (8, 1, 2, 0, 0, 127, 127, k, op, 99, 99)
    stroke = lambda n, hard: [(2, 99, 9, n, hard, 255, 0, 0, 700, 700), (3, 0, 0, 900, 800, 1100, 900), (4,)]
    name, before, things = [('a full layer, and the window', [start], [full]), ('the picture, one layer', [start, full], [(17,)]), ('the picture, two layers, one half', [start, full, (9,), grad(0, 200)], [(17,)])] [k] if k < 3 else \
        [('a soft brush of 4, 26 points', [start], stroke(4, 128)), ('a soft brush of 20', [start], stroke(20, 128)), ('a soft brush of 60', [start], stroke(60, 128)), ('fill', [start], [(5, 5, 5, 10, 10, 255, 30)]), ('a gradient', [start], [grad(0, 255)]), ('a round gradient', [start], [grad(1, 255)]), ('an ellipse', [start], [(7, 3, 3, 0, 0, 127, 127, 255)]), ('merge', [start, full, (9,), grad(0, 200)], [(10,)]), ('save PNG, a gradient and strokes', [start, grad(1, 255)] + stroke(20, 128), [(30, 0, 0, 0)]), ('read it', [start, grad(1, 255)] + stroke(20, 128) + [(30, 0, 0, 0)], [(31,)]), ('blur of 3', [start, grad(0, 255)], [(27, 0, 0, 3)]), ('scale', [start, grad(0, 255)], [(24, 0, 0, 6, 128, 128)])][k - 3]
    d.script(do(before)); d.count.clear(); d.script(do(things)); s = d.spent(); s.pop('sum_', 0); return f'{name}: {sum(s.values()) / 25.3e3:.1f} ms (' + ', '.join(f'{a} {v / 25.3e3:.1f}' for a, v in s.most_common(8)) + ')'

if __name__ == '__main__':
    exe, mp, lib = sys.argv[1:4]; a = sys.argv[4:]
    if '-p' in a:
        with concurrent.futures.ProcessPoolExecutor(12) as ex:
            for t in ex.map(cost, [(exe, mp, k) for k in range(15)]): print(t, flush=True)
        sys.exit()
    if '-l' in a:
        with concurrent.futures.ProcessPoolExecutor(8) as ex: bad = sum(ex.map(loops, [(exe, mp, lib, k) for k in range(8)]), [])
        print('\n'.join(bad[:12])); print('loops,', len(bad), 'wrong'); sys.exit(len(bad) > 0)
    first, n = [int(x) for x in (a + ['1', '60'][len(a):])[:2]]; bad = 0
    with concurrent.futures.ProcessPoolExecutor(12) as ex:
        for f, why in ex.map(one, *zip(*[(exe, mp, lib, f) for f in range(first, first + n)])):
            if why: bad += 1; print('BAD', f, why[:400], flush=True)
    print(n, 'pictures,', bad, 'wrong'); sys.exit(bad > 0)
