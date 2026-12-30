#!/usr/bin/env python3
"""songs.py HOST DIR - MOD, S3M and WAV files made here, played by Lyra and by libopenmpt (or numpy): do they sound the same?
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import shutil, ctypes, os, random, struct, subprocess, sys
import numpy as np
RATE = 22050
PER = [856, 808, 762, 720, 678, 640, 604, 570, 538, 508, 480, 453, 428, 404, 381, 360, 339, 320, 302, 285, 269, 254, 240, 226, 214, 202, 190, 180, 170, 160, 151, 143, 135, 127, 120, 113]

def sine(n, per): return bytes(int(100 * np.sin(2 * np.pi * i / per)) & 255 for i in range(n))
SMP = [(sine(1024, 32), 0, 1024, 64, 0), (sine(6000, 16), 0, 0, 64, 0), (sine(3000, 20), 0, 0, 48, 0), (sine(4096, 32), 2048, 2048, 40, 3), (sine(2000, 20), 0, 2000, 64, 12)]

def mod(rows, orders=(0,), nch=4, tag=b'M.K.', smp=SMP):
    """rows: list of patterns, each {(row, ch): (note 0-35 or None, sample, fx, par)}"""
    o = b'test song'.ljust(20, b'\0')
    for i in range(31):
        if i < len(smp): d, a, l, v, f = smp[i]; o += b'x'.ljust(22, b'\0') + struct.pack('>HBBHH', len(d) // 2, f, v, a // 2, max(1, l // 2))
        else: o += bytes(22) + struct.pack('>HBBHH', 0, 0, 0, 0, 1)
    o += bytes([len(orders), 127]) + bytes(orders).ljust(128, b'\0') + tag
    for p in rows:
        for r in range(64):
            for c in range(nch):
                n, s, f, x = p.get((r, c), (None, 0, 0, 0)); q = PER[n] if n is not None else 0
                o += bytes([(s & 0xF0) | q >> 8, q & 255, (s & 15) << 4 | f, x])
    return o + b''.join(d[0] for d in smp)

def s3m(pats, orders=(0,), nch=4, smp=SMP, gvol=64, speed=6, tempo=125, wide=False):
    """cells: (note as octave * 16 + n, or 254, or None; sample; volume or None; command letter or 0; par)"""
    no = len(orders) + 1; no += no & 1; h = bytearray(96); h[:9] = b'test song'; h[28] = 0x1A; h[29] = 16
    struct.pack_into('<HHHHHH', h, 0x20, no, len(smp), len(pats), 0, 0x1320, 2); h[0x2C:0x30] = b'SCRM'; h[0x30:0x36] = bytes([gvol, speed, tempo, 0x30, 0, 0])
    for i in range(32): h[0x40 + i] = i if i < min(nch, 16) else i - 16 + 0 if i < nch else 255
    pos = 96 + no + 2 * len(smp) + 2 * len(pats); body = b''; ip = []; pp = []
    def pad():
        nonlocal body
        while (pos + len(body)) & 15: body += b'\0'
        return pos + len(body)
    heads = []
    for d, a, l, v, f in smp:
        at = pad(); u = bytes(x ^ 0x80 for x in d); u = b''.join(bytes([0, x]) for x in u) if wide else u; body += u; heads.append((at, len(d), a, l, v))
    for at, n, a, l, v in heads:
        ip.append(pad() >> 4); body += struct.pack('<B12sBHIIIBBBBI', 1, b'x', at >> 20, at >> 4 & 0xFFFF, n, a, a + l if l else 0, v, 0, 0, (1 if l else 0) | (4 if wide else 0), 8363) + bytes(12) + bytes(28) + b'SCRS'
    for p in pats:
        q = b''
        for r in range(64):
            for c in range(nch):
                if (r, c) in p:
                    n, s, v, f, x = p[r, c]; b = c | (32 if n is not None or s else 0) | (64 if v is not None else 0) | (128 if f else 0)
                    if b > 31: q += bytes([b])
                    if b & 32: q += bytes([255 if n is None else n, s])
                    if b & 64: q += bytes([v])
                    if b & 128: q += bytes([ord(f) - 64, x])
            q += b'\0'
        pp.append(pad() >> 4); body += struct.pack('<H', len(q) + 2) + q
    return bytes(h) + bytes(orders).ljust(no, b'\xFF') + struct.pack(f'<{len(ip) + len(pp)}H', *ip, *pp) + body

def cases():
    M = {}; T = {}
    def one(name, fx, notes=((0, 12, 1), (16, 24, 1), (32, 19, 4), (48, 14, 5)), every=1, extra=None):
        p = {}
        for r in range(64):
            for a, n, s in notes:
                if r == a: p[r, 0] = (n, s, 0, 0)
        for r in range(64):
            f = fx(r)
            if f: o = p.get((r, 0), (None, 0, 0, 0)); p[r, 0] = (o[0], o[1], *f)
        p.update(extra or {}); M[name] = mod([p])
    one('plain', lambda r: None); one('arp', lambda r: (0, 0x47) if r % 16 > 2 else None); one('up', lambda r: (1, 3) if r % 16 in (5, 6, 7) else None); one('down', lambda r: (2, 4) if r % 16 in (5, 6, 7) else None)
    one('porta', lambda r: (3, 6) if r in (16, 17, 18, 19, 20, 32) else (3, 0) if 32 < r < 40 else None); one('vibrato', lambda r: (4, 0x46) if r % 16 == 3 else (4, 0) if r % 16 > 3 else None)
    one('tremolo', lambda r: (7, 0x36) if r % 16 > 3 else None); one('volslide', lambda r: (10, 0x03) if r % 16 in (3, 4, 5) else (10, 0x20) if r % 16 in (8, 9) else None)
    one('volume', lambda r: (12, r)); one('offset', lambda r: (9, 4) if r in (0, 16) else None, ((0, 12, 2), (16, 20, 2), (24, 20, 2)))
    one('fine', lambda r: (14, 0x15) if r % 16 == 4 else (14, 0x26) if r % 16 == 8 else (14, 0xA3) if r % 16 == 10 else (14, 0xB8) if r % 16 == 6 else None)
    one('retrig', lambda r: (14, 0x92) if r % 16 == 4 else None, ((0, 12, 2), (16, 20, 2), (32, 25, 3))); one('cut', lambda r: (14, 0xC3) if r % 4 == 1 else (12, 60) if r % 4 == 3 else None); one('delay', lambda r: (14, 0xD3) if r in (16, 32) else None)
    one('loop', lambda r: (14, 0x60) if r == 8 else (14, 0x62) if r == 12 else None); one('patdelay', lambda r: (14, 0xE2) if r % 16 == 5 else None); one('speed', lambda r: (15, 3) if r == 8 else (15, 160) if r == 20 else (15, 90) if r == 40 else None)
    one('portavol', lambda r: (3, 6) if r == 16 else (5, 2) if 16 < r < 22 else None); one('vibvol', lambda r: (4, 0x46) if r % 16 == 3 else (6, 1) if r % 16 > 3 else None); one('break', lambda r: (13, 0) if r == 40 else None); one('finetune', lambda r: (14, 0x55) if r == 16 else None)
    R = random.Random(3)
    for k, (nch, tag) in enumerate(((4, b'M.K.'), (4, b'M.K.'), (6, b'6CHN'), (8, b'8CHN'), (16, b'16CH'))):
        ps = [{(r, c): (R.randrange(36) if R.random() < .5 else None, R.randrange(1, 6), *R.choice([(0, 0), (0, 0x37), (1, 2), (2, 2), (3, 5), (4, 0x35), (10, 2), (12, 40), (9, 1), (14, 0x91), (14, 0xC2)])) for r in range(64) for c in range(nch) if R.random() < .25} for _ in range(3)]
        ps[1][20, 0] = (None, 0, 13, 0x10); M[f'mix{k}_{nch}'] = mod(ps, (0, 1, 2, 1), nch, tag)
    def sone(name, fx, notes=((0, 0x40, 1), (16, 0x50, 1), (32, 0x47, 4), (48, 0x43, 2)), **k):
        p = {}
        for a, n, s in notes: p[a, 0] = (n, s, None, 0, 0)
        for r in range(64):
            f = fx(r)
            if f: o = p.get((r, 0), (None, 0, None, 0, 0)); p[r, 0] = (o[0], o[1], o[2], *f)
        T[name] = s3m([p], **k)
    sone('plain', lambda r: None); sone('wide', lambda r: None, wide=True); sone('gvol', lambda r: ('V', 20 + r % 16) if r > 20 else None, gvol=50); sone('slide', lambda r: ('D', 0x03) if r % 16 == 3 else ('D', 0) if r % 16 in (4, 5) else ('D', 0x2F) if r % 16 == 9 else ('D', 0xF4) if r % 16 == 12 else None)
    sone('down', lambda r: ('E', 4) if r % 16 in (3, 4) else ('E', 0xF3) if r % 16 == 7 else ('E', 0xE8) if r % 16 == 9 else None); sone('up', lambda r: ('F', 4) if r % 16 in (3, 4) else ('F', 0xF3) if r % 16 == 7 else ('F', 0xE8) if r % 16 == 9 else None)
    sone('porta', lambda r: ('G', 8) if 16 <= r < 24 else None); sone('vib', lambda r: ('H', 0x46) if r % 16 == 2 else ('H', 0) if r % 16 > 2 else None); sone('finevib', lambda r: ('U', 0x4C) if r % 16 > 2 else None); sone('arp', lambda r: ('J', 0x37) if r % 16 > 2 else None)
    sone('retrig', lambda r: ('Q', 0x03) if r % 16 in (4, 5, 6) else ('Q', 0x23) if r % 16 in (9, 10) else None, ((0, 0x40, 2), (16, 0x50, 2), (32, 0x47, 2))); sone('trem', lambda r: ('R', 0x46) if r % 16 > 2 else None); sone('tempo', lambda r: ('T', 180) if r == 10 else ('A', 3) if r == 30 else None)
    sone('break', lambda r: ('C', 0) if r == 37 else None); sone('sloop', lambda r: ('S', 0xB0) if r == 8 else ('S', 0xB2) if r == 12 else None); sone('scut', lambda r: ('S', 0xC2) if r % 16 == 5 else None); sone('sdelay', lambda r: ('S', 0xD3) if r in (16, 32) else None); sone('offset', lambda r: ('O', 5) if r in (0, 16) else None, ((0, 0x40, 2), (16, 0x45, 2)))
    sone('vibvol', lambda r: ('H', 0x46) if r % 16 == 2 else ('K', 2) if r % 16 > 2 else None); sone('tremor', lambda r: ('I', 0x21) if r % 16 > 4 else None)
    for k, nch in enumerate((4, 8, 16)):
        ps = [{(r, c): (R.choice([None, R.randrange(3, 6) * 16 + R.randrange(12), 254]), R.randrange(0, 6), R.choice([None, None, R.randrange(65)]), *R.choice([(0, 0), ('D', 3), ('E', 2), ('F', 2), ('G', 5), ('H', 0x35), ('J', 0x47), ('O', 1), ('S', 0xC2)])) for r in range(64) for c in range(nch) if R.random() < .25} for _ in range(3)]
        T[f'mix{k}_{nch}'] = s3m(ps, (0, 1, 254, 2, 1), nch)
    return M, T

class Reference:
    def __init__(s): s.l = l = ctypes.CDLL('libopenmpt.so.0'); l.openmpt_module_create_from_memory2.restype = ctypes.c_void_p; l.openmpt_module_get_duration_seconds.restype = ctypes.c_double; l.openmpt_module_read_mono.restype = ctypes.c_size_t
    def play(s, d):
        l = s.l; m = ctypes.c_void_p(l.openmpt_module_create_from_memory2(d, ctypes.c_size_t(len(d)), None, None, None, None, None, None, None))
        if not m: return None, 0
        for k, v in ((2, 0), (3, 1), (4, 0)): l.openmpt_module_set_render_param(m, k, v)
        t = l.openmpt_module_get_duration_seconds(m); o = []; b = (ctypes.c_int16 * 4096)()
        while True:
            n = l.openmpt_module_read_mono(m, RATE, ctypes.c_size_t(4096), b)
            if not n: break
            o.append(np.frombuffer(b, '<i2', n).copy())
        l.openmpt_module_destroy(m); return np.concatenate(o).astype(float), t

TICK = RATE // 50                               # of 125 beats a minute, which all the random songs have
def track(a):
    """for each tick: how loud, and the pitch"""
    k = len(a) // TICK; x = a[:k * TICK].reshape(k, TICK); f = np.abs(np.fft.rfft(x * np.hanning(TICK), 8192, axis=1)); return np.sqrt((x ** 2).mean(1)), (f[:, 10:].argmax(1) + 10) * RATE / 8192

def alike(a, b):
    """the first tick from which three in a row differ in loudness or pitch, or None"""
    (la, pa), (lb, pb) = track(a), track(b); n = min(len(la), len(lb)); la, pa, lb, pb = la[:n], pa[:n], lb[:n], pb[:n]; loud = lb > lb.max() / 4; lb = lb * np.median(la[loud] / lb[loud]); top = np.maximum(la, lb)
    near = np.maximum.reduce([top, np.roll(top, 1), np.roll(top, -1), np.full(n, 5.)]); full = np.minimum(la, lb) > .85 * near       # a tick in which it ends has no clear pitch
    off = (np.abs(la - lb) > np.maximum(3, .15 * top)) | (full & (np.abs(pa / pb - 1) > .03)); off[0] = False; r = off[:-2] & off[1:-1] & off[2:]; return int(r.argmax()) if r.any() else None

TONE = [(bytes(int(100 * np.sin(2 * np.pi * i / 16)) & 255 for i in range(1600)), 0, 1600, 64, 0), (bytes((90 if i % 32 < 16 else -90) & 255 for i in range(1600)), 0, 1600, 40, 0), (bytes(int(100 * np.sin(2 * np.pi * i / 16)) & 255 for i in range(1600)), 0, 0, 64, 0)]
def nonsense(kind, seed):
    """one channel of notes, instruments and effects at random"""
    MF = [(0, 0x37), (1, 2), (2, 2), (3, 5), (3, 0), (4, 0x35), (4, 0), (5, 2), (6, 2), (7, 0x34), (10, 2), (10, 0x30), (12, 40), (9, 1), (14, 0x91), (14, 0xC2), (14, 0xD2), (14, 0x12), (14, 0x22), (14, 0xA2), (14, 0xB2)]
    SF = [('D', 3), ('D', 0x30), ('D', 0), ('D', 0xF2), ('D', 0x2F), ('E', 2), ('E', 0xF2), ('E', 0), ('F', 2), ('F', 0), ('G', 5), ('G', 0), ('H', 0x35), ('H', 0), ('J', 0x47), ('O', 1), ('S', 0xC2), ('S', 0xD2), ('K', 2), ('L', 2), ('R', 0x34), ('Q', 3), ('U', 0x35), ('V', 30), ('I', 0x21)]
    R = random.Random(seed); c = {(0, 0): (12, 1, 0, 0) if kind == 'mod' else (0x40, 1, None, 0, 0)}
    for r in range(1, 64):
        if R.random() < .45:
            fx = R.choice(MF if kind == 'mod' else SF) if R.random() < .6 else (0, 0); s = R.choice([0, 0, 1, 2, 3])
            c[r, 0] = (R.choice([None, R.randrange(6, 30)]), s, *fx) if kind == 'mod' else (R.choice([None, None, 0x30 + R.randrange(12), 0x40 + R.randrange(12), 254 if R.random() < .3 else None]), s, R.choice([None, None, None, R.randrange(8, 65)]), *fx)
    return mod([c], smp=TONE) if kind == 'mod' else s3m([c], smp=TONE)

def run(host, f, *a):
    out = f + '.raw'; r = subprocess.run([host, f, out, *map(str, a)], capture_output=True, text=True, timeout=60); h = r.stdout.split('\n')[0]
    return h, np.fromfile(out, np.uint8).astype(float) - 128 if r.returncode == 0 else None

def main():
    host, d = sys.argv[1:3]; os.makedirs(d, exist_ok=True); bad = 0; ref = Reference(); M, T = cases()
    for ext, S in (('mod', M), ('s3m', T)):
        for name, data in S.items():            # these with the length, and the tick if there is one channel at 125 beats
            f = f'{d}/{name}.{ext}'; open(f, 'wb').write(data); h, a = run(host, f); b, t = ref.play(data)
            if a is None or b is None: print('BAD', f, h); bad += 1; continue
            ms = int(h.split()[3]); at = None if name[:3] == 'mix' or name in ('speed', 'tempo') else alike(a, b)
            if at is not None or abs(ms / 1000 - t) > .05 or not -RATE // 50 < len(b) - len(a) < RATE // 5: bad += 1; print('BAD', f, 'row', None if at is None else at / 6, f'{ms / 1000:.2f} s, libopenmpt {t:.2f}')
        # songs of nonsense: both players have habits of old trackers that the other has not, and one in five may differ somewhere
        wrong = []
        for seed in range(1, 121): data = nonsense(ext, seed); f = f'{d}/n{seed}.{ext}'; open(f, 'wb').write(data); h, a = run(host, f); at = alike(a, ref.play(data)[0]); wrong += [] if at is None else [seed]
        print(ext, 'nonsense:', len(wrong), 'of 120 differ from libopenmpt somewhere'); bad += len(wrong) > 26
    t = np.arange(30000); n = 0
    for rate in (8000, 11025, 16000, 22050, 32000, 44100, 48000):
        for bits in (8, 16, 24, 32):
            for ch in (1, 2):
                x = .6 * np.sin(2 * np.pi * 500 * t / rate); y = np.stack([x] * ch, 1) * (1 << bits - 1)
                raw = (y / 1 + 128).astype(np.uint8).tobytes() if bits == 8 else y.astype('<i4').view(np.uint8).reshape(-1, 4)[:, :bits // 8].tobytes()
                data = b'WAVEfmt ' + struct.pack('<IHHIIHH', 16, 1, ch, rate, rate * ch * bits // 8, ch * bits // 8, bits) + b'LIST\3\0\0\0abc\0data' + struct.pack('<I', len(raw)) + raw; f = f'{d}/w{rate}_{bits}_{ch}.wav'
                open(f, 'wb').write(b'RIFF' + struct.pack('<I', len(data)) + data); h, a = run(host, f); n += 1; r = int(h.split()[2]); want = 76.8 * np.sin(2 * np.pi * 500 * np.arange(len(a)) / r) if a is not None else 0
                # the best shift of less than two samples is allowed for the mean of several
                e = min(np.abs(a[50:-50] - 76.8 * np.sin(2 * np.pi * 500 * (np.arange(len(a)) + s) / r)[50:-50]).mean() for s in np.arange(-2, 2, .1)) if a is not None else 99
                if e > 3 or abs(len(a) / r - 30000 / rate) > .01 or abs(int(h.split()[3]) - 30000000 / rate) > 3: bad += 1; print('BAD', f, h, e, None if a is None else len(a) / r)
    for rate in (11025, 22050, 44100) if shutil.which('ffmpeg') else ():        # compressed to 4 bits by somebody else
        for ch in (1, 2):
            f = f'{d}/a{rate}_{ch}.wav'; x = (19660 * np.sin(2 * np.pi * 500 * np.arange(rate) / rate)).astype('<i2').repeat(ch).tobytes(); n += 1
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ar', str(rate), '-ac', str(ch), '-i', '-', '-c:a', 'adpcm_ima_wav', f], input=x, check=True); h, a = run(host, f); r = int(h.split()[2])
            e = min(np.abs(a[500:r - 500] - 76.8 * np.sin(2 * np.pi * 500 * (np.arange(len(a)) + s) / r)[500:r - 500]).mean() for s in np.arange(-2, 2, .1)) if a is not None else 99
            if e > 4 or abs(len(a) / r - 1) > .2: bad += 1; print('BAD', f, h, e)          # the last block is filled up
    print(len(M) + len(T) + 240 + n, 'files,', bad, 'wrong'); sys.exit(bad > 0)
if __name__ == '__main__': main()
