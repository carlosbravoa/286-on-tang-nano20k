#!/usr/bin/env python3
"""test16.py IRIS.EXE IRIS.map HOST [-p] [-bWxH] FILE... - the 286 code of the readers in the program itself, run in a 286 in
protected mode: the same points as the build for Linux?  -p: where the clocks go (clocks of this board, roughly).
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import collections, os, re, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../svga-driver/test'))
import win286
from win286 import *

class Cpu(CPU):
    left = 8000000
    def fakes(s): s.sizes = {}; s.file = b''; s.pos = 0
    def i_KERNEL_169(s, n=2): s.p(dx=s.left >> 16); return s.left & 0xFFFF
    def i_KERNEL_15(s, n=6):
        z = s.arg(0) | s.arg(1) << 16; sel = s.free.pop() if 0 else s.alloc(z, b'\xA5' * z); s.sizes[sel] = z; s.left -= z; return sel
    def i_KERNEL_18(s, n=2): s.p(dx=s.arg(0)); return 0
    def i_KERNEL_21(s, n=2): s.p(dx=s.arg(0)); return s.arg(0)
    def i_KERNEL_19(s, n=2): return 0
    def i_KERNEL_17(s, n=2):
        a = s.arg(0); b, z, c = s.seg[a]; s.left += z; pages = (max(z, 1) + 0xFFF) & ~0xFFF; s.u.mem_unmap(b + z - pages, pages); s.setdesc(a, 0xFF000000, 0, False); return 0
    def i_KERNEL_82(s, n=8):
        z = s.arg(0); d = s.file[s.pos:s.pos + z]; s.write(s.arg(2), s.arg(1), d); s.pos += len(d); return len(d)
    def i_KERNEL_84(s, n=8): s.pos = s.arg(1) | s.arg(2) << 16; s.p(dx=s.pos >> 16); return s.pos & 0xFFFF
    def i_USER_109(s, n=12): return 0

class Iris:
    def __init__(d, exe, mp):
        c = d.c = Cpu(); c.fakes(); m = d.m = win286.Driver(c, exe); d.ds = m.ds; d.sym = {}; d.code = []
        for g, o, f, n in re.findall(r'(?m)^(\d{4}):([0-9a-f]{4})([*+s ]*)\s+(\S+)$', open(mp).read()):
            d.sym[n] = (int(g), int(o, 16))
            if g == '0001': d.code.append((int(o, 16), n))
        d.code.sort(); c.stack = d.ds; d.cs = m.sels[0]
        z = c.seg[d.ds][1]; d.sp = (z - 0x400 - 16) & ~1
        c.write(d.ds, 0x0A, struct.pack('<HHH', z - 0x400 - 10000, d.sp, d.sp))
        d.put('_held', struct.pack('<HH', 0, c.alloc(3000))); d.put('_cw', b'\0\2')
        d.fail_ = d.sym['fail_'][1]; d.failed = 0
        c.u.hook_add(UC_HOOK_CODE, d.on_fail, None, c.seg[d.cs][0] + d.fail_, c.seg[d.cs][0] + d.fail_)
        m.sym = lambda sg, ip: d.name(ip) if sg == 1 else f'{sg}:{ip:x}'
    def name(d, ip):
        b = [x for x in d.code if x[0] <= ip]; return f'{ip:04x} ({b[-1][1]}+{ip - b[-1][0]:x})' if b else hex(ip)
    def on_fail(d, u, a, s, x): d.failed = d.c.g('ax'); d.c.finished = True; u.emu_stop()
    def put(d, n, b): d.c.write(d.ds, d.sym[n][1], b)
    def get(d, n, k): return d.c.read(d.ds, d.sym[n][1], k)
    def word(d, n): return struct.unpack('<H', d.get(n, 2))[0]
    def run(d, n, **k):
        d.failed = 0
        try: d.c.call(d.cs, d.sym[n][1], regs=dict(ds=d.ds, **k), sp=d.sp)
        except Fault:
            if not d.failed: raise
        return d.failed
    def row(d, y):
        w, h, st, rpb, nb = struct.unpack('<5H', d.get('_pic', 10)); o, s = struct.unpack_from('<HH', d.get('_pic', 10 + 4 * nb), 10 + 4 * (y // rpb)); return s, o + y % rpb * st
    def picture(d, data, box, full, left):
        c = d.c; d.run('give_all_') if '' else None; c.left = left; c.file = data; c.pos = 0; b = d.sym['_in_buf'][1]
        n = d.word('_nheld'); held = struct.unpack('<HH', d.get('_held', 4))[1]
        for i in range(n): h = c.w(held, 2 * i); c.p(ss=d.ds, sp=0x100); b_, z, _ = c.seg[h]; pg = (max(z, 1) + 0xFFF) & ~0xFFF; c.u.mem_unmap(b_ + z - pg, pg); c.setdesc(h, 0xFF000000, 0, False)
        for k, v in (('_nheld', 0), ('_box_w', box[0]), ('_box_h', box[1]), ('_in_past', 0), ('_in_ptr', b), ('_in_end', b), ('_cur', 1), ('_loading', 0), ('_cw', box[0])): d.put(k, struct.pack('<H', v))
        d.put('_full_size', bytes([full])); d.put('_in_size', struct.pack('<I', len(data))); d.put('_in_done', bytes(4)); d.put('_pic', bytes(10))
        e = d.run('read_picture_')
        if e: return e, None, None
        w, h = struct.unpack('<HH', d.get('_pic', 4)); a = b''.join(c.read(*d.row(y), w * 3) for y in range(h))
        e = d.run('make_palette_', ax=236) or d.run('map_begin_')
        if e: return e, None, None
        out = c.alloc(w); q = []; pal = None
        for y in range(h):
            s, o = d.row(y); d.run('map_row_', ax=o, dx=s, cx=out, bx=0, si=w) if 0 else d.map_row(o, s, out, w)
            pal = pal or d.get('_pal', 768); q.append(b''.join(pal[3 * i:3 * i + 3] for i in c.read(out, 0, w)))
        return 0, (w, h, a), b''.join(q)
    def map_row(d, o, s, out, w):           # far pointers in DX:AX and CX:BX, the rest on the stack
        d.c.write(d.ds, d.sp - 2, struct.pack('<H', w)); sp = d.sp - 2; d.failed = 0; c = d.c; k = c.g
        # as call(), but the routine takes its word from the stack
        c.write(d.ds, sp - 4, struct.pack('<HH', 0, c.stub)); c.p(ss=d.ds, sp=sp - 4, bp=0, si=0, di=0, ds=d.ds, ax=o, dx=s, bx=0, cx=out, cs=d.cs); c.err = None; c.finished = False
        try: c.u.emu_start(d.sym['map_row_'][1], 0xFFFFFFF0)
        except UcError as e: c.err = c.err or f'{e} at {c.where(c.g("cs"), c.g("ip"))}'
        if c.err: raise Fault(c.err)

COST = dict(les=20, lds=20, lcall=26, retf=22, call=8, ret=8, mul=14, imul=14, div=29, idiv=31, cwd=2, xchg=3, leave=4, enter=12)
def clocks(i):
    m = i.mnemonic.split()[-1]; o = i.op_str; mem = '[' in o
    if m in COST: c = COST[m]
    elif m[0] == 'j': c = 4                 # about half of them are taken
    elif m in ('shl', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr', 'sal'): n = o.split(',')[-1].strip(); c = (2 if n == '1' or ',' not in o else 7 + (int(n, 0) if n[0].isdigit() else 4)) + (3 if mem else 0)
    elif m in ('push', 'pop'): c = 2 + (3 if mem else 0) + (17 if m == 'pop' and o in ('ds', 'es', 'ss') else 0)
    elif m == 'mov' and re.match(r'(ds|es|ss), ', o): c = 17
    elif m == 'mov': c = 2 if not mem else 3 if o.split(',')[0].count('[') else 4
    elif m == 'lea': c = 4
    elif m[:4] in ('movs', 'stos', 'lods', 'cmps', 'scas'): c = 5
    else: c = 5 if mem else 2
    if re.search(r', (0x)?[0-9a-f]{3,}$', o): c += 1
    return c

if __name__ == '__main__':
    exe, mp, host = sys.argv[1:4]; a = sys.argv[4:]; prof = '-p' in a; a = [x for x in a if x != '-p']; box = [640, 480]; full = 1
    if a[0][:2] == '-b': box = [int(x) for x in a.pop(0)[2:].split('x')]; full = 0
    d = Iris(exe, mp); bad = 0; tmp = tempfile.mkdtemp()
    if prof:
        n = collections.Counter(); info = {}
        base = d.c.seg[d.cs][0]
        def blk(u, ad, size, x): n[(ad, size)] += 1
        d.c.u.hook_add(UC_HOOK_BLOCK, blk)
    import time; t0 = time.time(); most = float(os.environ.get('SECONDS16', 1e9)); ran = 0
    for f in a:
        if time.time() - t0 > most: break
        ran += 1
        if prof: n.clear()
        try: e, p, q = d.picture(open(f, 'rb').read(), box, full, 6200000)
        except Fault as x: print('BAD', f, x); bad += 1; d = Iris(exe, mp); continue
        o = [tmp + '/a', tmp + '/b']; r = subprocess.run([host, *(['-f'] if full else ['-b', '%dx%d' % tuple(box)]), '-m', '6000000', f, *o], capture_output=True)
        if e or r.returncode:
            if e != r.returncode: bad += 1; print('BAD', f, 'error', e, 'on Linux', r.returncode)
            continue
        h, w = [open(x, 'rb').read() for x in o]; head = b'P6 %d %d 255\n' % p[:2]
        if h != head + p[2]: bad += 1; k = [i for i in range(len(p[2])) if h[len(head) + i:len(head) + i + 1] != p[2][i:i + 1]]; print('BAD', f, p[:2], len(k), 'points differ, first', k[:3], h[len(head) + k[0]] if k else '', p[2][k[0]] if k else '')
        elif w != head + q: bad += 1; print('BAD', f, 'the 256 colours differ')
        if prof:
            by = collections.Counter(); ins = collections.Counter(); k = 0
            for (ad, size), t in n.items():
                if (ad, size) not in info:
                    info[ad, size] = [(i.address, clocks(i)) for i in d.c.md.disasm(bytes(d.c.u.mem_read(ad, size)), ad)]
                for ia, c in info[ad, size]: k += t; nm = d.name(ia - base).split('(')[-1].split('+')[0] if 0 <= ia - base < 65536 else 'other'; by[nm] += t * c; ins[ia] += t * c
            tot = sum(by.values()); print(f'{os.path.basename(f)}: {p[0]}x{p[1]}, {k/1e6:.1f} M instructions, {tot/1e6:.1f} M clocks = {tot/25.3e6:.1f} s'); print('  ', ', '.join(f'{x} {100*y/tot:.0f}%' for x, y in by.most_common(14)))
    print(ran, 'of', len(a), 'files,', bad, 'wrong'); sys.exit(bad > 0)
