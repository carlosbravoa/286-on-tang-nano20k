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
