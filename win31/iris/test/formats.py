#!/usr/bin/env python3
"""formats.py HOST DIR [PART PARTS] - every kind of file, compared with Pillow.  Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later"""
import io, os, struct, subprocess, sys, zlib
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
HOST, D = os.path.abspath(sys.argv[1]), sys.argv[2]
os.makedirs(D, exist_ok=True); rng = np.random.default_rng(5); bad = 0; done = 0
PART, PARTS = map(int, sys.argv[3:5]) if len(sys.argv) > 4 else (0, 1)

def picture(w, h):
    y, x = np.mgrid[0:h, 0:w]
    a = np.stack([120 + 90*np.sin(x/61 + y/90), 110 + 80*np.sin(y/47), 140 + 100*np.cos((x - y)/70)], -1)
    im = Image.fromarray(a.clip(0, 255).astype('u1')); d = ImageDraw.Draw(im)
    for _ in range(14):
        px, py, s = int(rng.integers(0, w)), int(rng.integers(0, h)), int(rng.integers(4, max(6, w//5)))
        d.ellipse([px, py, px + s, py + s], fill=tuple(int(v) for v in rng.integers(0, 256, 3)))
    return im.filter(ImageFilter.GaussianBlur(.8))

def run(name, data, *opt):
    p = f'{D}/{name}'; open(p, 'wb').write(data)
    r = subprocess.run([HOST, *opt, p, p + '.ppm', p + '.256.ppm'], capture_output=True, text=True, timeout=30)
    if r.returncode: return r.returncode, None, None
    return 0, np.asarray(Image.open(p + '.ppm')).astype(int), np.asarray(Image.open(p + '.256.ppm')).astype(int)

def check(name, data, want, tol=0, mean=0.0, opt=('-f',)):
    global bad, done
    done += 1
    if done % PARTS != PART: return
    e, a, q = run(name, data, *opt); want = np.asarray(want.convert('RGB')).astype(int)
    if e: bad += 1; print('BAD', name, 'error', e); return
    if a.shape != want.shape: bad += 1; print('BAD', name, 'size', a.shape, want.shape); return
    d = np.abs(a - want)
    if d.max() > tol or (mean and d.mean() > mean): bad += 1; print('BAD', name, 'differs: most', d.max(), 'mean %.2f' % d.mean()); return
    n = len(np.unique(a.reshape(-1, 3), axis=0))
    grey = (a[..., 0] == a[..., 1]).all() and (a[..., 0] == a[..., 2]).all() and n > 64     # a VGA has 64 greys
    if n <= 236 and not grey and (a != q).any(): bad += 1; print('BAD', name, 'has', n, 'colours, not kept')
    # with the error spread, small areas keep their mean colour
    h, w = a.shape[0]//16*16, a.shape[1]//16*16
    if (n > 236 or grey) and h and w:
        m = lambda z: z[:h, :w].reshape(h//16, 16, w//16, 16, 3).mean((1, 3))
        x = np.abs(m(a) - m(q))
        if x.mean() > 3: bad += 1; print('BAD', name, '256 colours: mean error %.1f most %.1f' % (x.mean(), x.max()))

def save(im, fmt, **k):
    b = io.BytesIO(); im.save(b, fmt, **k); return b.getvalue()

def box(im, w, h):      # as scale.c: whole source points
    a = np.asarray(im.convert('RGB')).astype(int); H, W = a.shape[:2]
    ys = [H*i//h for i in range(h + 1)]; xs = [W*i//w for i in range(w + 1)]
    a = np.add.reduceat(a, xs[:-1], 1) / np.diff(xs)[None, :, None]; a = np.add.reduceat(a, ys[:-1], 0) / np.diff(ys)[:, None, None]
    return Image.fromarray((a + .5).clip(0, 255).astype('u1'))

# ---- PNG, written here: PIL does not make all kinds ----
def png(w, h, depth, ctype, lace, rows, extra=b'', level=6, split=1000, strategy=0):
    def ch(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    n = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[ctype]; bpp = max(1, n*depth//8); out = bytearray()
    passes = [(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)] if lace else [(0, 0, 1, 1)]
    for x0, y0, dx, dy in passes:
        sub = rows[y0::dy, x0::dx]
        if not sub.size: continue
        prev = None
        for i, r in enumerate(sub):
            v = r.reshape(-1)
            if depth == 16: b = v.astype('>u2').tobytes()
            elif depth == 8: b = v.astype('u1').tobytes()
            else: bits = ((v[:, None] >> np.arange(depth - 1, -1, -1)) & 1).reshape(-1).astype('u1'); b = np.packbits(bits).tobytes()
            b = np.frombuffer(b, 'u1').astype(int); u = prev if prev is not None else np.zeros_like(b)
            a = np.concatenate([np.zeros(bpp, int), b])[:len(b)]; c = np.concatenate([np.zeros(bpp, int), u])[:len(b)]; f = i % 5
            if f == 0: q = b
            elif f == 1: q = b - a
            elif f == 2: q = b - u
            elif f == 3: q = b - (a + u)//2
            else:
                p = a + u - c; pa, pb, pc = abs(p - a), abs(p - u), abs(p - c)
                q = b - np.where((pa <= pb) & (pa <= pc), a, np.where(pb <= pc, u, c))
            out += bytes([f]) + (q & 255).astype('u1').tobytes(); prev = b
    z = zlib.compressobj(level, zlib.DEFLATED, 15, 9, strategy); z = z.compress(bytes(out)) + z.flush()
    return b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, depth, ctype, 0, 0, lace)) + ch(b'gAMA', b'\0\0\xb1\x8f') + extra + b''.join(ch(b'IDAT', z[i:i + split]) for i in range(0, len(z), split)) + ch(b'IEND', b'')

def white(rgb, a, top=255):
    a = a[..., None] / top; return Image.fromarray((rgb*a + 255*(1 - a) + .5).astype('u1'))

def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))

for w, h in ((101, 67), (1, 1), (5, 3), (200, 9)):
    im = picture(w, h); rgb = np.asarray(im).astype(int)
    for lace in (0, 1):
        t = f'{w}x{h}l{lace}'
        check(f'rgb8-{t}.png', png(w, h, 8, 2, lace, rgb), im)
        check(f'rgb16-{t}.png', png(w, h, 16, 2, lace, rgb*256 + 77), im)
        al = rng.integers(0, 256, (h, w)); al[:h//2] = 255
        check(f'rgba8-{t}.png', png(w, h, 8, 6, lace, np.dstack([rgb, al])), white(rgb, al), 1)
        check(f'rgba16-{t}.png', png(w, h, 16, 6, lace, np.dstack([rgb, al])*257), white(rgb, al), 1)
        g = np.asarray(im.convert('L')).astype(int)
        check(f'ga8-{t}.png', png(w, h, 8, 4, lace, np.dstack([g, al])), white(np.dstack([g]*3), al), 1)
        check(f'ga16-{t}.png', png(w, h, 16, 4, lace, np.dstack([g, al])*257), white(np.dstack([g]*3), al), 1)
        for dep in (1, 2, 4, 8, 16):
            top = (1 << dep) - 1; v = g*top//255
            check(f'g{dep}-{t}.png', png(w, h, dep, 0, lace, v[..., None]), Image.fromarray((v*255//top if dep < 16 else v >> 8).astype('u1')))
            key = int(v[0, 0]); z = np.where(v == key, 255, v*255//top if dep < 16 else v >> 8)
            check(f'g{dep}t-{t}.png', png(w, h, dep, 0, lace, v[..., None], chunk(b'tRNS', struct.pack('>H', key))), Image.fromarray(z.astype('u1')))
            if dep == 16: continue
            plte = rng.integers(0, 256, (1 << dep, 3)).astype('u1'); i = rng.integers(0, 1 << dep, (h, w))
            check(f'p{dep}-{t}.png', png(w, h, dep, 3, lace, i[..., None], chunk(b'PLTE', plte.tobytes())), Image.fromarray(plte[i]))
            tr = rng.integers(0, 256, 1 << dep)
            check(f'p{dep}t-{t}.png', png(w, h, dep, 3, lace, i[..., None], chunk(b'PLTE', plte.tobytes()) + chunk(b'tRNS', bytes(tr.astype('u1')))), white(plte[i].astype(int), tr[i]), 1)
        key = rgb[0, 0]; z = np.where((rgb == key).all(-1)[..., None], 255, rgb)
        check(f'rgbt-{t}.png', png(w, h, 8, 2, lace, rgb, chunk(b'tRNS', struct.pack('>HHH', *map(int, key)))), Image.fromarray(z.astype('u1')))
im = picture(300, 260); rgb = np.asarray(im)
for level, strat in ((0, 0), (1, 0), (9, 0), (6, zlib.Z_HUFFMAN_ONLY), (6, zlib.Z_RLE), (6, zlib.Z_FIXED)):
    for split in (1, 7, 8192, 10**6): check(f'z{level}{strat}{split}.png', png(300, 260, 8, 2, 0, rgb.astype(int), b'', level, split, strat), im)
big = picture(1000, 700); check('big.png', save(big, 'PNG'), big)
for lace in (0,): check('fit.png', save(big, 'PNG'), box(big, 640, 448), 1, opt=('-b', '640x480'))
check('fit2.png', save(big, 'PNG'), box(big, 200, 140), 1, opt=('-b', '200x200'))

# ---- GIF, BMP ----
for w, h in ((101, 67), (1, 1), (320, 200)):
    for n in (2, 4, 16, 200, 256):
        p = picture(w, h).quantize(n)
        for lace in (0, 1): check(f'g{n}-{w}l{lace}.gif', save(p, 'GIF', interlace=lace), p)
    noise = Image.fromarray(rng.integers(0, 256, (h, w)).astype('u1')); d = save(noise, 'GIF'); check(f'noise{w}.gif', d, Image.open(io.BytesIO(d)))
    im = picture(w, h)
    for m in ('1', 'L', 'P', 'RGB', 'RGBA'):
        q = im.quantize(256) if m == 'P' else im.convert(m); d = save(q, 'BMP'); check(f'{m}-{w}.bmp', d, Image.open(io.BytesIO(d)).convert('RGB'))
    rgb = np.asarray(im).astype(int)
    def bmp(bits, body, comp=0, pal=b'', masks=b'', hh=h): 
        off = 54 + len(pal) + len(masks); return struct.pack('<2sIIIIiiHHIIiiII', b'BM', off + len(body), 0, off, 40, w, hh, 1, bits, comp, len(body), 0, 0, 0, 0) + masks + pal + body
    pad = lambda b: b + b'\0'*(-len(b) % 4)
    for r, g, b, comp in ((5, 5, 5, 0), (5, 6, 5, 3)):
        v = (rgb[..., 0] >> (8 - r)) << (g + b) | (rgb[..., 1] >> (8 - g)) << b | rgb[..., 2] >> (8 - b)
        ms = [((1 << r) - 1) << (g + b), ((1 << g) - 1) << b, (1 << b) - 1]
        want = np.stack([(rgb[..., i] >> (8 - k))*255//((1 << k) - 1) for i, k in enumerate((r, g, b))], -1)
        check(f'16-{g}-{w}.bmp', bmp(16, b''.join(pad(v[i].astype('<u2').tobytes()) for i in range(h - 1, -1, -1)), comp, masks=struct.pack('<III', *ms) if comp else b''), Image.fromarray(want.astype('u1')))
    check(f'down-{w}.bmp', bmp(24, b''.join(pad(rgb[i, :, ::-1].astype('u1').tobytes()) for i in range(h)), hh=-h), im)
    for bits in (4, 8):
        n = 1 << bits; q = im.quantize(n); a = np.asarray(q); pl = np.array(q.getpalette()[:n*3] + [0]*(n*3))[:n*3].reshape(-1, 3); body = bytearray()
        for i in range(h - 1, -1, -1):
            r = a[i]; j = 0
            while j < w:
                k = 1
                while j + k < w and r[j + k] == r[j] and k < 255: k += 1
                if k == 1 and w - j >= 7:
                    seg = r[j:j + 7]; body += b'\0\x07' + (bytes(seg) + b'\0' if bits == 8 else bytes([seg[0] << 4 | seg[1], seg[2] << 4 | seg[3], seg[4] << 4 | seg[5], seg[6] << 4])); k = 7
                else: body += bytes([k, r[j] if bits == 8 else r[j]*17])
                j += k
            body += b'\0\0'
        body += b'\0\1'
        check(f'rle{bits}-{w}.bmp', bmp(bits, bytes(body), 1 if bits == 8 else 2, b''.join(bytes([int(c[2]), int(c[1]), int(c[0]), 0]) for c in pl)), q)

# ---- JPEG ----
for w, h in ((203, 131), (8, 8), (1, 1), (17, 40), (640, 480)):
    im = picture(w, h)
    for q in (30, 75, 95):
        for sub in (0, 1, 2):
            for prog in (0, 1):
                d = save(im, 'JPEG', quality=q, subsampling=sub, progressive=bool(prog)); ref = Image.open(io.BytesIO(d)).convert('RGB')
                # Pillow smooths colour that has fewer points; here it is repeated
                check(f'{w}q{q}s{sub}p{prog}.jpg', d, ref, 6 if not sub else 140, 0.8 if not sub else 3 if w > 20 else 9)
    for k in ({'restart_marker_blocks': 3}, {'restart_marker_rows': 1}, {'optimize': True}):
        for prog in (0, 1):
            d = save(im, 'JPEG', quality=80, subsampling=0, progressive=bool(prog), **k); check(f'{w}{list(k)[0]}{prog}.jpg', d, Image.open(io.BytesIO(d)), 6, 0.8)
    for prog in (0, 1):
        d = save(im.convert('L'), 'JPEG', quality=85, progressive=bool(prog)); check(f'{w}grey{prog}.jpg', d, Image.open(io.BytesIO(d)), 6, 0.8)
        d = save(im.convert('CMYK'), 'JPEG', quality=92, progressive=bool(prog))
        c = 255 - np.asarray(Image.open(io.BytesIO(d))).astype(int) if 1 else 0
        check(f'{w}cmyk{prog}.jpg', d, Image.fromarray((c[..., :3]*c[..., 3:]//255).astype('u1')), 8, 1.2)
    for o in range(1, 9):
        ex = Image.Exif(); ex[0x112] = o; ex[0x10F] = 'Camera'
        for prog in (0, 1):
            d = save(im, 'JPEG', quality=85, subsampling=0, exif=ex, progressive=bool(prog)); z = Image.open(io.BytesIO(d))
            t = {2: 0, 3: 3, 4: 1, 5: 5, 6: 4, 7: 6, 8: 2}.get(o); z = z.convert('RGB'); z = z.transpose(t) if t is not None else z
            check(f'{w}o{o}p{prog}.jpg', d, z, 6, 0.8)
hard = Image.fromarray((rng.integers(0, 2, (64, 96, 3))*255).astype('u1')); stripes = Image.fromarray(np.dstack([np.tile([0, 255], (64, 48))]*3).astype('u1'))
for n, im in enumerate((hard, stripes)):
    for prog in (0, 1): d = save(im, 'JPEG', quality=95, subsampling=0, progressive=bool(prog)); check(f'hard{n}{prog}.jpg', d, Image.open(io.BytesIO(d)), 8, 1)
big = picture(1601, 1203)
for bw, bh in ((640, 480), (400, 300), (300, 300), (150, 150), (90, 90)):
    s = min(bw/1601, bh/1203); tw, th = (bw, 1203*bw//1601) if 1203*bw//1601 <= bh else (1601*bh//1203, bh)
    for sub in (0, 2):
        for prog in (0, 1): check(f'small{bw}s{sub}p{prog}.jpg', save(big, 'JPEG', quality=90, subsampling=sub, progressive=bool(prog)), box(big, tw, th), 255, 4, opt=('-b', f'{bw}x{bh}'))
check('lowmem.jpg', save(big, 'JPEG', quality=90, progressive=True), box(big, 401, 301), 255, 4, opt=('-b', '640x480', '-m', '2300000'))
print(done, 'files,', bad, 'wrong'); sys.exit(bad > 0)
