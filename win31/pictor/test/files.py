#!/usr/bin/env python3
"""files.py LIB DIR [SEED [ROUNDS]] - pictures read and written, against Pillow and zipfile; and damaged files.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes, io, os, random, sys, zipfile, xml.etree.ElementTree as ET
import numpy as np
from PIL import Image
L = ctypes.CDLL(sys.argv[1]); seed = int(sys.argv[3]) if len(sys.argv) > 3 else 1; rounds = int(sys.argv[4]) if len(sys.argv) > 4 else 40; d = os.path.join(sys.argv[2], str(seed)); os.makedirs(d, exist_ok=True)
R = random.Random(seed); N = np.random.default_rng(seed); bad = 0; u16 = ctypes.c_uint16
def check(ok, *what):
    global bad
    if not ok: bad += 1; print('WRONG', *what, flush=True)
class Props(ctypes.Structure): _fields_ = [('name', ctypes.c_char * 20)] + [(n, ctypes.c_uint8) for n in ('used', 'op', 'mode', 'vis')]
class Meta(ctypes.Structure): _fields_ = [('w', u16), ('h', u16), ('paper', ctypes.c_uint8), ('rgb', ctypes.c_uint8 * 3), ('n', ctypes.c_uint8), ('cur', ctypes.c_uint8), ('order', ctypes.c_uint8 * 12), ('p', Props * 12)]
doc = Meta.in_dll(L, 'doc'); room = ctypes.c_uint32.in_dll(L, 'room'); vp = ctypes.c_void_p
def layer(i=0): a = np.zeros((doc.h, doc.w, 4), np.uint8); L.layer(doc.order[i], a.ctypes.data_as(vp)); return a
def put(i, a): b = np.ascontiguousarray(a); L.put_layer(doc.order[i], b.ctypes.data_as(vp))
def noise(w, h):
    a = np.asarray(Image.fromarray(N.integers(0, 256, (h // 9 + 2, w // 9 + 2, 4), np.uint8), 'RGBA').resize((w, h), Image.BICUBIC)).copy(); a[..., 3] = np.clip(a[..., 3].astype(int) * 2 - 128, 0, 255); return a
def mult(a): a = a.astype(int); return np.concatenate([(a[..., :3] * a[..., 3:] + 127) // 255, a[..., 3:]], 2).astype(np.uint8)
def flat():                                     # all layers as one, by hand
    o = np.zeros((doc.h, doc.w, 4)); o[:] = [*doc.rgb, 255] if doc.paper else 0
    for i in range(doc.n):
        p = doc.p[doc.order[i]]; s = layer(i) * (p.op / 255); sa, da = s[..., 3:] / 255, o[..., 3:] / 255
        if not p.vis: continue
        c, k = s[..., :3], o[..., :3]; c = k * (1 - sa) + c if p.mode == 0 else c * k / 255 + k * (1 - sa) + c * (1 - da) if p.mode == 1 else c + k - c * k / 255; o = np.concatenate([c, (sa + da - sa * da) * 255], 2)
    return o
assert L.start(); f = os.path.join(d, 'a'); name = f.encode()
for i in range(rounds):
    w, h = R.randrange(1, 260), R.randrange(1, 220); src = noise(w, h); k = R.randrange(9); im = Image.fromarray(src, 'RGBA'); near = 0
    if k == 0: im.save(f, 'PNG'); want = src
    elif k == 1: im.convert('RGB').save(f, 'PNG'); want = np.dstack([src[..., :3], np.full((h, w), 255)])
    elif k == 2: q = im.convert('RGB').quantize(R.choice((2, 14, 200))); q.save(f, 'PNG', transparency=R.choice((1, bytes(N.integers(0, 256, 2, np.uint8))))); want = np.asarray(Image.open(f).convert('RGBA'))
    elif k == 3: im.convert('LA').save(f, 'PNG'); want = np.asarray(Image.open(f).convert('RGBA'))
    elif k == 4: im.convert('RGB').save(f, 'BMP'); want = np.dstack([src[..., :3], np.full((h, w), 255)])
    elif k == 5: q = im.convert('RGB').quantize(50); q.save(f, 'GIF', transparency=3, interlace=R.randrange(2)); want = np.asarray(Image.open(f).convert('RGBA'))
    elif k == 6: im.convert('RGB').save(f, 'JPEG', quality=95, subsampling=0); want = np.asarray(Image.open(f).convert('RGBA')); near = 5
    elif k == 7: im.convert('RGB').save(f, 'TIFF'); check(L.load(name, 0) == 2, 'a TIFF is refused'); continue
    else:                                       # larger than fits
        w, h = R.choice(((2600, 300), (120, 2500), (2300, 2200))); src = noise(w, h); Image.fromarray(src, 'RGBA').save(f, 'PNG'); e = L.load(name, 0); t = min(1, 2000 / w, 2000 / h); check(e == 0 and abs(doc.w - w * t) < 2 and abs(doc.h - h * t) < 2 and max(doc.w, doc.h) == 2000, 'large', e, w, h, doc.w, doc.h)
        a = np.asarray(Image.fromarray(mult(src), 'RGBA').resize((doc.w, doc.h), Image.BOX)).astype(int); check(abs(a - layer())  .mean() < 11, 'large, how it looks', abs(a - layer()).mean()); continue
    e = L.load(name, 0); check(e == 0 and (doc.w, doc.h) == (w, h), 'load', k, e, (w, h), (doc.w, doc.h))
    if not e: b = mult(want); x = abs(b.astype(int) - layer()).max(); check(x <= near, 'points', k, x, (w, h))
    check(doc.n == 1 and not L.can_undo(), 'one layer')
    if k in (0, 1, 6):                          # and as a layer on another picture
        W, H = R.randrange(20, 300), R.randrange(20, 300); L.doc_new(W, H, 1, 255, 255, 255); check(L.load(name, 1) == 0 and doc.n == 2, 'as a layer'); a = layer(1); fits = w <= W and h <= H
        if fits: t = np.zeros((H, W, 4), int); x, y = (W - w) // 2, (H - h) // 2; t[y:y + h, x:x + w] = mult(want); check(abs(t - a).max() <= near, 'in the middle')
        check(L.undo() and doc.n == 1, 'a layer undone')
# ---- written
for i in range(rounds):
    w, h = R.randrange(1, 330), R.randrange(1, 240); L.doc_new(w, h, R.randrange(2), *N.integers(0, 256, 3).tolist()); n = R.randrange(1, 5)
    for j in range(n):
        if j: L.step_begin(); L.layer_add(f'L\xe9 <{j}> & "x"'.encode('latin1')); L.step_end()
        a = mult(noise(w, h)); y, x = R.randrange(h), R.randrange(w)
        if R.random() < .5: a[:y] = 0; a[:, x:] = 0
        elif R.random() < .3: a[:] = (9, 8, 7, 255)
        put(j, a); p = doc.p[doc.order[j]]; p.op = R.choice((255, 255, 128, 3)); p.mode = R.randrange(3); p.vis = R.random() < .8
    want = flat(); al = want[..., 3:]; k = R.randrange(3)
    if k == 0:
        check(L.save(name, 0) == 0, 'save'); im = Image.open(f); im.load(); a = np.asarray(im.convert('RGBA')).astype(float); check(im.size == (w, h) and im.mode == ('RGBA' if (np.round(al) < 255).any() else 'RGB'), 'PNG kind', im.mode, al.min()); check(abs(a[..., 3:] - al).max() <= 2 + n and abs(a[..., :3] * a[..., 3:] / 255 - want[..., :3]).max() <= 3 + n, 'PNG', abs(a[..., :3] * a[..., 3:] / 255 - want[..., :3]).max())
    elif k == 1: check(L.save(name, 1) == 0, 'save'); a = np.asarray(Image.open(f).convert('RGB')).astype(float); check(abs(a - (want[..., :3] + 255 - al)).max() <= 3 + n, 'BMP')
    else:
        check(L.save(name, 2) == 0, 'save'); z = zipfile.ZipFile(f); check(z.testzip() is None and z.namelist()[0] == 'mimetype' and z.read('mimetype') == b'image/openraster', 'ZIP'); im = np.asarray(Image.open(io.BytesIO(z.read('mergedimage.png'))).convert('RGBA')).astype(float); check(abs(im[..., :3] * im[..., 3:] / 255 - want[..., :3]).max() <= 3 + n, 'the picture as one'); t = Image.open(io.BytesIO(z.read('Thumbnails/thumbnail.png'))); check(max(t.size) <= 256, 'small one')
        root = ET.fromstring(z.read('stack.xml')); la = root.findall('.//layer'); check(len(la) == n + doc.paper and [x.get('name') for x in la[:n]] == [f'L\xe9 <{j}> & "x"' for j in range(n - 1, 0, -1)] + ['Layer 1'], 'names'); was = [(bytes(doc.p[doc.order[j]])[:24], layer(j)) for j in range(n)]; paper = (doc.paper, *doc.rgb) if doc.paper else (0,)
        for x in la: q = Image.open(io.BytesIO(z.read(x.get('src')))); q.load(); check(int(x.get('x')) + q.size[0] <= w and int(x.get('y')) + q.size[1] <= h, 'place')
        if R.random() < .5:                     # packed, as other programs do it, and in another order
            with zipfile.ZipFile(f + '2', 'w', zipfile.ZIP_DEFLATED) as o:
                for x in sorted(z.namelist(), key=lambda _: R.random()): o.writestr(x, z.read(x), compresslevel=R.choice((1, 9)) if len(z.read(x)) % 2 else 0)
            os.replace(f + '2', f)
        e = L.load(name, 0); check(e == 0 and doc.n == n and (doc.w, doc.h) == (w, h) and ((doc.paper, *doc.rgb) if doc.paper else (0,)) == paper, 'layers read', e, doc.n, n)
        for j in range(min(n, doc.n)): p, a = was[j]; q = bytes(doc.p[doc.order[j]])[:24]; check(p == q, 'about a layer', p, q); check((a == layer(j)).all(), 'a layer the same', abs(a.astype(int) - layer(j)).max())
# ---- damaged, and little memory: nothing may break
files = []
for x in ('PNG', 'GIF', 'JPEG', 'BMP'): b = io.BytesIO(); Image.fromarray(noise(90, 70), 'RGBA').convert('RGB').save(b, x); files.append(b.getvalue())
b = io.BytesIO(); Image.fromarray(noise(90, 70), 'RGBA').save(b, 'PNG'); files.append(b.getvalue()); L.doc_new(80, 90, 1, 1, 2, 3); put(0, mult(noise(80, 90))); L.save(name, 2); files.append(open(f, 'rb').read()); b = io.BytesIO()
with zipfile.ZipFile(b, 'w', zipfile.ZIP_DEFLATED) as o: z = zipfile.ZipFile(f); [o.writestr(x, z.read(x)) for x in z.namelist()]
files += [b.getvalue(), files[-1]]
for i in range(rounds * 12):
    b = bytearray(R.choice(files))
    for _ in range(R.randrange(1, 9)):
        j = R.randrange(len(b)) if R.random() < .5 else R.randrange(min(len(b), 200)) if R.random() < .5 else len(b) - 1 - R.randrange(min(len(b), 500)); b[j] = R.choice((0, 255, b[j] ^ 1 << R.randrange(8), R.randrange(256)))
    if R.random() < .3: b = b[:R.randrange(len(b))]
    open(f, 'wb').write(b); room.value = R.choice((100000000, 100000000, 1200000, 700000)); e = L.load(name, R.randrange(2)); check(0 <= e < 7, 'error', e); check(doc.n >= 1 and doc.w and doc.h and doc.cur < doc.n, 'still a picture'); a = np.zeros((doc.h, doc.w, 3), np.uint8); L.image(a.ctypes.data_as(vp)); L.undo()
    if i % 20 == 0: e = L.save(name, R.randrange(3)); check(e in (0, 3), 'save with little memory', e)
room.value = 100000000; print('files, seed', seed, '-', bad, 'wrong'); sys.exit(bad > 0)
