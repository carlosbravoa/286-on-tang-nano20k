#!/usr/bin/env python3
"""test16.py LYRA.EXE LYRA.map HOST [-p] FILE... - the 286 code of the players in the program itself, run in a 286 in protected
mode: the same sound, and the same for the AdLib, as the build for Linux?  -p: the clocks of this board that it takes, roughly.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import collections, concurrent.futures, importlib.util, os, re, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, os.path.join(here, '../../svga-driver/test'))
import win286
from win286 import *
spec = importlib.util.spec_from_file_location('iris16', os.path.join(here, '../../iris/test/test16.py')); iris16 = importlib.util.module_from_spec(spec); spec.loader.exec_module(iris16); clocks = iris16.clocks
FILL = 12                                       # buffers of 2048 that are compared, and as many after a jump

class Cpu(CPU):
    left = 6000000
    def big(s, z, fill):                        # selectors 8 apart, and nothing after the end
        n = max(1, (z + 0xFFFF) >> 16); pages = (max(z, 1) + 0xFFF) & ~0xFFF; b = s.next; s.next += (pages + 0x1FFFF) & ~0xFFFF; s.u.mem_map(b, pages); b += pages - z
        if fill: s.u.mem_write(b, bytes([fill]) * z)
        sel = s.newsel(n)
        for i in range(n): s.setdesc(sel + 8 * i, b + (i << 16), min(z - (i << 16), 65536), False)
        return sel
    def i_KERNEL_169(s, n=2): s.p(dx=s.left >> 16); return s.left & 0xFFFF
    def i_KERNEL_15(s, n=6): z = s.arg(0) | s.arg(1) << 16; s.left -= z; return s.big(z, 0 if s.arg(2) & 0x40 else 0xA5)
    def i_KERNEL_18(s, n=2): s.p(dx=s.arg(0)); return 0
    def i_KERNEL_82(s, n=8): z = s.arg(0); d = s.file[s.pos:s.pos + z]; s.write(s.arg(2), s.arg(1), d); s.pos += len(d); return len(d)
    def i_KERNEL_84(s, n=8): s.pos = s.arg(1) | s.arg(2) << 16; s.p(dx=s.pos >> 16); return s.pos & 0xFFFF

class Lyra:
    def __init__(d, exe, mp, data):
        c = d.c = Cpu(); c.file = data; c.pos = 0; m = d.m = win286.Driver(c, exe); d.ds = m.ds; d.sym = {}; d.code = []; d.count = None
        for g, o, n in re.findall(r'(?m)^(\d{4}):([0-9a-f]{4})[*+s ]*\s+(\S+)$', open(mp).read()):
            d.sym[n] = int(o, 16)
            if g == '0001': d.code.append((int(o, 16), n))
        d.code.sort(); c.stack = d.ds; d.cs = m.sels[0]; z = c.seg[d.ds][1]; d.sp = (z - 0x400 - 16) & ~1; c.write(d.ds, 0x0A, struct.pack('<HHH', z - 0x400 - 10000, d.sp, d.sp))
        bank = c.big(6300, 0); c.write(bank, 0, open(os.path.join(here, '../gm.op2'), 'rb').read()); d.put('_gm_bank', struct.pack('<HH', 0, bank)); d.put('_in_size', struct.pack('<I', len(data)))
        m.sym = lambda sg, ip: d.name(ip) if sg == 1 else f'{sg}:{ip:x}'
    def name(d, ip): b = [x for x in d.code if x[0] <= ip]; return f'{ip:04x} ({b[-1][1]}+{ip - b[-1][0]:x})' if b else hex(ip)
    def put(d, n, b): d.c.write(d.ds, d.sym[n], b)
    def get(d, n, k): return d.c.read(d.ds, d.sym[n], k)
    def run(d, at, **k): d.c.call(d.cs, d.sym[at] if isinstance(at, str) else at, regs=dict(ds=d.ds, **k), sp=d.sp - 16); return d.c.g('ax')
    def watch(d):                               # counts what each block of code takes
        d.count = collections.Counter(); base = d.c.seg[d.cs][0]; d.c.u.hook_add(UC_HOOK_BLOCK, lambda u, a, z, x: d.count.update([(a - base, z)]))
    def spent(d):
        by = collections.Counter()
        for (a, z), t in d.count.items(): by[d.name(a).split('(')[-1].split('+')[0]] += t * sum(clocks(i) for i in d.c.md.disasm(d.c.read(d.cs, a, z), a))
        d.count.clear(); return by

def one(exe, mp, host, f, prof):
    data = open(f, 'rb').read(); tmp = tempfile.mkdtemp(); said = ''
    try:
        d = Lyra(exe, mp, data); c = d.c
        if prof: d.watch()
        d.put('_in_buf', (os.path.splitext(f)[1][1:].upper().encode() + b'\0' * 8)[:8]); x = d.sp - 14; c.write(d.ds, x, (os.path.splitext(f)[1][1:].upper().encode() + b'\0' * 8)[:8])
        e = d.run('song_open_', ax=x); kind = d.get('_song', 1)[0]; song = d.get('_song', 8); rate, ms = struct.unpack_from('<HI', song, 2)
        if prof: s = d.spent(); said = f'{len(data) >> 10} KB, {ms / 1000:.0f} s of music; open: {sum(s.values()) / 25.3e6:.2f} s (' + ', '.join(f'{k} {v / 25.3e6:.2f}' for k, v in s.most_common(3)) + ')'
        r = subprocess.run([host, f, tmp + '/a', '100000' if e else str(FILL * 2048 // max(rate, 1) + 1 if kind == 1 else 1)], capture_output=True, text=True); w = r.stdout.split()
        if e or r.returncode: return f, None if e == r.returncode else f'error {e}, on Linux {r.returncode}', said
        if [str(kind), str(rate), str(ms)] != w[1:4]: return f, f'{kind} {rate} {ms}, on Linux {w[1:4]}', said
        want = open(tmp + '/a', 'rb').read()
        if kind == 2:
            o = []; t = k = i = 0; p = struct.unpack('<192H', d.get('_opl_list', 384)); q = struct.unpack('<32000H', c.read(p[1], p[0], 64000))
            while True:
                if k == 31999: i += 1; k = 0; q = struct.unpack('<32000H', c.read(p[2 * i + 1], p[2 * i], 64000)) if p[2 * i + 1] else (3,)
                x = q[k]; k += 1
                if x & 255 == 3: break
                if x & 255 == 0: t += x >> 8
                elif x & 255 == 2: t += x & 0xFF00
                else: o.append(struct.pack('<IBB', t, x & 255, x >> 8))
            return f, None if b''.join(o) == want else f'{len(o)} writes, on Linux {len(want) // 6}, or others', said
        out = c.alloc(2048, b'\x55' * 2048); near = d.sym['_in_buf']
        def play(want, what):
            for i in range(FILL):
                fill = struct.unpack('<HH', d.get('_pcm_fill', 4))[0]; n = d.run(fill, ax=0, dx=out, bx=2048); a = c.read(out, 0, n); b = want[i * 2048:i * 2048 + 2048]
                if a != b[:len(a)] or (len(b) == 2048 and n < 2048) or len(a) > len(b) and len(want) < FILL * 2048: return f'{what}, buffer {i}: ' + str([(k, x, y) for k, (x, y) in enumerate(zip(a, b)) if x != y][:3]) + f' {len(a)} {len(b)}'
                if n < 2048: break
        bad = play(want, 'from the start')
        if prof: s = d.spent(); t = sum(s.values()) / (FILL * 2048 / rate) / 25.3e4; said += f'; play: {t:.0f}% (' + ', '.join(f'{k} {v / (FILL * 2048 / rate) / 25.3e4:.0f}' for k, v in s.most_common(3)) + ')'
        if not bad and prof: d.run('bars_of_', ax=0, dx=out, bx=near); s = d.spent(); said += f'; bars {sum(s.values()) * rate / 1024 / 25.3e4:.0f}%'
        if not bad:
            go = ms // 2; subprocess.run([host, f, tmp + '/b', str(FILL * 2048 // rate + 1), str(go)], capture_output=True); d.run(struct.unpack('<HH', d.get('_pcm_seek', 4))[0], ax=go & 0xFFFF, dx=go >> 16); bad = play(open(tmp + '/b', 'rb').read(), 'after a jump')
        return f, bad, said
    except Fault as x: return f, str(x), said

if __name__ == '__main__':
    exe, mp, host = sys.argv[1:4]; a = sys.argv[4:]; prof = '-p' in a; a = [x for x in a if x != '-p']; bad = 0
    with concurrent.futures.ProcessPoolExecutor(12) as ex:
        for f, why, said in ex.map(one, *zip(*[(exe, mp, host, f, prof) for f in a])):
            if why: bad += 1; print('BAD', f, why)
            if prof: print(os.path.basename(f), said)
    print(len(a), 'files,', bad, 'wrong'); sys.exit(bad > 0)
