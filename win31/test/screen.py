# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
"""screen.py BASE NEW kind seconds seed - what only the screen has: DIBs, colour translation, the mouse
pointer, UpdateColors, and leaving the screen to DOS and coming back"""
import sys
args = sys.argv[:]; sys.argv = ['fuzz.py', args[1], args[2], 'none', '0', args[5]]
exec(open('fuzz.py').read().split('for kind in kinds:')[0])
kindarg, secs = args[3], float(args[4])
W, H = 640, 480
def frame(): return NR.integers(0, 256, (H, W), np.uint8)
def expect(g, e, what):
    if (g == e).all(): return None
    ij = np.argwhere(g != e); return f'{what}\n    {len(ij)} points differ, y {ij[:, 0].min()}..{ij[:, 0].max()} x {ij[:, 1].min()}..{ij[:, 1].max()}; first {ij[0].tolist()} is {g[tuple(ij[0])]}, not {e[tuple(ij[0])]}'
def bih(w, h, bpp, comp=0, size=0, used=0): return struct.pack('<IiiHHIIiiII', 40, w, h, 1, bpp, comp, size, 0, 0, used, 0)
cm = lambda r, g, b: (r * 7 + g * 3 + b) & 255
def match(n=8): c = B.c; v = [c.arg(i) for i in range(4)]; return cm(v[3] & 255, v[2] >> 8, v[2] & 255)
B.c.i_X_proc449 = match
def fixstub():                                            # it takes 8 bytes off the stack
    k = B.c.impidx[('X', 'proc449')]; B.c.write(B.c.stub, 16 + 8 * k, b'\xCD\xF0\xCA\x08\x00')
fixstub()

bigdib = {}
def huge(data):                                           # DIB bits longer than one segment
    n = (len(data) + 65535) // 65536
    if n not in bigdib: bigdib[n] = B.c.newsel(n), [B.c.place(65536) for _ in range(n)]; [B.c.setdesc(bigdib[n][0] + 8 * i, a, 65536, False) for i, a in enumerate(bigdib[n][1])]
    for i, a in enumerate(bigdib[n][1]): B.c.u.mem_write(a, data[i * 65536:(i + 1) * 65536])
    return bigdib[n][0], 0
def dib():
    bpp = R.choice([1, 4, 8, 8, 24]); w = R.choice([1, 7, 33, 64, 255, 300, 640]); h = R.choice([1, 2, 30, 110, 250, 480]);
    if bpp == 24: w = min(w, 100); h = min(h, 60)
    wb = (w * bpp + 31) // 32 * 4; raw = NR.integers(0, 256, (h, wb), np.uint8)
    tab = [R.randrange(256) for _ in range(1 << bpp)] if bpp < 24 else []
    if bpp == 8 and R.random() < .4: tab = list(range(256))
    if bpp == 1: v = np.unpackbits(raw, axis=1)
    elif bpp == 4: v = np.stack([raw >> 4, raw & 15], 2).reshape(h, -1)
    elif bpp == 8: v = raw
    else: q = raw[:, :w * 3].reshape(h, w, 3).astype(int); v = (q[:, :, 2] * 7 + q[:, :, 1] * 3 + q[:, :, 0]) & 255
    v = v[:, :w]
    if tab: v = np.array(tab, np.uint8)[v]
    v = v[::-1].astype(np.uint8)                          # DIBs begin at the bottom
    x, y = R.choice([0, 640 - w, R.randint(-20, 640), 255]), R.choice([0, 480 - h, R.randint(-20, 480), 102, 101]); c = rclip(W, H)
    s0 = R.choice([0, 0, R.randrange(h)]); ns = R.randint(1, h - s0) if s0 or R.random() < .3 else h
    top = y + h - s0 - ns; v = v[h - s0 - ns:h - s0]      # lines s0..s0+ns-1 from the bottom, at their place
    dm = drawmode(13, R.choice([1, 2, 3]), pal(), pal()); f = frame(); B.screen.put(f); e = f.copy()
    m = np.zeros((H + 1000, W + 1400), bool); big = np.zeros(m.shape, np.uint8); oy, ox = 300, 300
    big[top + oy:top + oy + ns, x + ox:x + ox + w] = v; m[top + oy:top + oy + ns, x + ox:x + ox + w] = True
    if dm[2] == 3: m &= big != dm[4]
    big, m = big[oy:oy + H, ox:ox + W], m[oy:oy + H, ox:ox + W]; k = np.zeros((H, W), bool); k[c[1]:c[3], c[0]:c[2]] = True; m = m & k
    e[m] = big[m]; bits = raw[s0:s0 + ns].tobytes(); inf = bih(w, h, bpp) + (struct.pack(f'<{len(tab)}H', *tab))
    d = f'dib {bpp} bpp {w}x{h} at {x},{y} scans {s0}+{ns} clip {c} bk {dm[2]} color {dm[4]}'
    try: r = B.d('DibToDevice', B.screen.ptr, x, y, s0, ns, B.mem('clip', rect(*c)), B.mem('dm', dm), huge(bits) if len(bits) > 65536 else B.mem('bits', bits), B.mem('bi', inf), B.mem('ci', bytes(8))) & 0xFFFF
    except Fault as x_: return d + '\n    FAULT ' + str(x_)
    return expect(B.screen.get(), e, d + f' returned {r}')
