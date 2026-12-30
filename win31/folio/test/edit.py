#!/usr/bin/env python3
"""edit.py LIB SEED [SECONDS] - what is done to a document, against a simple model of it: typing, erasing, looks, pasting, undoing.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import copy, ctypes as C, random, struct, sys, time
L = C.CDLL(sys.argv[1]); seed = int(sys.argv[2]); R = random.Random(seed); u32, u16, u8 = C.c_uint32, C.c_uint16, C.c_uint8; end = time.time() + float(sys.argv[3] if len(sys.argv) > 3 else 15)
for f, a, r in (('t_insert', (u32, C.c_char_p, u32, u32), u32), ('t_delete', (u32, u32), u32), ('t_look', (u32,) * 4, None), ('t_undo', (u8,), u32), ('t_paste', (u32,) * 3, u32), ('t_find', (u32, C.c_char_p, u8, u8), u32), ('t_step', (u8, u32), None), ('t_done', (u32,), None), ('t_count', (), u16), ('t_full', (), u8), ('t_props', (u16, u16, C.c_int, C.c_int), None), ('t_limit', (u32,), None), ('t_para', (u16, C.c_char_p, C.c_void_p, C.c_char_p, C.c_void_p), u16)): getattr(L, f).argtypes = a; getattr(L, f).restype = r
PL = 24 << 8; props0 = struct.pack('<hhhHHHBBBBBB8H', 0, 0, 0, 0, 0, 240, *[0] * 6, *[0] * 8)
class P:                                        # a paragraph of the model
    def __init__(s, t=b'', l=(), p=props0): s.t = t; s.l = list(l); s.p = p
def read(p):
    t = C.create_string_buffer(16100); l = (u32 * 16100)(); q = C.create_string_buffer(64); last = u32(); n = L.t_para(p, t, l, q, C.byref(last)); assert n <= 16000, ('runs', p, n); return P(t.raw[:n], l[:n], q.raw[:34])
bad = 0
def check(D, what):
    global bad
    n = L.t_count(); e = n != len(D)
    if not e:
        for i in (range(n) if n < 40 or R.random() < .05 else R.sample(range(n), 25)):
            g = read(i)
            if (g.t, g.l, g.p) != (D[i].t, D[i].l, D[i].p): e = 1; print('paragraph', i, g.t[:60], D[i].t[:60], g.l[:9], D[i].l[:9], g.p == D[i].p); break
    if e: print('BAD', seed, what, n, len(D)); bad += 1; sys.exit(1)
def U(p, i): return p << 16 | i
def pos(D): p = R.randrange(len(D)); return p, R.choice([0, len(D[p].t), R.randint(0, len(D[p].t)), R.randint(0, len(D[p].t))])
def ins(D, p, i, s, l):
    for c in s:
        if c == 13: a = D[p]; b = P(a.t[i:], a.l[i:], a.p); D[p] = P(a.t[:i], a.l[:i], a.p); D.insert(p + 1, b); p += 1; i = 0
        else: a = D[p]; D[p] = P(a.t[:i] + bytes([c]) + a.t[i:], a.l[:i] + [l] + a.l[i:], a.p); i += 1
    return p, i
def dele(D, a, b):
    x, y = D[a[0]], D[b[0]]; D[a[0]:b[0] + 1] = [P(x.t[:a[1]] + y.t[b[1]:], x.l[:a[1]] + y.l[b[1]:], x.p if a[1] or a[0] == b[0] else y.p)]
def part(D, a, b): return [P(D[k].t[a[1] if k == a[0] else 0:b[1] if k == b[0] else None], D[k].l[a[1] if k == a[0] else 0:b[1] if k == b[0] else None], D[k].p) for k in range(a[0], b[0] + 1)]
def paste(D, at, s):
    p, i = at; x = D[p]
    if len(s) == 1: D[p] = P(x.t[:i] + s[0].t + x.t[i:], x.l[:i] + s[0].l + x.l[i:], x.p if x.t else s[0].p); return p, i + len(s[0].t)
    a = P(x.t[:i] + s[0].t, x.l[:i] + s[0].l, x.p if i else s[0].p); z = s[-1]; b = P(z.t + x.t[i:], z.l + x.l[i:], z.p if z.t or not x.t[i:] else x.p)
    D[p:p + 1] = [a] + s[1:-1] + [b]; return p + len(s) - 1, len(z.t)
rounds = steps = 0; words = [b'the ', b'Casa ', b'a', b'se\xf1or ', b'x\r', b'\r', b'one two three ', b'THE ', b'mill\xd3n ']
while time.time() < end:
    L.t_start(); used = L.t_used(); base = used if rounds < 2 else base; D = [P()]; hist = [copy.deepcopy(D)]; now = 0; assert used == base, ('not given back', used - base); rounds += 1; caret = (0, 0); big = R.random() < .3
    if big: s = b'\r'.join(b''.join(R.choice(words[:4]) for _ in range(R.randrange(12))) for _ in range(R.choice([300, 1200, 2600]))); L.t_step(0, 0); L.t_insert(0, s, len(s), PL); L.t_done(0); D = [P(x, [PL] * len(x)) for x in s.split(b'\r')]; hist.append(copy.copy(D)); now = 1
    typing = None
    for _ in range(R.randrange(10, 250)):
        if time.time() > end + 5: break
        q = R.random(); steps += 1; a, b = sorted((pos(D), pos(D))); what = ''
        if q < .35:                             # typing, as one step while it goes on
            if typing != caret or R.random() < .1: caret = pos(D)
            new = typing != caret
            s = R.choice(words); l = R.choice([PL, PL, PL | 1 << 16, 1 | 30 << 8]); what = f'type {caret} {s}'; L.t_step(1, U(*caret)); r = L.t_insert(U(*caret), s, len(s), l); L.t_done(r)
            caret = ins(D, *caret, s, l); typing = caret; assert r == U(*caret), (what, r, caret)
            if new: del hist[now + 1:]; hist.append(None); now += 1
            hist[now] = copy.copy(D); check(D, what); continue
        if q < .8 and a == b: continue
        if q < .5: 
            if big and R.random() < .9: b = (a[0], len(D[a[0]].t))
            if a == b: continue
            typing = None; what = f'delete {a} {b}'; L.t_step(0, U(*a)); r = L.t_delete(U(*a), U(*b)); L.t_done(r); dele(D, a, b); assert r == U(*a); 
        elif q < .62:
            typing = None; m, v = R.choice([(1 << 16, 1 << 16), (1 << 16, 0), (0xFF00, 40 << 8), (0xFF, 2)]); what = f'look {a} {b}'; L.t_step(0, 0); L.t_look(U(*a), U(*b), m, v); L.t_done(0); ch = a[0] != b[0] or a[1] < b[1]
            for k in range(a[0], b[0] + 1): x = a[1] if k == a[0] else 0; y = b[1] if k == b[0] else len(D[k].t); D[k] = P(D[k].t, D[k].l[:x] + [z & ~m | v for z in D[k].l[x:y]] + D[k].l[y:], D[k].p)
        elif q < .7: typing = None; v = R.randrange(3); what = 'props'; L.t_step(0, 0); L.t_props(a[0], b[0], 1, v); L.t_done(0); D[a[0]:b[0] + 1] = [P(x.t, x.l, x.p[:12] + bytes([v]) + x.p[13:]) for x in D[a[0]:b[0] + 1]]
        elif q < .8 and len(D) < 9000:
            at = pos(D); s = part(D, a, b)
            if max(len(x.t) for x in s) + len(D[at[0]].t) > 15000 or a == b: continue
            typing = None; what = f'paste {at} {a} {b}'; L.t_step(0, U(*at)); r = L.t_paste(U(*at), U(*a), U(*b)); L.t_done(r); e = paste(D, at, s); assert r == U(*e), (what, r >> 16, r & 65535, e)
        elif q < .95:
            for _ in range(R.randrange(1, 6)):
                g = R.random() < .4; r = L.t_undo(g)
                if g: ok = now < len(hist) - 1; now += ok
                else: ok = now > 0; now -= ok
                if ok: typing = None
                assert ok == (r != 0xFFFFFFFF), ('undo', g, now, len(hist)); D = copy.copy(hist[now]); check(D, 'undo')
            continue
        else:
            s = R.choice([b'casa', b'TWO', b'MILL\xf3N', b'e', b'three ']); how = R.randrange(4); f = (lambda t: t) if how & 1 else (lambda t: t.decode('latin1').lower().encode('latin1')); back = R.randrange(2); let = lambda t, i: 0 <= i < len(t) and (bytes([t[i]]).isalnum() or t[i] >= 192)
            r = L.t_find(U(*a), s, how, back); hits = [(k, i) for k in range(len(D)) for i in range(len(D[k].t)) if f(D[k].t[i:i + len(s)]) == f(s) and (not how & 2 or not (let(D[k].t, i - 1) or let(D[k].t, i + len(s))))] if len(D) < 400 else None
            if hits is not None: w = [h for h in hits if (h < a if back else h >= a)]; w = (w[-1] if back else w[0]) if w else None; assert r == (U(*w) if w else 0xFFFFFFFF), ('find', s, how, back, a, r >> 16, r & 65535, w)
            continue
        assert not L.t_full(), what; del hist[now + 1:]; hist.append(copy.copy(D)); now += 1; check(D, what)
    while now: assert L.t_undo(0) != 0xFFFFFFFF, now; now -= 1
    check(hist[0], 'all undone')
    while now < len(hist) - 1: assert L.t_undo(1) != 0xFFFFFFFF; now += 1
    check(hist[-1], 'all done again')
print(f'edit, seed {seed}: {rounds} documents, {steps} steps - 0 wrong')
