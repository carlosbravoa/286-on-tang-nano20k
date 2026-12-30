#!/usr/bin/env python3
"""imports.py SYSTEM_DIRECTORY PROGRAM... - is every function that the programs import in that Windows?  Early versions of 3.1 lack some.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, struct, sys
def entries(p):
    d = open(p, 'rb').read(); ne = struct.unpack_from('<H', d, 0x3c)[0]; at = ne + struct.unpack_from('<H', d, ne + 4)[0]; have = set(); i = 1
    while d[at]:
        n, kind = d[at], d[at + 1]; at += 2
        for _ in range(n):
            if kind: have.add(i); at += 6 if kind == 255 else 3
            i += 1
    return have
def imports(p):
    d = open(p, 'rb').read(); ne = struct.unpack_from('<H', d, 0x3c)[0]; h = lambda o: struct.unpack_from('<H', d, ne + o)[0]; out = set(); names = {}
    mods = []
    for i in range(h(0x1e)):
        o = ne + h(0x2a) + h(h(0x28) + 2 * i); mods.append(d[o + 1:o + 1 + d[o]].decode())
    for s in range(h(0x1c)):
        off, size, flags, _ = struct.unpack_from('<4H', d, ne + h(0x22) + 8 * s)
        if not flags & 0x100: continue
        o = (off << h(0x32)) + (size or 65536); n = struct.unpack_from('<H', d, o)[0]
        for k in range(n):
            _, kind, _, a, b = struct.unpack_from('<BBHHH', d, o + 2 + 8 * k)
            if kind & 3 == 1: out.add((mods[a - 1], b))
            if kind & 3 == 2: q = ne + h(0x2a) + b; out.add((mods[a - 1], d[q + 1:q + 1 + d[q]].decode()))
    return out
system = {f.upper(): f for f in os.listdir(sys.argv[1])}; bad = 0; known = {}
for p in sys.argv[2:]:
    for m, o in sorted(imports(p), key=str):
        f = next((system[n] for n in (['KRNL286.EXE'] if m == 'KERNEL' else [m + '.EXE', m + '.DLL', m + '.DRV']) if n in system), None)
        if not f or type(o) is str: print(p, 'imports', m, o, '- not checked'); continue
        if f not in known: known[f] = entries(os.path.join(sys.argv[1], f))
        if o not in known[f]: print(p, 'imports', m, o, '- NOT THERE'); bad = 1
print('FAILED' if bad else 'ok'); sys.exit(bad)