def rle():
    """the same call of the original, with a small bitmap in memory as the screen"""
    WH = 96; four = R.random() < .5; w, h = R.randint(1, 640), R.randint(1, 96); x, y = R.randint(0, 640 - w), R.randint(0, 96 - h); o = R.choice([0, 56, 160, 256, 360, 384]); b = bytearray()
    for j in range(h):
        k = 0
        while k < w:
            n = min(R.choice([1, 2, 5, 40, 255]), w - k)
            if R.random() < .5 or n < 3:
                b += bytes([n, R.randrange(256)])
            elif R.random() < .15: b += bytes([0, 2, n, 0])
            else: q = (n + 1) // 2 if four else n; b += bytes([0, n]) + bytes(R.randrange(256) for _ in range((q + 1) & ~1))
            k += n
        b += b'\0\0'
    if R.random() < .5: b[-2:] = b'\0\1'
    else: b += b'\0\1'
    tab = [R.randrange(256) for _ in range(16 if four else 256)] if R.random() < .7 else list(range(16 if four else 256)); c = rclip(W, WH)
    a = NR.integers(0, 256, (WH, W), np.uint8); f = frame(); f[o:o + WH] = a; refs[640].put(a); B.screen.put(f); r = []
    d = f'rle{4 if four else 8} {w}x{h} at {x},{y}+{o} clip {c} {len(b)} bytes'
    inf = bih(w, h, 4 if four else 8, 2 if four else 1, R.choice([0, len(b)])) + struct.pack(f'<{len(tab)}H', *tab)
    A.c.write(*A.d.addr('enabled_flag'), b'\xFF')
    for s, dev, oo in ((A, refs[640].ptr, 0), (B, B.screen.ptr, o)):
        try: r.append(s.d('DibToDevice', dev, x, y + oo, 0, h, s.mem('clip', rect(c[0], c[1] + oo, c[2], c[3] + oo)), s.mem('dm', drawmode()), s.mem('rle', bytes(b)), s.mem('bi', inf), None) & 0xFFFF)
        except Fault as e:
            if s is A: return None if 'access' in str(e) else d + ' REFERENCE ' + str(e)
            return d + '\n    FAULT ' + str(e)
    f[o:o + WH] = refs[640].get()
    return expect(B.screen.get(), f, d + f' returned {r}')
def update():
    x, y, w, h = box(W, H); f = frame(); B.screen.put(f); t = NR.integers(0, 256, 256).astype(np.uint8); e = f.copy(); e[y:y + h, x:x + w] = t[e[y:y + h, x:x + w]]
    try: B.d('UpdateColors', x, y, w, h, B.mem('xl', struct.pack('<256H', *t.tolist())))
    except Fault as x_: return f'update {x},{y} {w}x{h}\n    FAULT {x_}'
    return expect(B.screen.get(), e, f'update {x},{y} {w}x{h}')
