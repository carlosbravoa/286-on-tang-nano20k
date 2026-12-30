"""model.py - the document engine as the tests use it.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import ctypes as C, random, struct
u32, u16 = C.c_uint32, C.c_uint16; FMT = '<hhhHHHBBBBBB8H'
class Doc:
    def __init__(s, lib, fonts):
        s.L = L = C.CDLL(lib); L.t_insert.argtypes = [u32, C.c_char_p, u32, u32]; L.t_look.argtypes = [u32] * 4; L.t_fonts(fonts.encode()); L.t_fontname.restype = C.c_char_p; L.t_colour.restype = u32; L.t_colour_of.argtypes = [u32]; L.t_start()
    def load(s, f): return s.L.t_load(str(f).encode())
    def save(s, f, kind): return s.L.t_save(str(f).encode(), 'rtf docx txt md pdf'.split().index(kind))
    def paras(s):                               # text, a look for each character with names in place of numbers, properties, the look at its end
        o = []; T = (C.c_uint8 * 16100)(); K = (u32 * 16100)(); P = (C.c_uint8 * 34)(); e = u32()
        for p in range(s.L.t_count()):
            n = s.L.t_para(p, T, K, P, C.byref(e)); assert n < 0xFFFE, (p, n); o.append((bytes(T[:n]).decode('cp1252', 'replace'), [s.look(v) for v in K[:n]], s.props(bytes(P)), s.look(e.value)))
        return o
    def look(s, v): return s.L.t_fontname(v & 255).decode('cp1252'), v >> 8 & 255, v >> 16 & 255, s.L.t_colour(v >> 24) if v >> 24 else 0
    def props(s, b): v = struct.unpack(FMT, b); return dict(left=v[0], right=v[1], first=v[2], before=v[3], after=v[4], line=v[5], align=v[6], style=v[7], list=v[8], level=v[9], flags=v[10], tabs=list(v[12:12 + v[11]]))
    def paper(s): v = (u16 * 6)(); a = C.create_string_buffer(100); b = C.create_string_buffer(100); s.L.t_paper(v, a, b); return list(v), a.value.decode('cp1252'), b.value.decode('cp1252')
    def paper_to(s, v, a, b): s.L.t_paper_to((u16 * 6)(*v), a.encode('cp1252'), b.encode('cp1252'))
    def pages(s): o = (u16 * 9000)(); n = s.L.t_pages(o, -1); return [(o[i * 2], o[i * 2 + 1]) for i in range(n)]
    def random(s, R, n=30, simple=False):
        L = s.L; L.t_start(); words = 'casa el de «niño» “quoted” 5€ café—bar well-known a{b}c \\back & <tag> "x" extraordinariamente ¿qué? 100% año it’s • done.'.split(); ps = []; nf = 3
        for _ in range(n): ps.append(' '.join(R.choices(words, k=R.choice([0, 1, 5, 30, 90]))) + ('' if R.random() < .8 or simple else '\t' + R.choice(words) + '\x0b' + R.choice(words)))
        t = '\r'.join(ps).encode('cp1252'); L.t_step(0, 0); L.t_insert(0, t, len(t), 24 << 8); cols = [L.t_colour_of(c) for c in (0x0000FF, 0x00FF00, 0x123456)]
        for p, x in enumerate(ps):
            m = len(x)
            for _ in range(R.randrange(4) if m else 0):
                a, b = sorted((R.randrange(m + 1), R.randrange(m + 1))); v = R.randrange(nf) | R.choice([16, 20, 24, 23, 60]) << 8 | R.choice([0, 1, 2, 3, 4, 8, 16, 32, 5]) << 16 | R.choice([0, 0] + cols) << 24
                if a < b: L.t_look(p << 16 | a, p << 16 | b, 0xFFFFFFFF, v)
            left = R.choice([0, 0, 0, 720, 1000]); li = R.choice([0, 0, 0, 1, 2]); first = -360 if li else R.choice([0, 0, 720, -360]); left = 720 if li else left; first = max(first, -left); tabs = sorted(R.sample(range(200, 8000), R.choice([0, 0, 1, 3])))
            L.t_set(p, struct.pack(FMT, left, R.choice([0, 0, 500]), first, R.choice([0, 0, 240]), R.choice([0, 120]), R.choice([240, 240, 360, 276]), R.randrange(4), R.choice([0] * 6 + [1, 2, 3, 4]), li, 0, R.choice([0] * 9 + [1, 2, 3]) if p else 0, len(tabs), *[v | R.randrange(3) << 14 for v in tabs], *[0] * (8 - len(tabs))))
        s.paper_to(R.choice([[11906, 16838, 1440, 1440, 1440, 1440], [12240, 15840, 1000, 1200, 1400, 1300], [16838, 11906, 1440, 1440, 1440, 1440]]), R.choice(['', 'Left&cMiddle & co&rPage &p of &n'.replace(' & ', ' && ')]), R.choice(['', '&c&p', '&r&p', '&cniño']))
