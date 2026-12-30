#!/usr/bin/env python3
"""fuzz.py HOST DIR SEED COUNT - damaged files, with a HOST that checks its memory: no crash, and no end that does not come
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import glob, os, random, subprocess, sys
host, d, seed, count = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]); R = random.Random(seed); bad = 0
files = sorted(f for f in glob.glob(d + '/*.*') if f.rsplit('.')[-1] in ('mod', 's3m', 'wav', 'mid', 'rmi', 'mus', 'cmf', 'dro', 'vgm', 'imf', 'wlf') and not os.path.basename(f).startswith(('z', 'n')))
kinds = {}
for f in files: kinds.setdefault(f.rsplit('.')[-1], []).append(f)
for i in range(count):
    e = R.choice(list(kinds)); b = bytearray(open(R.choice(kinds[e]), 'rb').read()); head = min(len(b), R.choice([40, 200, 1200, len(b)]))
    for _ in range(R.choice([1, 2, 5, 30])):
        k = R.randrange(head); b[k] = R.choice([0, 255, 127, 128, R.randrange(256), b[k] ^ 1 << R.randrange(8)])
    if R.random() < .3: del b[R.randrange(len(b)):]
    f = f'{d}/z{seed}.{e}'; open(f, 'wb').write(b)
    try: r = subprocess.run([host, f, f + '.out', '20'] + ([str(R.randrange(40000))] if R.random() < .3 else []), capture_output=True, timeout=20); why = '' if r.returncode in (0, 2, 3, 4) and not r.stderr else r.stderr.decode('latin1')[:600]
    except subprocess.TimeoutExpired: why = 'takes too long'
    if why: bad += 1; os.replace(f, f'{d}/zbad{seed}_{i}.{e}'); print('BAD', f'{d}/zbad{seed}_{i}.{e}', why)
    if bad > 5: break
print('seed', seed, ':', i + 1, 'files', bad, 'wrong'); sys.exit(bad > 0)
