#!/usr/bin/env python3
"""Is the picture of svgatest.asm right? tests/svgacheck.py PICTURE.ppm [START]: compares it, dot by dot, with the
picture worked out here from the same rule and the palette in bios/vgapal.inc (6 bits a colour)."""
import re, sys
d = open(sys.argv[1], 'rb').read(); first = int(sys.argv[2]) if len(sys.argv) > 2 else 0
w, h = map(int, re.match(rb'P6\s+(\d+)\s+(\d+)\s+255\s', d).groups()); px = d[-3 * w * h:]
v = [int(x, 0) for l in open('bios/vgapal.inc') if 'db' in l for x in re.findall(r'0x[0-9A-Fa-f]+|\d+', l.split(';')[0].split('db', 1)[1])]
assert len(v) == 768, len(v)
pal = [bytes(c << 2 | c >> 4 for c in v[i * 3:i * 3 + 3]) for i in range(256)]
bad = 0
for y in range(480):
    m = y + first
    for x in range(640):
        c = 0 if m >= 480 else 15 if x in (0, 639) or m in (0, 479) else ((x + m) ^ (m >> 1)) & 255
        bad += px[3 * (y * w + x):][:3] != pal[c]
print('%dx%d, dots that are wrong: %d' % (w, h, bad)); sys.exit(bad != 0)
