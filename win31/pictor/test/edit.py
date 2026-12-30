#!/usr/bin/env python3
"""edit.py LIB [SEED [ROUNDS]] - what edit.c does, against numpy and Pillow.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes, random, sys
import numpy as np
from PIL import Image, ImageDraw
L = ctypes.CDLL(sys.argv[1]); seed = int(sys.argv[2]) if len(sys.argv) > 2 else 1; rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 40
R = random.Random(seed); bad = 0; N = np.random.default_rng(seed); u16 = ctypes.c_uint16; g = lambda n, t=ctypes.c_uint8: t.in_dll(L, n)
def check(ok, *what):
    global bad
    if not ok: bad += 1; print('WRONG', *what, flush=True)
W = lambda: g('doc', u16).value
def H(): return (u16 * 2).in_dll(L, 'doc')[1]
def layer(s=0): a = np.zeros((H(), W(), 4), np.uint8); L.layer(s, a.ctypes.data_as(ctypes.c_void_p)); return a
def selected(): a = np.zeros((H(), W()), np.uint8); L.get_select(a.ctypes.data_as(ctypes.c_void_p)); return a
def put(a): b = np.ascontiguousarray(a); L.put_layer(0, b.ctypes.data_as(ctypes.c_void_p))
def noise(w, h):                                # something with smooth parts, holes and all covers
    a = np.asarray(Image.fromarray(N.integers(0, 256, (h // 9 + 2, w // 9 + 2, 4), np.uint8), 'RGBA').resize((w, h), Image.BICUBIC)).astype(int); al = np.clip(a[..., 3:] * 2 - 128, 0, 255); return np.concatenate([a[..., :3] * al // 255, al], 2).astype(np.uint8)
assert L.start()
for i in range(rounds):
    w, h = R.randrange(3, 330), R.randrange(3, 260); L.doc_new(w, h, 0, 0, 0, 0); src = noise(w, h); put(src); check((layer() == src).all(), 'put'); m = np.zeros((h, w), bool); on = False
    # selections, one on the other
    for _ in range(R.randrange(0, 4)):
        how = R.randrange(3); k = R.randrange(5); p = [R.randrange(-20, w + 20) if j % 2 == 0 else R.randrange(-20, h + 20) for j in range(8)]; yy, xx = np.mgrid[0:h, 0:w]; x0, x1, y0, y1 = min(p[0], p[2]), max(p[0], p[2]), min(p[1], p[3]), max(p[1], p[3])
        if k == 0: L.sel_rect(*p[:4], how); n = (xx >= x0) & (xx <= x1) & (yy >= y0) & (yy <= y1); loose = 0
        elif k == 1: L.sel_ellipse(*p[:4], how); n = ((2 * xx + 1 - x0 - x1 - 1) / (x1 - x0 + 1)) ** 2 + ((2 * yy + 1 - y0 - y1 - 1) / (y1 - y0 + 1)) ** 2 <= 1; loose = h
        elif k == 2: L.sel_lasso((ctypes.c_int16 * 8)(*p), 4, how); im = Image.new('1', (w * 4 + 200, h * 4 + 200)); im = None; n = None
        elif k == 3:
            x, y = R.randrange(w), R.randrange(h); L.sel_like(x, y, 60, how); n = None
        else: L.sel_invert(); n = ~m if on else m; loose = 0; how = 0
        now = selected() > 0; check(set(np.unique(selected())) <= {0, 255}, 'only 0 and 255')
        if n is not None:
            want = n if how == 0 else (m | n) if how == 1 else (m if on else np.ones_like(m)) & ~n; d = (now ^ want).sum(); check(d <= 2 * loose, 'selection', k, how, d); check(bool(g('sel_on').value) == now.any(), 'sel_on')
        m = now; on = bool(g('sel_on').value)
    if on:
        b = [ctypes.c_int() for _ in range(4)]; L.sel_box(*[ctypes.byref(x) for x in b]); ys, xs = np.nonzero(m); check([x.value for x in b] == [xs.min(), ys.min(), xs.max() + 1, ys.max() + 1], 'box')
    all_ = m if on else np.ones_like(m); k = R.randrange(6)
    if k == 0:                                  # move
        dx, dy = R.randrange(-w, w), R.randrange(-h, h); L.move_by(dx, dy); t = np.zeros_like(src); mm = np.zeros_like(m); a = np.where(all_[..., None], src, 0)
        ys, xs = np.nonzero(all_); ok = (ys + dy >= 0) & (ys + dy < h) & (xs + dx >= 0) & (xs + dx < w); t[ys[ok] + dy, xs[ok] + dx] = a[ys[ok], xs[ok]]; mm[ys[ok] + dy, xs[ok] + dx] = 1
        rest = np.where(all_[..., None], 0, src); want = t + rest * (1 - t[..., 3:] / 255.); check(abs(layer() - want).max() <= 1, 'move', on, abs(layer() - want).max()); check(not on or (selected() > 0)[:].tolist() == mm.tolist(), 'the selection moves')
        L.undo(); check((layer() == src).all(), 'move undone')
    elif k == 1:                                # copy and paste
        x, y = R.randrange(-w, w), R.randrange(-h, h); check(L.copy_sel(R.randrange(2)), 'copy'); ys, xs = np.nonzero(all_); L.paste_at(x, y, b'P'); t = np.zeros_like(src); ny, nx = ys - ys.min() + y, xs - xs.min() + x; ok = (ny >= 0) & (ny < h) & (nx >= 0) & (nx < w); t[ny[ok], nx[ok]] = src[ys[ok], xs[ok]]; check((layer(1) == t).all(), 'paste'); check((layer() == src).all(), 'paste leaves the rest')
    elif k == 2:                                # turn, flip, cut
        q = R.randrange(6); nw, nh = (h, w) if q in (4, 5) else (w, h); ox = oy = 0
        if q == 0: nw, nh, ox, oy = R.randrange(1, 400), R.randrange(1, 300), R.randrange(-50, 50), R.randrange(-50, 50)
        check(L.transform(q, nw, nh, ox, oy), 'transform'); a = [None, src[:, ::-1], src[::-1], src[::-1, ::-1], np.rot90(src, -1), np.rot90(src)][q]
        if q == 0: a = np.zeros((nh, nw, 4), np.uint8); yy, xx = np.mgrid[0:nh, 0:nw]; ok = (yy + oy >= 0) & (yy + oy < h) & (xx + ox >= 0) & (xx + ox < w); a[ok] = src[yy[ok] + oy, xx[ok] + ox]
        check((W(), H()) == (nw, nh) and (layer() == a).all(), 'turn', q); L.undo(); check((W(), H()) == (w, h) and (layer() == src).all(), 'turned back')
    elif k == 3:                                # another size
        nw, nh = max(1, int(w * R.choice((.2, .5, .8, 1, 1.3, 2.5)))), max(1, int(h * R.choice((.2, .5, .8, 1, 1.3, 2.5)))); check(L.transform(6, nw, nh, 0, 0), 'scale'); a = layer().astype(int); check((a[..., :3] <= a[..., 3:]).all(), 'colour over cover')
        def axis(n, o):                         # the weights
            M = np.zeros((n, o))
            for j in range(n):
                if n >= o: q = max(0, (2 * j + 1) * o / (2 * n) - .5); f = q % 1; M[j, int(q)] += 1 - f; M[j, min(int(q) + 1, o - 1)] += f
                else: lo, hi = j * o // n, (j + 1) * o // n; M[j, lo:hi] = 1 / (hi - lo)
            return M
        want = np.einsum('ij,jkc,lk->ilc', axis(nh, h), src.astype(float), axis(nw, w)); check(abs(a - want).max() <= 4, 'another size', (w, h), (nw, nh), abs(a - want).max())
    elif k == 4:                                # colours
        tb = N.integers(0, 256, 768).astype(np.uint8); M = N.integers(-200, 350, 9).astype(np.int16)
        if R.random() < .5: L.adjust(0, tb.ctypes.data_as(ctypes.c_void_p), None); al = src[..., 3:].astype(float); c = np.minimum(255, (src[..., :3] * 255 // np.maximum(src[..., 3:], 1).astype(int) if 0 else (src[..., :3].astype(int) * 255) // np.maximum(src[..., 3:].astype(int), 1))); new = np.stack([tb[256 * j + c[..., j]] for j in range(3)], 2) * al / 255
        else: L.adjust(1, None, M.ctypes.data_as(ctypes.c_void_p)); new = np.clip((src[..., :3].astype(int) @ M.reshape(3, 3).T.astype(int) + 128) >> 8, 0, src[..., 3:])
        check(abs(layer()[..., :3] - np.where(all_[..., None], new, src[..., :3])).max() <= 1, 'colours'); check((layer()[..., 3] == src[..., 3]).all(), 'cover of colours')
    else:                                       # blur
        r = R.randrange(1, 9); L.blur(r, 0); a = np.pad(src.astype(float), ((2 * r,) * 2, (2 * r,) * 2, (0, 0)), 'edge'); K = np.convolve(np.ones(2 * r + 1), np.ones(2 * r + 1)) / (2 * r + 1) ** 2
        for ax in (0, 1): a = np.apply_along_axis(lambda v: np.convolve(v, K, 'valid'), ax, a)
        d = abs(layer() - np.where(all_[..., None], a, src)).max(); check(d <= 2.6, 'blur', r, d); check((layer()[..., :3] <= layer()[..., 3:]).all(), 'colour over cover after blur'); L.undo(); L.blur(1, 1); check((layer()[..., :3] <= layer()[..., 3:]).all() and (layer()[..., 3] == src[..., 3]).all(), 'sharpen')
print('edit, seed', seed, '-', bad, 'wrong'); sys.exit(bad > 0)
