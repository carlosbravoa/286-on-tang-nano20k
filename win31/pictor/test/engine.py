#!/usr/bin/env python3
"""engine.py LIB [SEED [ROUNDS]] - Pictor's engine on Linux against slow and simple models of what it should do.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes, random, sys
import numpy as np
L = ctypes.CDLL(sys.argv[1]); seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1; rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 60
R = random.Random(seed); bad = 0
class Brush(ctypes.Structure): _fields_ = [(n, ctypes.c_uint8) for n in ('size', 'hard', 'op', 'flow')]
class Props(ctypes.Structure): _fields_ = [('name', ctypes.c_char * 20)] + [(n, ctypes.c_uint8) for n in ('used', 'op', 'mode', 'vis')]
class Meta(ctypes.Structure): _fields_ = [('w', ctypes.c_uint16), ('h', ctypes.c_uint16), ('paper', ctypes.c_uint8), ('rgb', ctypes.c_uint8 * 3), ('n', ctypes.c_uint8), ('cur', ctypes.c_uint8), ('order', ctypes.c_uint8 * 12), ('p', Props * 12)]
doc = Meta.in_dll(L, 'doc'); g = lambda n, t=ctypes.c_uint8: t.in_dll(L, n)
def check(ok, *what):
    global bad
    if not ok: bad += 1; print('WRONG', *what, flush=True)
def rgb(c): return (ctypes.c_uint8 * 3)(*c)
def image(): a = np.zeros((doc.h, doc.w, 3), np.uint8); L.image(a.ctypes.data_as(ctypes.c_void_p)); return a
def layer(s): a = np.zeros((doc.h, doc.w, 4), np.uint8); L.layer(s, a.ctypes.data_as(ctypes.c_void_p)); return a
def window(): a = np.zeros((g('vh', ctypes.c_uint16).value, g('vw', ctypes.c_uint16).value), np.uint8); L.window(a.ctypes.data_as(ctypes.c_void_p)); return a
def state(): return bytes(doc), [layer(doc.order[i]) for i in range(doc.n)]
def same(a, b): return a[0][:8] == b[0][:8] and a[0][8] == b[0][8] and a[0][10:] == b[0][10:] and all((x == y).all() for x, y in zip(a[1], b[1]))
def new(w, h, paper=0, c=(255, 255, 255)): check(L.doc_new(w, h, paper, *c), 'new')
def colour(): return [R.choice((0, 255, R.randrange(256))) for _ in 'rgb']
assert L.start()

# ---- a dab is a disc, wherever it falls
for i in range(rounds):
    size = R.choice((2, 3, 4, 5, 8, 12, 13, 20, 32, 33, 50, 99, 100)); new(160, 160); x, y = R.randrange(1000, 1500), R.randrange(1000, 1500)
    L.stroke_begin(ctypes.byref(Brush(size, 255, 255, 0)), rgb((255, 0, 0)), 0, 0, x, y); L.stroke_end()
    a = layer(0)[..., 3] / 255.0; yy, xx = np.mgrid[0:160, 0:160]; d = np.hypot((xx + .5) * 16 - x, (yy + .5) * 16 - y) / 16
    m = np.clip(size / 2 + .5 - d, 0, 1); slack = 1.0 if size > 32 else .6 if size > 12 else .4
    check(abs(a - m).max() <= slack, 'dab', size, x, y, round(abs(a - m).max(), 2)); s = a.sum()
    if s: cx, cy = ((xx + .5) * a).sum() / s, ((yy + .5) * a).sum() / s; check(abs(cx - x / 16) < (.25 if size < 4 else .2 if size <= 12 else .3 if size <= 32 else .55) and abs(cy - y / 16) < (.25 if size < 4 else .2 if size <= 12 else .3 if size <= 32 else .55), 'middle of a dab', size, cx - x / 16, cy - y / 16)
    check(abs(s - np.pi * size * size / 4) < .09 * s + 1.2, 'area of a dab', size, s, np.pi * size * size / 4)

# ---- a line has no gaps, and nowhere more than its strength
for i in range(rounds // 2):
    size = R.choice((1, 2, 5, 9, 20, 50)); op = R.choice((90, 255)); new(300, 300); p = [R.randrange(300, 4500) for _ in range(4)]
    L.stroke_begin(ctypes.byref(Brush(size, 255, op, 0)), rgb((0, 0, 255)), 0, 0, p[0], p[1]); L.stroke_line(p[2], p[3]); L.stroke_line(p[0], p[1]); L.stroke_end(); a = layer(0)[..., 3]
    check(a.max() == op, 'strength', size, op, a.max())
    for t in np.linspace(0, 1, 200): x, y = (p[0] + (p[2] - p[0]) * t) / 16, (p[1] + (p[3] - p[1]) * t) / 16; v = a[max(0, int(y) - (size < 5)):int(y) + 1 + (size < 5), max(0, int(x) - (size < 5)):int(x) + 1 + (size < 5)].max(); check(v >= op * (.5 if size < 5 else .97), 'gap', size, op, v, p)

# ---- fill
def flood(im, x, y, tol):
    lim = abs(im.astype(int) - im[y, x].astype(int)).max(2) <= tol; out = np.zeros(lim.shape, bool); st = [(x, y)]
    while st:
        x, y = st.pop()
        if 0 <= x < lim.shape[1] and 0 <= y < lim.shape[0] and lim[y, x] and not out[y, x]: out[y, x] = True; st += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    return out
for i in range(rounds // 3):
    w, h = R.randrange(20, 200), R.randrange(20, 200); new(w, h, 1)
    for _ in range(R.randrange(1, 9)): L.fill_ellipse(*[R.randrange(-20, 220) for _ in range(4)], rgb(colour()), 255) if R.random() < .5 else L.fill_rect(*[R.randrange(-20, 220) for _ in range(4)], rgb(colour()), R.choice((120, 255)))
    was = image(); x, y = R.randrange(w), R.randrange(h); tol = R.choice((0, 0, 30)); L.fill_at(x, y, rgb((10, 200, 30)), 255, tol); now = image(); f = flood(was, x, y, tol)
    check((now[f] == (10, 200, 30)).all(), 'fill inside'); o = (now != was).any(2) & ~f; e = np.zeros_like(f); e[1:] |= f[:-1]; e[:-1] |= f[1:]; e[:, 1:] |= f[:, :-1]; e[:, :-1] |= f[:, 1:]; check(not (o & ~e).any(), 'fill outside', (o & ~e).sum())

# ---- ellipses and rectangles
for i in range(rounds // 2):
    w, h = R.randrange(1, 150), R.randrange(1, 150); x, y = R.randrange(-30, 150), R.randrange(-30, 150); new(200, 200); L.fill_ellipse(x, y, x + w - 1, y + h - 1, rgb((0, 255, 0)), 255); a = layer(0)[..., 3] / 255
    yy, xx = np.mgrid[0:1600, 0:1600]; m = ((((xx + .5) / 8 - x - w / 2) / (w / 2)) ** 2 + (((yy + .5) / 8 - y - h / 2) / (h / 2)) ** 2 <= 1).reshape(200, 8, 200, 8).mean((1, 3)); check(abs(a - m).max() < .12, 'ellipse', x, y, w, h, abs(a - m).max())
    new(200, 200); L.fill_rect(x + w - 1, y, x, y + h - 1, rgb((9, 8, 7)), 200); a = layer(0)[..., 3]; m = np.zeros((200, 200), int); m[max(y, 0):max(y + h, 0), max(x, 0):max(x + w, 0)] = 200; check((a == m).all(), 'rectangle')

# ---- gradients
for i in range(rounds // 3):
    w, h = R.choice(((300, 200), (90, 400), (2000, 70))); new(w, h); p = [R.randrange(-50, w + 50), R.randrange(-50, h + 50), R.randrange(-50, w + 50), R.randrange(-50, h + 50)]; kind = R.randrange(2); a, b = colour(), colour(); none = R.random() < .3
    if p[:2] == p[2:]: continue
    L.gradient(*p, kind, rgb(a), None if none else rgb(b), 255); o = layer(0).astype(int); yy, xx = np.mgrid[0:h, 0:w].astype(float); dx, dy = p[2] - p[0], p[3] - p[1]; n = dx * dx + dy * dy
    t = np.clip(((xx - p[0]) * dx + (yy - p[1]) * dy) / n if kind == 0 else np.hypot(xx - p[0], yy - p[1]) / n ** .5, 0, 1)[..., None]; m = (a + (np.array(b) - a) * t if not none else np.array(a) * (1 - t))
    tol = 4 + (0 if kind == 0 else 255 * .3 / n ** .5); check(abs(o[..., :3] - m).max() < tol, 'gradient', kind, p, none, abs(o[..., :3] - m).max()); check(abs(o[..., 3] - (255 * (1 - t[..., 0]) if none else 255)).max() < tol, 'cover of a gradient')

# ---- anything at all; then back and forth.  With little memory too
def anything():
    k = R.randrange(13); w, h = doc.w, doc.h; pt = lambda: (R.randrange(-300, w * 16 + 300), R.randrange(-300, h * 16 + 300))
    if k < 5:
        x, y = pt(); b = Brush(R.choice((1, 2, 7, 15, 40, 100)), R.choice((0, 128, 255)), R.choice((60, 255)), R.choice((0, 0, 40))); L.stroke_begin(ctypes.byref(b), rgb(colour()), R.random() < .3, R.randrange(4), x, y)
        for _ in range(R.randrange(6)): (L.stroke_to if R.random() < .7 else L.stroke_line)(min(32000, max(-4000, x + R.randrange(-900, 900))), min(32000, max(-4000, y + R.randrange(-900, 900)))); L.stroke_more()
        L.stroke_end()
    elif k == 5: L.fill_at(R.randrange(w), R.randrange(h), rgb(colour()), R.choice((100, 255)), R.choice((0, 40)))
    elif k == 6: L.fill_ellipse(*[R.randrange(-20, w + 20) for _ in range(4)], rgb(colour()), 180)
    elif k == 7: L.gradient(R.randrange(w), R.randrange(h), R.randrange(w), R.randrange(h), R.randrange(2), rgb(colour()), R.choice((None, rgb(colour()))), 130)
    elif k in (8, 9): L.step_begin(); at = L.layer_add(b'Another'); L.step_end()
    elif k == 10 and doc.n > 1: L.step_begin(); L.layer_remove(R.randrange(doc.n)); L.step_end()
    elif k == 11: L.merge_down()
    else: L.step_begin(); p = doc.p[doc.order[doc.cur]]; p.op = R.choice((90, 255)); p.mode = R.randrange(3); p.vis = R.random() < .8; doc.cur = R.randrange(doc.n); L.step_end() if R.random() < .7 else L.step_cancel()
def choose():                                   # a selection
    L.mask_clear(ctypes.c_void_p.in_dll(L, 'sel')); on = R.random() < .4; g('sel_on').value = on
    if on: L.test_select(*[R.randrange(-10, doc.w + 10) for _ in range(4)])
for i in range(rounds // 3):
    g('room', ctypes.c_uint32).value = R.choice((100000000, 100000000, 1500000, 900000, 700000)); new(R.randrange(10, 700), R.randrange(10, 500), R.randrange(2), colour()); g('no_memory').value = 0
    past = [state()]
    for _ in range(12):
        choose(); sel = g('sel_on').value; b4 = state(); anything(); now = state()
        for l in now[1]: check((l[..., :3] <= l[..., 3:]).all(), 'colour over cover')
        if not same(now, b4): past.append(now)
        if g('no_memory').value and not L.can_undo(): past = [now]
    k = len(past) - 1; n = 0
    while L.undo():                             # a step may have changed nothing that is seen
        n += 1; now = state()
        if not same(now, past[k]): k -= 1; check(k >= 0 and same(now, past[k]), 'undo', n)
    while n:
        check(L.redo(), 'redo'); n -= 1; now = state()
        if not same(now, past[k]): k += 1; check(k < len(past) and same(now, past[k]), 'redone')
    check(same(state(), past[-1]), 'all redone')
    check(not L.redo(), 'redo at the end')
g('room', ctypes.c_uint32).value = 100000000; g('sel_on').value = 0

# ---- the layers together
def model():
    h, w = doc.h, doc.w; yy, xx = np.mgrid[0:h, 0:w]; o = np.tile(np.array(doc.rgb, float), (h, w, 1)) if doc.paper else np.where(((xx ^ yy) & 8)[..., None], 204., 255.) * np.ones(3)
    for i in range(doc.n):
        p = doc.p[doc.order[i]]; l = layer(doc.order[i]) * (p.op / 255.); a = l[..., 3:] / 255; c = l[..., :3]
        if p.vis: o = o * (1 - a) + c if p.mode == 0 else o * (1 - a) + o * c / 255 if p.mode == 1 else o + c - o * c / 255
    return o
for i in range(rounds // 6):
    new(R.randrange(10, 400), R.randrange(10, 400), R.randrange(2), colour())
    for _ in range(12): anything()
    check(abs(image() - model()).max() < 1.0 + doc.n * 1.5, 'layers', doc.n, abs(image() - model()).max())
    if doc.cur:
        a, b = doc.p[doc.order[doc.cur]], doc.p[doc.order[doc.cur - 1]]
        if b.mode == 0 and b.vis and a.mode == 0: was = image(); L.merge_down(); check(abs(was.astype(int) - image()).max() <= 4, 'merge', abs(was.astype(int) - image()).max())

# ---- the window
cube = np.array([(r * 51, gg * 51, b * 51) for r in range(6) for gg in range(6) for b in range(6)] + [(128,) * 3] * 40)
for i in range(rounds // 3):
    new(R.randrange(10, 900), R.randrange(10, 700), R.randrange(2), colour())
    for _ in range(4): anything()
    z = R.choice((1, 1, 2, 3, 8, 16, -2, -3, -8)); g('zoom', ctypes.c_int16).value = z; check(L.view_size(R.randrange(50, 640), R.randrange(50, 480)), 'size'); g('vx', ctypes.c_int16).value = R.randrange(-50, 2000); g('vy', ctypes.c_int16).value = R.randrange(-50, 2000); L.view_fix(); W, H = g('vw', ctypes.c_uint16).value, g('vh', ctypes.c_uint16).value
    L.view_draw(0, 0, W, H); a = window(); vx, vy = g('vx', ctypes.c_int16).value, g('vy', ctypes.c_int16).value; im = image()
    for _ in range(6): x, y = R.randrange(W), R.randrange(H); L.view_draw(x, y, x + R.randrange(200), y + R.randrange(200))
    check((window() == a).all(), 'a part drawn alone', z)
    yy, xx = np.mgrid[0:H, 0:W]; px, py = xx + vx, yy + vy; full = lambda n: n * z if z > 0 else (n - z - 1) // -z; ins = (px >= 0) & (py >= 0) & (px < full(doc.w)) & (py < full(doc.h)); check((a[~ins] == 216).all(), 'outside'); check((a[ins] < 218).all(), 'inside')
    want = np.zeros((H, W, 3)); X, Y = (px // z, py // z) if z > 0 else (px * -z, py * -z)
    if z > 0: want[ins] = im[Y[ins], X[ins]]
    else:
        pad = np.concatenate([im.astype(float), np.full((doc.h, -z, 3), np.nan)], 1); want[ins] = np.nanmean([pad[np.minimum(Y[ins], doc.h - 1), np.minimum(X[ins] + k, doc.w + -z - 1)] for k in range(-z)], 0)
    use = ins & (a < 216); err = cube[a] - want; check(abs(err[use]).max() <= 52, 'colour of a point', z, abs(err[use]).max())
    q = np.where(use[..., None], err, 0)[:H // 8 * 8, :W // 8 * 8].reshape(H // 8, 8, W // 8, 8, 3).mean((1, 3)); full8 = use[:H // 8 * 8, :W // 8 * 8].reshape(H // 8, 8, W // 8, 8).all((1, 3))
    if full8.any() and z in (1, 2): check(abs(q[full8]).mean() < 3, 'mean colour', z, abs(q[full8]).mean())
    for _ in range(20):                         # from the window to the picture and back
        x, y = R.randrange(W), R.randrange(H); dx, dy, wx, wy = ctypes.c_int16(), ctypes.c_int16(), ctypes.c_int(), ctypes.c_int(); L.to_doc(x, y, ctypes.byref(dx), ctypes.byref(dy))
        if ins[y, x]: check((dx.value >> 4, dy.value >> 4) == (X[y, x], Y[y, x]), 'place', z, x, y, dx.value / 16, X[y, x]); L.to_view(int(X[y, x]), int(Y[y, x]), ctypes.byref(wx), ctypes.byref(wy)); check(0 <= x - wx.value < max(z, 1), 'and back', z)
print('engine, seed', seed, '-', bad, 'wrong'); sys.exit(bad > 0)
