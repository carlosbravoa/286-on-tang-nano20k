# Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later
import sys, re
sys.argv=['x',sys.argv[1],sys.argv[2],'none','0','1','1']
exec(open('screen.py').read().split('t0 = time.time(); n = 0; err = []')[0])
c=B.c; n=[0]; hot=collections.Counter(); 
def h(u,a,s,d): n[0]+=1; hot[a]+=1
R.seed(5); f8=Font(R,16,8,8); fp=Font(R,16,3,12); st=b'The quick brown fox jumps over the lazy dog, 0123456789 and so on'[:60]
def cost(name,px,f):
    hk=c.u.hook_add(UC_HOOK_CODE,h); n[0]=0; hot.clear(); f(); c.u.hook_del(hk)
    print(f'{name:34} {n[0]:8} instructions  {px:7} points  {n[0]/px:.2f} each'); 
    g=collections.Counter()
    for a,k in hot.items():
        sel=[s for s in B.d.sels if c.seg[s][0]<=a<c.seg[s][0]+65536]
        g[re.sub(r'\+.*','',B.d.sym(B.d.sels.index(sel[0])+1,a-c.seg[sel[0]][0]).split('(')[-1]) if sel else 'other']+=k
    print('      ',', '.join(f'{x} {k}' for x,k in g.most_common(7)))
    if 0:
        base=[k for k,v in c.seg.items() if v[0]==0]
        for a,k in hot.most_common(14):
            sel=[s for s in B.d.sels if c.seg[s][0]<=a<c.seg[s][0]+65536]; i=a-c.seg[sel[0]][0] if sel else a
            ins=next(c.md.disasm(bytes(c.u.mem_read(a,8)),0)); print('    ',k,B.d.sym(B.d.sels.index(sel[0])+1,i) if sel else hex(a),ins.mnemonic,ins.op_str)
def txt(fo,bk,opt=0):
    w=sum(fo.wid[b-32] for b in st); return w*16, lambda: B.d('ExtTextOut',B.screen.ptr,8,96,B.mem('clip',rect(0,0,640,480)),B.mem('str',st),60,fo.on(B),B.mem('dm',drawmode(13,bk)),B.mem('xf',bytes(24)),None,B.mem('ob',rect(8,96,8+w,112)) if opt else None,opt)
for nm,fo in (('8 wide',f8),('proportional -v',fp)):
    for bk in (2,1): p,g=txt(fo,bk); cost(f'text {nm} {"opaque" if bk==2 else "transp."}',p,g)
br=B.mem('brush',brush([7]*64,[255]*8,0,8)); dm=B.mem('dm',drawmode())
cost('fill 200x100',20000,lambda:B.d('BitBlt',B.screen.ptr,10,10,None,0,0,200,100,('d',0xF00000),br,dm))
cost('dither 200x100',20000,lambda:B.d('BitBlt',B.screen.ptr,10,10,None,0,0,200,100,('d',0xF00000),B.mem('brush',brush([1,2,3,4,5,6,7,8]*8,[255]*8,0,0)),dm))
cost('scroll 400x300',120000,lambda:B.d('BitBlt',B.screen.ptr,10,10,B.screen.ptr,10,26,400,300,('d',0xCC0000),None,dm))
cost('icon mono 32x32 AND',1024,lambda:B.d('BitBlt',B.screen.ptr,10,10,mono[1].ptr,0,0,32,32,('d',0x880000),None,dm))
cost('icon color 32x32 XOR',1024,lambda:B.d('BitBlt',B.screen.ptr,10,10,col[1].ptr,0,0,32,32,('d',0x660000),None,dm))
cost('hline 300',300,lambda:B.d('Output',B.screen.ptr,18,2,B.mem('pts',struct.pack('<4h',5,5,305,5)),B.mem('pen',color(0)+b'\0\0'),None,dm,B.mem('clip',rect(0,0,640,480))))
cost('vline 300',300,lambda:B.d('Output',B.screen.ptr,18,2,B.mem('pts',struct.pack('<4h',5,5,5,305)),B.mem('pen',color(0)+b'\0\0'),None,dm,B.mem('clip',rect(0,0,640,480))))
cost('one point',1,lambda:B.d('Pixel',B.screen.ptr,5,5,('d',7),dm))
