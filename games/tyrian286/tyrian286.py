#!/usr/bin/env python3
"""tyrian286.py GAME_DIR OUT_DIR: makes a copy of Tyrian 2000 that runs on an 80286.
Copyright (C) 2026 Carlos Bravo.  SPDX-License-Identifier: GPL-3.0-or-later

The game is 16-bit code for Borland's protected mode; it only uses some 386 instructions.
* FILE0001.EXE and SETUP.EXE: they become 286 code of the same length (rep movsd: a call to a rep movsw; long conditional jumps:
  a jump to a short one at the end of the segment).
* DPMI16BI.OVL: Borland's memory manager stops with "DPMI error (4004): unrecognized hardware" on a 286 board that is
  not in its table. Such a board is now taken for the usual kind: A20 through the keyboard controller, back to real mode
  through a CPU reset with CMOS byte 0Fh = 0Ah.
* FILE0001.EXE and SETUP.EXE again: the game's own option FLICKER is on from the start. Without it each frame waits for the
  screen and then restarts the timer of the music, which plays 14 % slow on a 60 Hz screen.
* FILE0001.EXE: background tiles with holes are drawn by runs of points, not point by point (tiles.asm).
GAME_DIR is not changed. Needs nasm and its ndisasm. No part of the game is in this program."""
import os,re,shutil,struct,subprocess,sys,tempfile

def program(d):
    u=lambda o,n=2:int.from_bytes(d[o:o+n],'little')
    ne=u(0x3c,4); assert d[ne:ne+2]==b'NE'; sh=u(ne+0x32) or 9; st=ne+u(ne+0x22); n=u(ne+0x1c)
    for s in range(n):
        e=st+8*s; off=u(e)<<sh; l=u(e+2); fl=u(e+4); al=u(e+6)
        if fl&1 or not off: continue
        code=bytearray(d[off:off+l]); add=bytearray(); base=l; cnt=dict(movsd=0,stosb=0,jcc=0)
        rel=b''
        if fl&0x100: k=u(off+l); rel=bytes(d[off+l:off+l+2+8*k])
        # real instructions only: ndisasm from several starts must agree that one begins there
        starts={}
        for st0 in range(0,24):
            for ln in subprocess.run(['ndisasm','-b16','-e',str(st0),'-o',str(st0),'-'],input=bytes(code),capture_output=True).stdout.decode().split('\n'):
                m=re.match(r'^([0-9A-F]{8})  ([0-9A-F]+)',ln)
                if m: starts[int(m[1],16)]=starts.get(int(m[1],16),0)+1
        tr=None
        for m in re.finditer(rb'\xf3\x66\xa5|\x66\xf3\xa5',bytes(code)):
            a=m.start()
            if tr is None: tr=base+len(add); add+=bytes.fromhex('D1E1F3A5C3')      # shl cx,1; rep movsw; ret
            code[a:a+3]=b'\xe8'+struct.pack('<H',(tr-a-3)&0xffff); cnt['movsd']+=1
        for m in re.finditer(rb'\x66\xf3\xaa',bytes(code)):
            # only if it is an instruction (another match is the end of a far call's address)
            a=m.start()
            if starts.get(a,0)<20: print('  not code:',s+1,hex(a)); continue
            code[a:a+3]=b'\xf3\xaa\x90'; cnt['stosb']+=1
        for m in re.finditer(rb'\x0f[\x80-\x8f]',bytes(code)):
            a=m.start()
            if starts.get(a,0)<20: continue
            t=(a+4+struct.unpack_from('<H',code,a+2)[0])&0xffff
            if t>=l or starts.get(t,0)<20: print('  doubtful jcc',s+1,hex(a),'->',hex(t),starts.get(t)); continue
            here=base+len(add); inv=0x70|((code[a+1]&15)^1)
            add+=bytes([inv,3,0xe9])+struct.pack('<H',(t-here-5)&0xffff)+b'\xe9'+struct.pack('<H',(a+4-here-8)&0xffff)
            code[a:a+4]=b'\xe9'+struct.pack('<H',(here-a-3)&0xffff)+b'\x90'; cnt['jcc']+=1
        if not add and not any(cnt.values()): continue
        print('segment',s+1,cnt,'added',len(add)); assert l+len(add)<=65535
        new=bytes(code+add)+rel
        if len(new)<=l+len(rel): d[off:off+len(new)]=new
        else:
            while len(d)%(1<<sh): d.append(0)
            off=len(d); d+=new; struct.pack_into('<H',d,e,off>>sh)
        struct.pack_into('<H',d,e+2,l+len(add))
        if al: struct.pack_into('<H',d,e+6,max(al,l+len(add)) if al<=l+len(add) else al)
    return d

