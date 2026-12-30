#!/usr/bin/env python3
"""files.py LIB FONTS DIR SEED [SECONDS] - what is written is read again just the same; damaged files do no harm.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, random, sys, time, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc
D = Doc(sys.argv[1], sys.argv[2]); T = sys.argv[3]; seed = int(sys.argv[4]); R = random.Random(seed); end = time.time() + float(sys.argv[5] if len(sys.argv) > 5 else 10); n = hurt = 0
os.makedirs(T, exist_ok=True)
def show(a, b):
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            for k, (u, v) in enumerate(zip(x, y)):
                if u != v:
                    if k == 1: j = next(j for j, (q, w) in enumerate(zip(u, v)) if q != w); return f'paragraph {i}, look {j}: {u[j]} {v[j]} in {x[0][max(0, j - 9):j + 9]!r}'
                    if k == 2: return f'paragraph {i}: ' + ', '.join(f'{q}: {u[q]} {v[q]}' for q in u if u[q] != v[q])
                    return f'paragraph {i}, {["text", "", "", "end"][k]}: {u!r} {v!r}'[:600]
    return f'{len(a)} and {len(b)} paragraphs'
while time.time() < end:
    D.random(R, R.randrange(1, 60)); a = D.paras(); pa = D.paper(); n += 1; fs = {k: f'{T}/f{seed}.{k}' for k in ('rtf', 'docx', 'txt', 'pdf')}
    for k, f in fs.items():
        if D.save(f, k): sys.exit(f'BAD {seed} {k}: not saved')
    z = zipfile.ZipFile(fs['docx']); assert z.testzip() is None
    import xml.dom.minidom as X
    if n < 4: [X.parseString(z.read(q)) for q in z.namelist()]
    for k in ('rtf', 'docx'):
        e = D.load(fs[k]); b = D.paras()
        # the look at the end of a paragraph that has text is that of its last character
        c = [(t, l, p, l[-1] if l else e_) for t, l, p, e_ in a]; d = [(t, l, p, l[-1] if l else e_) for t, l, p, e_ in b]
        if e or c != d: sys.exit(f'BAD {seed} {k} {e}: {show(c, d)}')
        if D.paper() != pa: sys.exit(f'BAD {seed} {k}: {pa} {D.paper()}')
        if D.L.t_lost(): sys.exit(f'BAD {seed} {k}: lost')
    e = D.load(fs['txt']); b = '\n'.join(p[0] for p in D.paras()); q = open(fs['txt'], 'rb').read().decode('cp1252').replace('\r\n', '\n')
    if e or b + '\n' != q: sys.exit(f'BAD {seed} txt')
    for k in ('rtf', 'docx'):                   # damaged
        for _ in range(6):
            x = bytearray(open(fs[k], 'rb').read())
            for _ in range(R.randrange(1, 9)): x[R.randrange(len(x))] = R.randrange(256)
            if R.random() < .3: del x[R.randrange(len(x)):]
            open(f'{T}/bad{seed}', 'wb').write(x); hurt += D.load(f'{T}/bad{seed}') != 0
print(f'files, seed {seed}: {n} documents the same after RTF, .docx and text; {n * 12} damaged ones did no harm ({hurt} refused)')