def translated():
    """with a palette of the program in use: what is drawn goes through the table"""
    t = NR.permutation(256).astype(np.uint8); B.d('SetPaletteTranslate', B.mem('xl', struct.pack('<256H', *t.tolist()))); inv = np.zeros(256, np.uint8); inv[t] = np.arange(256)
    try:
        for _ in range(12):
            WH = 96; o = R.choice([0, 56, 160, 256, 360, 384])
            while 1:
                k = R.choice(['bitblt', 'text', 'lines', 'scans', 'pixel', 'border', 'stretch']); st = R.getstate(); d, f = globals()[k](640, WH)
                if 'self' in d and ('rop f0' in d or 'bk 3' in d): continue
                if k in ('bitblt', 'stretch') and ('rop f0' in d or 'rop cc' in d or k == 'bitblt' and ' to' not in d and R.random() < 0): break
                if k == 'text' or k in ('lines', 'scans') and 'rop 13 ' in d or k == 'border' and 'rop f0' in d: break
            a = NR.integers(0, 256, (WH, 640), np.uint8); m, cc = NR.integers(0, 2, (90, 700), np.uint8), NR.integers(0, 256, (90, 700), np.uint8); out = []
            own = 'self' in d or 'tocolor' in d or 'tomono' in d
            if own:                                       # the screen is the source, too: not in one picture with the rest
                src = a if 'self' in d else inv[a]
            for bg in ((0,) if own else (0, 1)):          # drawn twice, on two pictures: what is equal was drawn
                refs[640].put((src if own else a + bg).astype(np.uint8)); mono[0].put(m); col[0].put(cc); f(0, A, 0, refs[640].ptr); out.append(refs[640].get())
            f_ = frame(); f_[o:o + WH] = a; B.screen.put(f_); mono[1].put(m); col[1].put(cc)
            try: f(1, B, o, B.screen.ptr)
            except Fault as e: return f'translated +{o} {d}\n    FAULT {e}'
            if not own: f_[o:o + WH] = np.where(out[0] == out[1], t[out[0]], a)
            elif 'self' in d: f_[o:o + WH] = out[0]
            r = expect(B.screen.get(), f_, f'translated +{o} {d}')
            if not r and own and not ((mono[0].get() == mono[1].get()).all() and (col[0].get() == col[1].get()).all()): r = f'translated +{o} {d}: bitmap differs'
            if r: return r
    finally: B.d('SetPaletteTranslate', None)

C = None
def cursor_shape(): 
    a, x = NR.integers(0, 256, (32, 4), np.uint8), NR.integers(0, 256, (32, 4), np.uint8); h = R.choice([(0, 0), (16, 16), (31, 31), (R.randrange(32), R.randrange(32))])
    return struct.pack('<6H', h[0], h[1], 32, 32, 4, 0x101) + a.tobytes() + x.tobytes(), h, np.unpackbits(a, axis=1) * 255, np.unpackbits(x, axis=1) * 255
def compose(f, cur, pos):
    f = f.copy(); _, h, a, x = cur
    for j in range(32):
        for i in range(32):
            X, Y = pos[0] - h[0] + i, pos[1] - h[1] + j
            if 0 <= X < W and 0 <= Y < H: f[Y, X] = f[Y, X] & a[j, i] ^ x[j, i]
    return f
