#!/usr/bin/env python3
"""office.py LIB FONTS DIR SEED [N] - LibreOffice reads our files as we do, and we read what it writes; the PDF has the same text and pages.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import glob, os, random, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc
D = Doc(sys.argv[1], sys.argv[2]); T = sys.argv[3]; seed = int(sys.argv[4]); R = random.Random(seed); N = int(sys.argv[5] if len(sys.argv) > 5 else 6)
for d in ('a', 'b', 'c', 'pdf'): os.makedirs(f'{T}/{d}', exist_ok=True); [os.remove(f) for f in glob.glob(f'{T}/{d}/*.*')]
def office(to, out, *files): subprocess.run(['soffice', f'-env:UserInstallation=file://{T}/profile', '--headless', '--convert-to', to, '--outdir', f'{T}/{out}', *files], check=True, capture_output=True, timeout=150)
docs = []; cnt = {}
for i in range(N):
    D.random(R, 25, simple=True); docs.append((D.paras(), D.paper(), len(D.pages())))
    for k in ('rtf', 'docx', 'pdf'): D.save(f'{T}/a/{i}{k[0]}.{k}', k)
office('docx', 'b', *glob.glob(f'{T}/a/*r.rtf'), *glob.glob(f'{T}/a/*d.docx')); office('rtf', 'c', *glob.glob(f'{T}/a/*r.rtf'), *glob.glob(f'{T}/a/*d.docx')); office('pdf', 'pdf', *glob.glob(f'{T}/a/*d.docx'))
def bad(what, *a):
    cnt[what] = cnt.get(what, 0) + 1
    if cnt[what] < 3: print('BAD', seed, what, *a)
for i, (a, pa, np) in enumerate(docs):
    for f in (f'b/{i}r.docx', f'b/{i}d.docx', f'c/{i}r.rtf', f'c/{i}d.rtf'):
        e = D.load(f'{T}/{f}'); b = D.paras(); q = D.paper()
        if e or [p[0] for p in a] != [p[0] for p in b]: bad('text', f, e, next(((x[0], y[0]) for x, y in zip(a, b) if x[0] != y[0]), (len(a), len(b)))); continue
        if [abs(x - y) > 2 for x, y in zip(q[0], pa[0])].count(True) and not (pa[1] or pa[2]): bad('paper', f, q, pa)
        if (q[1], q[2]) != (pa[1], pa[2]): bad('header', f, q[1:], pa[1:])
        for n, (x, y) in enumerate(zip(a, b)):
            for u, v, c in zip(x[1], y[1], x[0]):
                if u != v and not (c in ' ' and u[:2] == v[:2]): bad('look', f, n, repr(c), u, v); break
            for k in x[2]:
                g, h = x[2][k], y[2][k]
                if k == 'tabs': g = sorted(g); h = sorted(h)
                if k in ('left', 'right', 'first', 'before', 'after', 'line') and abs(g - h) <= 2: continue
                if k == 'flags' and x[2]['style'] and 'r.' in f: g &= 1; h &= 1            # LibreOffice keeps its headings with what follows
                if g != h: bad(k, f, n, g, h, x[2])
    # the PDF against that of LibreOffice
    t = [re.sub(r'\s+', ' ', subprocess.run(['pdftotext', '-raw', f'{T}/{f}', '-'], capture_output=True, text=True).stdout).strip() for f in (f'a/{i}p.pdf', f'pdf/{i}d.pdf')]; c = [int(re.search(r'Pages:\s+(\d+)', subprocess.run(['pdfinfo', f'{T}/{f}'], capture_output=True, text=True).stdout).group(1)) for f in (f'a/{i}p.pdf', f'pdf/{i}d.pdf')]
    full = re.sub(r'\s+', '', ''.join(p[0] for p in a)); mine = re.sub(r'\s+', '', t[0])
    if not (pa[1] or pa[2] or any(p[2]['list'] for p in a)) and full != mine: bad('pdf text', i, len(full), len(mine))
    if c[0] != np or c[0] != c[1]: bad('pdf pages', i, c, np)
print(f'office, seed {seed}: {N} documents,', 'all right' if not cnt else cnt)
