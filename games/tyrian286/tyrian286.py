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
GAME_DIR is not changed. Needs ndisasm (nasm). No part of the game is in this program."""
import os,re,shutil,struct,subprocess,sys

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
    if F in ('FILE0001.EXE','SETUP.EXE'): print(F); d=program(flicker(d)); done.add(F)
    if F=='DPMI16BI.OVL': d=manager(d); done.add(F)
    open(os.path.join(dst,F),'wb').write(d)
if len(done)!=3: shutil.rmtree(dst); sys.exit('FILE0001.EXE, SETUP.EXE and DPMI16BI.OVL are not all in '+src)
print('ready:',dst)
