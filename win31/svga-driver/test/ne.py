# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""Minimal reader of 16-bit NE files (Windows 3.x)."""
import struct
class NE:
    def __init__(s, path):
        d = s.d = open(path, 'rb').read()
        h = s.h = struct.unpack_from('<I', d, 0x3c)[0]
        assert d[h:h+2] == b'NE'
        w = lambda o: struct.unpack_from('<H', d, h + o)[0]
        s.entry, s.entrylen, s.flags, s.autods = w(4), w(6), w(12), w(14)
        s.heap, s.ip, s.cs = w(16), w(20), w(22)
        s.nseg, s.nmod = w(28), w(30)
        segt, rest, modt, impt, s.align = w(34), w(38), w(40), w(42), w(50)
        s.nonres, s.nonreslen = struct.unpack_from('<I', d, h + 44)[0], w(32)
        s.segs = []
        for i in range(s.nseg):
            off, ln, fl, mn = struct.unpack_from('<4H', d, h + segt + 8 * i)
            pos = off << s.align; ln = ln or (0x10000 if off else 0); mn = mn or 0x10000
            rel = []
            if fl & 0x100:
                n = struct.unpack_from('<H', d, pos + ln)[0]
                rel = [struct.unpack_from('<BBHHH', d, pos + ln + 2 + 8 * k) for k in range(n)]
            s.segs.append(dict(data=d[pos:pos + ln], flags=fl, min=mn, rel=rel))
        s.mods = []
        for i in range(s.nmod):
            o = struct.unpack_from('<H', d, h + modt + 2 * i)[0]
            p = h + impt + o; s.mods.append(d[p + 1:p + 1 + d[p]].decode())
        s.imp = h + impt
        s.ents = {}; p = h + s.entry; o = 1
        while d[p]:
            n, t = d[p], d[p + 1]; p += 2
            for _ in range(n):
                if t == 0: pass
                elif t == 255: s.ents[o] = (d[p + 3], struct.unpack_from('<H', d, p + 4)[0], d[p]); p += 6
                else: s.ents[o] = (t, struct.unpack_from('<H', d, p + 1)[0], d[p]); p += 3
                o += 1
        s.names = {}
        for p in (h + rest, s.nonres):
            first = True
            while d[p]:
                n = d[p]; nm = d[p + 1:p + 1 + n].decode('latin1'); od = struct.unpack_from('<H', d, p + 1 + n)[0]
                if not first: s.names[nm] = od
                elif p != h + rest: s.desc = nm
                else: s.modname = nm
                first = False; p += n + 3
    def impname(s, o):
        p = s.imp + o; return s.d[p + 1:p + 1 + s.d[p]].decode()
if __name__ == '__main__':
    import sys
    n = NE(sys.argv[1]); print(n.modname, '|', n.desc, 'flags %x autods %d heap %x entry %d:%x' % (n.flags, n.autods, n.heap, n.cs, n.ip))
    imps = {}
    for i, g in enumerate(n.segs):
        print(i + 1, 'len %x min %x flags %x rel %d' % (len(g['data']), g['min'], g['flags'], len(g['rel'])))
        for t, f, o, a, b in g['rel']:
            if f & 3 in (1, 2): imps.setdefault((n.mods[a - 1], b if f & 3 == 1 else n.impname(b)), set()).add(t)
    print(imps); print({k: n.ents.get(v) for k, v in n.names.items()})