def cursor():
    """the same drawing with the pointer moving about, also from the interrupt of the mouse in the middle
    of a call, and without a pointer: the difference must be the pointer and nothing else"""
    global C
    if C is None: C = Side(new + '/OBJ/DISPLAY.DRV'); C.c.d_mono = Bmp(C.c, 700, 90, 1), Bmp(C.c, 700, 90, 8)
    C.d('SetCursor', None); f = frame(); B.screen.put(f); C.screen.put(f); m, cc = NR.integers(0, 2, (90, 700), np.uint8), NR.integers(0, 256, (90, 700), np.uint8)
    pos = [R.randint(0, 639), R.randint(0, 479)]; cur = None; steps = []; ints = 0
    C.d('MoveCursor', *pos)
    def newpos(): pos[:] = R.choice([(R.randint(0, 639), R.randint(0, 479)), (R.choice([0, 639, 250, 300]), R.choice([0, 479, 101, 102, 203, 306])), (max(0, min(639, pos[0] + R.randint(-9, 9))), max(0, min(479, pos[1] + R.randint(-9, 9))))])
    try:
        for _ in range(R.randint(2, 14)):
            k = R.choice(['set', 'move', 'move', 'check', 'draw', 'draw', 'draw', 'draw'])
            if k == 'set':
                n = cursor_shape() if R.random() < .85 else None; steps.append('set' if n else 'none'); C.d('SetCursor', C.mem('cs', n[0]) if n else None); cur = n
            elif k == 'move': newpos(); steps.append(f'move {pos}'); C.d('MoveCursor', *pos)
            elif k == 'check': steps.append('check'); C.d('CheckCursor')
            else:
                q = R.choice(['bitblt', 'text', 'lines', 'scans', 'pixel', 'border', 'stretch', 'pixel']); save = R.getstate()
                d, g = globals()[q](640, 480); steps.append(d[:150])
                for i, s in ((1, B), (2, C)):
                    M = {1: (mono[1], col[1]), 2: C.c.d_mono}[i]; M[0].put(m); M[1].put(cc)
                mm, cl = mono, col; globals()['mono'] = (mono[0], mono[1], C.c.d_mono[0]); globals()['col'] = (col[0], col[1], C.c.d_mono[1])
                try:
                    r1 = g(1, B, 0, B.screen.ptr)
                    if R.random() < .5: r2 = g(2, C, 0, C.screen.ptr)
                    else: r2, k = interrupted(lambda: g(2, C, 0, C.screen.ptr), newpos, pos); steps.append(f'({k} moves meanwhile, to {pos})'); ints += k
                finally: globals()['mono'], globals()['col'] = mm, cl
                if r1 != r2: return ' | '.join(steps) + f'\n    returned {r2}, not {r1}'
                if not ((C.c.d_mono[0].get() == mono[1].get()).all() and (C.c.d_mono[1].get() == col[1].get()).all()): return ' | '.join(steps) + '\n    copy of the screen holds the pointer'
        C.d('CheckCursor'); fr = B.screen.get()
        r = expect(C.screen.get(), compose(fr, cur, pos) if cur else fr, ' | '.join(steps))
        if r: return r
        C.d('SetCursor', None); return expect(C.screen.get(), fr, ' | '.join(steps) + ' | after taking the pointer away')
    except Fault as e: return ' | '.join(steps) + '\n    FAULT ' + str(e)
def interrupted(f, newpos, pos):
    c = C.c; oc = c.call; n = [0]; tries = R.randint(1, 3)
    def call(sel, off, args=b'', regs={}, sp=0x7FE0, count=0):
        c.call = oc; left = [R.choice([20, 60, 150, 400, 900, 2500, 6000]) for _ in range(tries)]; blk = [0]; pend = [None]
        # stop at the beginning of a block, save everything, run MoveCursor on the same stack, and go on
        def h(u, a, size, d):
            blk[0] += 1
            if left and blk[0] >= left[0] and c.g('ss') == c.stack and not c.finished: left.pop(0); blk[0] = 0; pend[0] = c.g('ip'); u.emu_stop()
        hk = c.u.hook_add(UC_HOOK_BLOCK, h); es = c.u.emu_start
        try:
            def start(o, end, count=0):
                es(o, end)
                while pend[0] is not None and c.err is None:
                    ip = pend[0]; pend[0] = None; ctx = c.u.context_save(); sp0 = c.g('sp'); keep = left[:]; left.clear(); fin = c.finished; newpos(); n[0] += 1
                    low = c.read(c.stack, 0, 0x7FFE)
                    c.u.emu_start = es; oc(*entry('MoveCursor'), struct.pack('<HH', pos[1], pos[0]), sp=sp0 - 6); c.u.emu_start = start
                    if low[sp0:] != c.read(c.stack, sp0, 0x7FFE - sp0): raise Fault('stack changed by the interrupt')
                    c.u.context_restore(ctx); c.finished = fin; left.extend(keep); es(ip, end)
            c.u.emu_start = start; return oc(sel, off, args, regs, sp, count)
        finally: c.u.hook_del(hk); c.u.emu_start = es; c.call = call
    def entry(nm): sg, off, _ = C.d.ne.ents[C.d.ne.names[nm.upper()]]; return C.d.sels[sg - 1], off
    c.call = call
    try: return f(), n[0]
    finally: c.call = oc
