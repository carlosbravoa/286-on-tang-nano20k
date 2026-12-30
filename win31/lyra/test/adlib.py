#!/usr/bin/env python3
"""adlib.py HOST DIR [FILE...] - music for the AdLib made here: do the right notes come out of the chip at the right time?
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import os, random, struct, subprocess, sys
import numpy as np
BANK = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../gm.op2'), 'rb').read()

def run(host, f):
    out = f + '.reg'; r = subprocess.run([host, f, out], capture_output=True, text=True, timeout=60); return r.stdout.split('\n')[0], np.fromfile(out, np.dtype([('ms', '<u4'), ('r', 'u1'), ('v', 'u1')])) if r.returncode == 0 else None
def notes(w):
    """[start, end, frequency, volume of the carrier, voice]"""
    reg = [0] * 256; on = {}; o = []; op = (0, 1, 2, 8, 9, 10, 16, 17, 18)
    for ms, r, v in w.tolist():
        if 0xB0 <= r <= 0xB8:
            c = r - 0xB0
            if v & 32 and not reg[r] & 32: on[c] = [ms, None, 0, 63 - (reg[0x43 + op[c]] & 63), c]; o.append(on[c]); 
            if v & 32: on[c][2] = ((v & 3) << 8 | reg[0xA0 + c]) * 49716 / 2 ** (20 - (v >> 2 & 7))
            if not v & 32 and c in on: on.pop(c)[1] = ms
        reg[r] = v
    return o, on

def vlq(n):
    b = bytes([n & 127]); n >>= 7
    while n: b = bytes([128 | n & 127]) + b; n >>= 7
    return b
def midi(tracks, div=96, fmt=1):
    """tracks: lists of (tick, bytes)"""
    o = b'MThd' + struct.pack('>IHHH', 6, fmt, len(tracks), div)
    for t in tracks:
        b = b''; now = 0; st = None
        for k, m in sorted(t, key=lambda x: x[0]):
            run_ = m[0] == st and m[0] < 0xF0; st = m[0] if m[0] < 0xF0 else None; b += vlq(k - now) + (m[1:] if run_ else m); now = k
        b += b'\0\xFF\x2F\0'; o += b'MTrk' + struct.pack('>I', len(b)) + b
    return o

def main():
    host, d = sys.argv[1:3]; os.makedirs(d, exist_ok=True); bad = 0; n = 0
    def check(name, data, want, tol=2):
        """want: [(start ms, end ms or None, frequency)]: each has to be there"""
        nonlocal bad, n
        f = f'{d}/{name}'; open(f, 'wb').write(data); h, w = run(host, f); n += 1
        if w is None: print('BAD', f, h); bad += 1; return None
        got, on = notes(w); miss = []
        for s, e, q in want:
            k = [g for g in got if abs(g[0] - s) <= tol and abs(g[2] / q - 1) < .006 and (e is None or (g[1] is not None and abs(g[1] - e) <= tol))]
            if not k: miss.append((s, e, round(q, 1)))
        if miss or on: bad += 1; print('BAD', f, h, len(miss), 'of', len(want), 'missing', miss[:4], 'still on', list(on), [[round(x, 1) if x else x for x in g] for g in got[:6]])
        return got
    def freq(prog, key, tune=0):
        fl, ft, fx = struct.unpack_from('<HBB', BANK, prog * 36); off = struct.unpack_from('<h', BANK, prog * 36 + 18)[0]; k = fx if fl & 1 else key + off; return 440 * 2 ** ((k + tune - 57) / 12)
    # every instrument, a tempo that changes, and the percussion
    ev = [(0, b'\xFF\x51\x03' + (400000).to_bytes(3, 'big')), (96 * 64, b'\xFF\x51\x03' + (250000).to_bytes(3, 'big'))]; t = []; want = []
    for i in range(128):
        k = 48 + i % 24; a = i * 96; t += [(a, bytes([0xC0, i])), (a, bytes([0x90, k, 100])), (a + 72, bytes([0x80, k, 0]))]
        ms = lambda x: min(x, 96 * 64) * 400 / 96 + max(0, x - 96 * 64) * 250 / 96; want.append((ms(a), ms(a + 72), freq(i, k)))
    check('gm.mid', midi([ev, t]), want); p = []; want = []
    for i, k in enumerate(range(35, 82)): p += [(i * 48, bytes([0x99, k, 110])), (i * 48 + 40, bytes([0x99, k, 0]))]; want.append((i * 250, i * 250 + 40 * 500 / 96, freq(128 + k - 35, 0)))
    check('drums.mid', midi([p], fmt=0), [w for i, w in enumerate(want) if any(BANK[(128 + i) * 36 + 4:(128 + i) * 36 + 18])])
    # chords in five channels, with the pedal, bends and volumes; nobody may be left sounding
    R = random.Random(1)
    for s in range(12):
        tr = []
        for c in range(R.randrange(1, 8)):
            t = [(0, bytes([0xC0 | c, R.randrange(128)]))]; k = 0
            while k < 4000:
                k += R.randrange(10, 200); q = R.randrange(36, 90); t += [(k, bytes([0x90 | c, q, R.randrange(1, 128)])), (k + R.randrange(5, 400), bytes([0x80 | c, q, 0]))]
                if R.random() < .3: t.append((k, bytes([0xB0 | c, *R.choice([(64, 127), (64, 0), (7, R.randrange(128)), (11, R.randrange(128)), (123, 0), (101, 0), (100, 0), (6, 12)])])))
                if R.random() < .2: t.append((k, bytes([0xE0 | c, R.randrange(128), R.randrange(128)])))
            tr.append(t)
        check(f'r{s}.mid', midi(tr, R.choice([24, 96, 480, 1000])), [])
    b = midi([[(0, b'\xC0\x49'), (0, b'\xE0\x00\x60'), (0, b'\x90\x45\x64'), (96, b'\x80\x45\0'), (96, b'\xB0\x65\0'), (96, b'\xB0\x64\0'), (96, b'\xB0\x06\x0C'), (100, b'\x90\x45\x64'), (196, b'\x80\x45\0')]])
    check('bend.mid', b, [(0, 500, freq(73, 69, 1)), (100 * 500 / 96, 196 * 500 / 96, freq(73, 69, 6))]); check('bend.rmi', b'RIFF' + struct.pack('<I', len(b) + 12) + b'RMIDdata' + struct.pack('<I', len(b)) + b, [(0, 500, freq(73, 69, 1))])
    # the song twice, for large and small synthesizers: only channels 13 to 16 are played, with the drums of 16; and songs that look like it
    def pair(low, high, extra=()):
        t = [(0, bytes([0xC0, 40])), (0, b'\xCC\x49'), (0, b'\xCF\x05')] + list(extra); big = []; small = []
        for i in range(32):
            a = i * 48; q = 60 + i % 12; hz = freq(73, q)
            for c, k in ((0, q), (1, q + 7), (9, low(i)), (12, q), (15, high(i))): t += [(a, bytes([0x90 | c, k, 100])), (a + 30, bytes([0x80 | c, k, 0]))]
            small += [(i * 250, i * 250 + 156.25, hz), (i * 250, i * 250 + 156.25, freq(128 + high(i) - 35, 0))]; big += [(i * 250, i * 250 + 156.25, freq(40, q)), (i * 250, i * 250 + 156.25, freq(0, q + 7))]
        return midi([t]), big, small
    beat = lambda i: (36, 42, 38, 42)[i % 4]; b, big, small = pair(beat, beat); g = check('twice.mid', b, small)
    if g is not None and any(abs(x[2] / freq(0, 67 + i) - 1) < .006 and abs(x[0] - i * 250) < 3 for x in g for i in range(12)): bad += 1; print('BAD twice.mid: channel 2 is heard')
    check('drums_differ.mid', pair(beat, lambda i: 50 + i % 7)[0], big); check('has11.mid', pair(beat, beat, [(5, b'\x9A\x40\x40'), (9, b'\x8A\x40\0')])[0], big)
    # the same registers written by each of the other kinds
    regs = []; want = []
    for i in range(40):
        c = i % 9; f = 400 + i * 10; bl = i % 7; regs += [(i * 100, 0xA0 + c, f & 255), (i * 100, 0xB0 + c, 32 | bl << 2 | f >> 8), (i * 100 + 77, 0xB0 + c, bl << 2 | f >> 8)]; want.append((i * 100, i * 100 + 77, f * 49716 / 2 ** (20 - bl)))
    for hz, ext in ((560, 'imf'), (700, 'wlf')):
        t = [round(m * hz / 1000) for m, _, _ in regs] + [round(regs[-1][0] * hz / 1000)]; o = b''.join(struct.pack('<BBH', r, v, t[i + 1] - t[i]) for i, (_, r, v) in enumerate(regs))
        check(f'zero.{ext}', b'\0\0\0\0' + o, want, 3); check(f'len.{ext}', struct.pack('<H', len(o)) + o + b'tail of the file....', want, 3)
    o = b''; now = 0
    for m, r, v in regs:
        q = m - now; now = m
        while q > 0: k = min(q, 65536); o += bytes([0, k - 1]) if k <= 256 else b'\1' + struct.pack('<H', k - 1); q -= k
        o += (b'\4' if r < 5 else b'') + bytes([r, v])
    for hw in (b'\0', b'\0\0\0\0'): check(f'v1_{len(hw)}.dro', b'DBRAWOPL' + struct.pack('<HHII', 0, 1, now, len(o)) + hw + b'\x20\x01' * 2 + o if 0 else b'DBRAWOPL' + struct.pack('<HHII', 0, 1, now, len(o) + 4) + hw + b'\x20\x01\x21\x01' + o, want)
    m_ = sorted({r for _, r, _ in regs}); o = b''; now = k = 0
    for m, r, v in regs:
        q = m - now; now = m
        while q >= 256: j = min(q // 256, 256); o += bytes([0x7E, j - 1]); q -= j * 256
        if q: o += bytes([0x7D, q - 1])
        o += bytes([m_.index(r), v])
    check('v2.dro', b'DBRAWOPL' + struct.pack('<HHIIBBBBBB', 2, 0, len(o) // 2, now, 0, 0, 0, 0x7D, 0x7E, len(m_)) + bytes(m_) + o, want)
    h = bytearray(0x80); h[:4] = b'Vgm '; struct.pack_into('<I', h, 8, 0x151); struct.pack_into('<I', h, 0x34, 0x80 - 0x34); struct.pack_into('<I', h, 0x50, 3579545); o = b'\x67\x66\0' + struct.pack('<I', 3000) + bytes(3000); now = 0
    for m, r, v in regs:
        q = round(m * 44.1) - now; now += q
        while q > 0:
            if q == 735: o += b'\x62'; q = 0
            elif q < 17: o += bytes([0x6F + q]); q = 0
            else: k = min(q, 65535); o += b'\x61' + struct.pack('<H', k); q -= k
        o += bytes([0x5A, r, v])
    check('a.vgm', bytes(h) + o + b'\x66', want)
    # MUS: the same scale as a MID
    s = b''; want = []
    s += bytes([0x40, 0, 73]); 
    for i in range(12): s += bytes([0x90, 0x80 | 60 + i, 100]) + b'\x46' + bytes([0x80, 60 + i]) + b'\x0E'; want.append((i * 84 * 1000 / 140, (i * 84 + 70) * 1000 / 140, freq(73, 60 + i)))
    check('a.mus', b'MUS\x1a' + struct.pack('<HHHHHH', len(s) + 1, 16, 1, 0, 1, 0) + s + b'\x60', want)
    ins = bytes([1, 1, 0x10, 0, 0xF0, 0xF0, 0x0F, 0x0F, 0, 0, 0, 0, 0, 0, 0, 0]); s = b'\0\xC0\0'; want = []
    for i in range(12): s += b'\x0A\x90' + bytes([60 + i, 100]) + b'\x50\x80' + bytes([60 + i, 0]); want.append(((i * 90 + 10) * 10, (i * 90 + 90) * 10, 440 * 2 ** ((60 + i - 69) / 12)))
    s += b'\0\xB0\x67\x01\0\x9B\x30\x7F\x20\x8B\x30\0\0\xFF\x2F\0'; check('a.cmf', b'CTMF' + struct.pack('<HHHHHHHH', 0x101, 40, 56, 96, 100, 0, 0, 0) + bytes([1] * 16) + struct.pack('<HH', 1, 120) + ins + s, want, 3)
    for f in sys.argv[3:]: h, w = run(host, f); g, on = notes(w); print(f, h, len(w), 'writes,', len(g), 'notes, still on', list(on)); n += 1
    print(n, 'files,', bad, 'wrong'); sys.exit(bad > 0)
if __name__ == '__main__': main()
