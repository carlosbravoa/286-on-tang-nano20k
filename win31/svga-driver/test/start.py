# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
import sys, struct
from win286 import *
S=sys.argv[1]
c=CPU(); d=Driver(c,S+'/OBJ/DISPLAY.DRV')
print('init', d.init(), c.phys, c.blocks)
dev=c.alloc(200)
print('inquire', d('Enable',(dev,0),1,None,None,None)&0xffff, struct.unpack('<20h',c.read(dev,0,40)))
r=d('Enable',(dev,0),0,None,None,None); print('enable',r&0xffff, struct.unpack('<HHHHBBHHIIHHHHH',c.read(dev,0,struct.calcsize('<HHHHBBHHIIHHHHH'))), c.mode, c.log[-8:])
print(c.dac[:10].tolist(), c.dac[246:].tolist())
print(d('Disable',(dev,0)), c.mode)
c2=CPU(board=False); d2=Driver(c2,S+'/OBJ/DISPLAY.DRV'); print('other computer: init', d2.init())
# the two sets of pictures: numbers of bitmaps (type 2), groups of icons (14), groups of cursors (12) and named data
for v, new in (b'', 0), (b'vela', 1), (b'VELA', 1), (b'no', 0), (b'classical', 0):
    c = CPU(); c.look = v; d = Driver(c, S + '/OBJ/DISPLAY.DRV'); d.init(); dev = c.alloc(200)
    for f in 1, 0: d('Enable', (dev, 0), f, None, None, None)
    name = c.alloc(8); c.write(name, 0, b'OEMBIN\0'); n = 0
    for t in (0, 2), (0, 14), (0, 12), (name, 0):
        for i in [1, 2, 3, *range(32500, 32768)]:
            old = i in (1, 3) or i > 32647
            want = i + 4000 if new and (t == (0, 2) and (32734 <= i <= 32754 or i == 32759) or t == (0, 14) and 32513 <= i <= 32516) else i + 2000 if old else i
            r = d('GetDriverResourceID', i, t) & 0xFFFFFFFF; assert r == want, (v, t, i, r, want); n += 1
    print('look', v, n, 'numbers right')