def flicker(d):
    # where the options get their first values: five flags in a row of instructions, mov byte [flag],value; the third is FLICKER
    f=[]
    for m in re.finditer(rb'(?s)(?=\xc6\x06(..)\x00\xc6\x06(..)\x00\xc6\x06(..)\x00\xc6\x06(..)\x00\xc6\x06(..)\x01)',bytes(d)):
        v=[int.from_bytes(x,'little') for x in m.groups()]
        if [x-v[2] for x in v]==[3,4,0,1,2]: f.append(m.start())
    if len(f)!=1: sys.exit('the option FLICKER is not where this program expects it: %d places'%len(f))
    d[f[0]+14]=1; print('  FLICKER on, file offset',hex(f[0]+14))
    return d

def tiles(d):
    """the two upper layers of the background: see tiles.asm"""
    u=lambda o,n=2:int.from_bytes(d[o:o+n],'little')
    ne=u(0x3c,4); sh=u(ne+0x32) or 9; st=ne+u(ne+0x22); seg={}
    def find(s,name,rx,n=1):
        m=list(re.finditer(rb'(?s)'+rx,seg[s][0]))
        if len(m)!=n: sys.exit('the background code is not where this program expects it: %s, %d places'%(name,len(m)))
        return m
    def to(s,a): return (a+3+int.from_bytes(seg[s][0][a+1:a+3],'little'))&0xffff       # where the jump at a goes
    for s in (1,2):
        e=st+8*(s-1); off=u(e)<<sh; l=u(e+2); k=u(off+l)
        seg[s]=[bytearray(d[off:off+l]),bytearray(d[off+l+2:off+l+2+8*k])]
    a=seg[1][0]; b=seg[2][0]; opt={1:{},2:{}}; hook={1:[],2:[]}
    # layer 2, in segment 2
    m=find(2,'layer 2',rb'\x75\x15\x83\xef\x18\xfe\xcf.{16}\x80\x7c\xff\x00\x74\x03\xe9..\xb1\x1c')[0].start()
    opt[2].update(DONE=m+2,SOLID=to(2,m+29),RAW=m+32); hook[2].append((m+23,'full'))
    m=find(2,'layer 2, top',rb'\x3e\x8b\x76\x00\x09\xf6\x75\x03\xe9..\x01\xc6\x8b\x1c')[0].start()
    opt[2].update(TOPZERO=to(2,m+8),TOPRAW=m+11); hook[2].append((m+6,'top'))
    m=find(2,'layer 2, bottom',rb'\x3e\x8b\x76\x00\x09\xf6\x75\x03\xe9..\x88\xd9\x8b\x04')[0].start()
    opt[2].update(BOTZERO=to(2,m+8),BOTRAW=m+11); hook[2].append((m+6,'bottom'))
    # layer 3, in segment 1; program() has made its long conditional jumps into: jump to (a short one over the first of two jumps)
    m=find(1,'layer 3',rb'\x75\x17\x90\x90\x83\xef\x18\xfe\xcf.{16}\x80\x7c\xff\x00\xe9..\x90\xb1\x1c')[0].start(); t=to(1,m+29)
    opt[1].update(DONE=m+4,SOLID=to(1,t+2),RAW=to(1,t+5)); hook[1].append((m+25,'full'))
    for name,end in (('TOP',rb'\x03\xf0\x8b\x1c'),('BOT',rb'\x8a\xcb\x8b\x04')):
        m=find(1,'layer 3, '+name,rb'\x3e\x8b\x76\x00\x0b\xf6\xe9..\x90'+end)[0].start(); t=to(1,m+6)
        opt[1].update({name+'ZERO':to(1,t+2),name+'RAW':to(1,t+5)}); hook[1].append((m+6,dict(TOP='top',BOT='bottom')[name]))
    # the start of the game and the loading of a level
    p=find(1,'start',rb'\xc4\x3e(..)\x89\xf8\xa3(..)\xa1\2\xa3\2',3)
    hook[1].append((p[2].start()+9,'init'))
    m=find(1,'level',rb'\xc7\x86..\x01\x00\xc7\x86..\x01\x00\xeb\x04\xff\x86..\xc7\x86..\x01\x00\xeb\x04\xff\x86',3)[0].start()
    hook[1].append((m,'level')); opt[2]['COUNTER']=int.from_bytes(a[m+2:m+4],'little')
    # two words more at the end of the data
    e=st+8*(u(ne+14)-1); var=(u(e+6)+1)&~1
    if var+4>0xfff0: sys.exit('no room in the data segment')
    struct.pack_into('<H',d,e+6,var+4)
    here=os.path.dirname(os.path.abspath(__file__)); far={}
    for s in (2,1):
        code,rel=seg[s]; o=dict(opt[s],SEG=s,VAR=var,BASE=len(code),PTR2=int.from_bytes(p[1][1],'little'),PTR3=int.from_bytes(p[2][1],'little'))
        with tempfile.TemporaryDirectory() as t:
            subprocess.run(['nasm','-f','bin']+['-D%s=%d'%x for x in o.items()]+['-o',t+'/o',here+'/tiles.asm'],check=True); x=open(t+'/o','rb').read()
        n=x[0]; v=struct.unpack_from('<%dH'%n,x,2); at=dict(zip(('full','top','bottom','init','level','alloc','lock'),v)); x=x[2+2*n:]
        if s==2:
            far=at
            for w,q in (('alloc',15),('lock',18)): rel+=struct.pack('<BBHHH',3,1,at[w],1,q)     # GlobalAlloc, GlobalLock; module 1 is KERNEL
        for w,name in hook[s]:
            if name in ('init','level'): code[w:w+6]=bytes.fromhex('9AFFFF000090'); rel+=struct.pack('<BBHHH',3,0,w+1,2,far[name])
            else: code[w:w+3]=b'\xe9'+struct.pack('<H',(at[name]-w-3)&0xffff)
        code+=x; print('  segment',s,'tiles by runs, added',len(x),'length',len(code)); assert len(code)<=65535
    for s in (1,2):
        code,rel=seg[s]; e=st+8*(s-1)
        while len(d)%(1<<sh): d.append(0)
        off=len(d); d+=code+struct.pack('<H',len(rel)//8)+rel
        struct.pack_into('<HH',d,e,off>>sh,len(code)); struct.pack_into('<H',d,e+6,max(u(e+6),len(code)))
    return d

def manager(d):
    o=0x200+0x23b3; db=d.find(b'!!MACHINE_DB!!')
    if d[o:o+8]!=bytes.fromhex('B91000E83D003D00') or db<0: sys.exit('DPMI16BI.OVL: not the version this program knows')
    # an entry with: A20 by the keyboard controller (2, 2), reset with 0Ah (2)
    si=next(16+16*i for i in range(5,399) if d[db+16+16*i:db+23+16*i]==bytes([2,2,2,0,0,0,0]))
    d[o:o+8]=bytes([0xb9,0x10,0,0xbe,si&255,si>>8,0xeb,0x23e4-0x23bb])
    return d

if len(sys.argv)!=3: sys.exit(__doc__)
src,dst=sys.argv[1:]
if os.path.exists(dst): sys.exit(dst+' is there already')
want=re.compile(r'(?i)^(.*\.(dat|shp|lvl|snd|mus|pic|hdt|cdt|anm|bin|cfg|sav|awe|ovl|box|pcx)|demo\.\d|(tyrian|tyrian2|tyrian2k|file0001|rtm|setup)\.exe|helpme\.txt)$')
os.mkdir(dst); done=set()
for f in sorted(os.listdir(src)):
    p=os.path.join(src,f)
    if not os.path.isfile(p) or not want.match(f) or f.lower().startswith("unins"): continue
    F=f.upper(); d=bytearray(open(p,'rb').read())
    if F in ('FILE0001.EXE','SETUP.EXE'): print(F); d=program(flicker(d)); d=tiles(d) if F[0]=='F' else d; done.add(F)
    if F=='DPMI16BI.OVL': d=manager(d); done.add(F)
    open(os.path.join(dst,F),'wb').write(d)
if len(done)!=3: shutil.rmtree(dst); sys.exit('FILE0001.EXE, SETUP.EXE and DPMI16BI.OVL are not all in '+src)
print('ready:',dst)