def switch():
    """DOSX tells of a switch to a DOS program and back; then Disable, as at the end of Windows"""
    s = Side(new + '/OBJ/DISPLAY.DRV'); c = s.c; v = c.vec.get(0x2F); f = frame(); s.screen.put(f)
    if not v: return 'int 2Fh not taken'
    cur = cursor_shape(); s.d('SetCursor', s.mem('cs', cur[0])); s.d('MoveCursor', 300, 99); s.d('CheckCursor'); pal0 = c.dac.copy()
    def int2f(ax):
        e = struct.pack('<HHH', 0, c.stub, 0x202); sp = 0x7FE0 - 6; c.write(c.stack, sp, e); oc = c.w
        c.p(ss=c.stack, sp=sp, ds=c.stack, es=c.stack, ax=ax, bx=1, cx=2, dx=3, si=4, di=5, bp=6, cs=v[1]); c.err = None; c.finished = False
        c.u.emu_start(v[0], 0xFFFFFFF0)
        if c.err or not c.finished: raise Fault(c.err or 'stopped')
        if [c.g(r) for r in 'bx cx dx si di bp ds sp'.split()] != [1, 2, 3, 4, 5, 6, c.stack, 0x7FE0]: raise Fault('registers changed by int 2Fh')
        return c.g('ax')
    ps = lambda: s.mem('pts', struct.pack('<4h', 1, 1, 600, 400))
    int2f(0x4001); c.mode = 3; c.screen_junk(); c.dac[:] = 7; j = s.screen.get()
    s.d('MoveCursor', 320, 111); s.d('CheckCursor'); s.d('Output', s.screen.ptr, 18, 2, ps(), s.mem('pen', color(5) + b'\0\0'), None, s.mem('dm', drawmode()), s.mem('clip', rect(0, 0, 640, 480)))
    s.d('BitBlt', s.screen.ptr, 5, 5, None, 0, 0, 50, 50, ('d', 0xFF0000), None, s.mem('dm', drawmode())); s.d('Pixel', s.screen.ptr, 3, 3, ('d', 7), s.mem('dm', drawmode()))
    if not (s.screen.get() == j).all(): return 'drew on the screen of the DOS program'
    n = c.repaints; int2f(0x4002)
    if c.mode != 0x101: return 'no mode set after the DOS program'
    if not (c.dac == pal0).all(): return 'palette not loaded again'
    if c.repaints != n + 1: return f'USER asked {c.repaints - n} times to paint'
    f = frame(); s.screen.put(f); s.d('CheckCursor'); r = expect(s.screen.get(), compose(f, cur, (320, 111)), 'pointer after the switch')
    if r: return r
    s.d('Disable', s.screen.ptr)
    if c.mode != 3: return 'mode after Disable'
    if c.vec[0x2F] == v: return 'int 2Fh not given back'
    if not s.d('Enable', s.screen.ptr, 0, None, None, None) & 0xFFFF or c.mode != 0x101 or not (c.dac == pal0).all(): return 'second Enable'
    s.d('Disable', s.screen.ptr); c.vesa_ok = False
    if s.d('Enable', s.screen.ptr, 0, None, None, None) & 0xFFFF: return 'Enable went well without the mode'
