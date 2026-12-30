#!/usr/bin/env python3
"""fuzz.py HOST DIR SEED COUNT - damaged files: nothing may be read or written where it should not (HOST built with -fsanitize).
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import glob, os, random, subprocess, sys
host, d, seed, count = os.path.abspath(sys.argv[1]), sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); r = random.Random(seed); bad = 0
src = sorted(f for f in glob.glob(d + '/*') if f.endswith(('.jpg', '.png', '.gif', '.bmp')) and os.path.getsize(f) < 40000); w = f'{d}/fuzz{seed}'; os.makedirs(w, exist_ok=True)
for n in range(0, count, 40):
    names = []
    for i in range(40):
        f = r.choice(src); b = bytearray(open(f, 'rb').read())
        for _ in range(r.choice((1, 1, 2, 5, 30))):
            k = r.randrange(6); p = r.randrange(len(b)) if r.random() < .5 else r.randrange(min(len(b), 700))
            if k < 2: b[p] = r.randrange(256)
            elif k == 2: b[p] ^= 1 << r.randrange(8)
            elif k == 3: b[p] = r.choice((0, 255, 127, 128, 1))
            elif k == 4: del b[p:p + r.randrange(1, 40)]
            else: b[p:p] = bytes(r.randrange(256) for _ in range(r.randrange(1, 20)))
            if len(b) < 10: break
        if r.random() < .15: del b[r.randrange(10, max(11, len(b))):]
        o = f'{w}/{i}{f[-4:]}'; open(o, 'wb').write(b); names.append(o)
    opt = r.choice((['-f'], ['-b', '64x48'], ['-b', '20x400'], ['-m', '700000'], ['-m', '90000']))
    try: q = subprocess.run([host, '-q', *opt, *names], capture_output=True, text=True, timeout=60, env={**os.environ, 'UBSAN_OPTIONS': 'halt_on_error=1'}); e = q.returncode
    except subprocess.TimeoutExpired: e = 'too slow'
    if e:
        bad += 1; keep = f'{w}/bad{n}'; os.makedirs(keep, exist_ok=True)
        for o in names: os.replace(o, keep + '/' + os.path.basename(o))
        print('BAD', opt, keep, e, '' if e == 'too slow' else '\n'.join(q.stderr.split('\n')[:12]))
        if bad > 2: break
print('seed', seed, ':', count, 'files', bad, 'wrong'); sys.exit(bad > 0)
