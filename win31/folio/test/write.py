#!/usr/bin/env python3
"""write.py LIB FONTS DIR - files of Write in DIR, with what LibreOffice reads in them in NAME.txt; and the same files damaged.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import glob, os, random, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from model import Doc
D = Doc(sys.argv[1], sys.argv[2]); T = sys.argv[3]; R = random.Random(1); same = n = 0; Z = lambda s: re.sub(r'[\s\0-\x1f�▯]+', '', s)
for f in sorted(glob.glob(T + '/*.WRI')):
    e = D.load(f); t = Z(''.join(p[0] for p in D.paras())); q = Z(open(f[:-3] + 'txt', encoding='utf-8-sig').read()); n += 1; same += not e and t == q
    if e or t != q: print('BAD', f, e, len(t), len(q))
    for _ in range(20):
        x = bytearray(open(f, 'rb').read())
        for _ in range(R.randrange(1, 40)): x[R.choice([R.randrange(128), R.randrange(len(x)), R.randrange(len(x))])] = R.randrange(256)
        open(T + '/bad', 'wb').write(x); D.load(T + '/bad')
print(f'write: {same} of {n} the same; damaged ones did no harm')