def setdib():
    """SetDIBits and GetDIBits of bitmaps in memory, new against original"""
    bpp = R.choice([1, 4, 8, 24]); mem = R.choice([1, 8]); w, h = (700, 90); wb = (w * bpp + 31) // 32 * 4; n = R.randint(1, 20); s0 = R.randint(0, 90 - n)
    raw = NR.integers(0, 256, n * wb, np.uint8).tobytes(); tab = [R.randrange(256) for _ in range(1 << bpp)] if bpp < 24 else []
    if mem == 1: tab = [R.choice([0, 255]) for _ in tab]
    get = R.random() < .5 and bpp != 24; a = NR.integers(0, 256 if mem == 8 else 2, (90, 700), np.uint8); r = []
    for i, s in ((0, A), (1, B)):
        q = (col if mem == 8 else mono)[i]; q.put(a); bits = s.mem('bits', raw); inf = s.mem('bi', bih(w, h, bpp) + (struct.pack(f'<{len(tab)}H', *tab) if not get else bytes(4 << bpp)))
        if i == 0: A.c.i_X_proc449 = lambda n=8: cm(A.c.arg(3) & 255, A.c.arg(2) >> 8, A.c.arg(2) & 255)
        try: v = s.d('DeviceBitmapBits', q.ptr, 1 if get else 0, s0, n, bits, inf, s.mem('dm', drawmode()), s.mem('ci', bytes(range(256)) * 4)) & 0xFFFF
        except Fault as e:
            if i == 0: return None if bpp == 24 else f'setdib {bpp} to {mem} get {get} REFERENCE {e}'
            return f'setdib {bpp} to {mem} get {get}\n    FAULT {e}'
        r.append((v, q.get().tobytes(), s.rd(bits, len(raw)), s.rd(inf, 40 + (0 if bpp == 24 else (4 << bpp) if get else (2 << bpp)))))
    if r[0] != r[1]: return f'setdib {bpp} to {mem} get {get}: ' + ', '.join(w for w, x, y in zip(('returned', 'bitmap', 'bits', 'info'), *r) if x != y) + f' differ {r[0][0]} {r[1][0]}'
def palette():
    a = R.randrange(256); n = R.randint(1, 256 - a); v = NR.integers(0, 256, (n, 4), np.uint8); v[:, 3] = 0; before = B.c.dac.copy()
    B.d('SetPalette', a, n, B.mem('pal', v.tobytes())); e = before; e[a:a + n] = v[:, :3] >> 2
    if not (B.c.dac == e).all(): return f'SetPalette {a} {n}: {np.argwhere(B.c.dac != e)[:4].tolist()}'
    B.d('GetPalette', a, n, B.mem('pal', bytes(4 * n))); g = np.frombuffer(B.rd(B.mem_at('pal', 4 * n), 4 * n), np.uint8).reshape(n, 4)
    if not (g[:, :3] == v[:, :3]).all(): return f'GetPalette {a} {n}'
def objects():
    k = R.choice([1, 2, 3]); c0 = R.choice([R.randrange(1 << 24), 0, 0xFFFFFF, 0xC0C0C0]); 
    if k == 1: d = struct.pack('<HHHI', R.randrange(7), R.randrange(4), 0, c0)
    else: d = struct.pack('<HIHI', R.choice([0, 1, 2]), c0, R.randrange(6), R.randrange(1 << 24)); k = 2
    r = []
    for i, s in ((0, A), (1, B)):
        o = s.mem('o', b'\xCC' * 100); v = s.d('RealizeObject', col[i].ptr, k, s.mem('l', d), o, s.mem('xf', struct.pack('<2H', R.randrange(8) if 0 else 3, 5) + bytes(20))) & 0xFFFF; p = s.mem('pc', bytes(4))
        z = s.d('ColorInfo', col[i].ptr, ('d', c0), p); wd = s.mem('w', bytes(400)); s.d('GetCharWidth', col[i].ptr, wd, 32, 126, fonts[1].on(s), s.mem('dm', drawmode()), s.mem('xf', bytes(24)))
        r.append((v, s.rd(o, 83), z, s.rd(p, 4), s.rd(wd, 190)))
    if r[0] != r[1]: return f'object {k} {d.hex()} {[x == y for x, y in zip(*r)]}'
Side.mem_at = lambda s, name, n: (s.scratch[name, n], 0)
t0 = time.time(); n = 0; err = []
while time.time() - t0 < secs and len(err) < 25:
    n += 1; e = globals()[kindarg]()
    if e: err.append(e)
print(f'== {kindarg}: {n} run, {len(err)} wrong')
for e in err[:int(args[6]) if len(args) > 6 else 4]: print('  ' + e[:1500])
