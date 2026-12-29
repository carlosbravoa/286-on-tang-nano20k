import random,re,subprocess,sys
# pointers.py SEED OUT rm|pm [lv]: LES, LDS, BOUND, CALL and JMP far through memory, PUSH of a word in memory and
# loads of segment registers, each with the next instruction using what was loaded; operands at odd addresses and at
# the end of the segment (a fault: every faulting form has 3 bytes, which the handler of events.py skips).
import os
seed,out,mode=sys.argv[1:4]; lv=sys.argv[4:]==['lv']; r=random.Random(int(seed)+7000); pm=mode=='pm'
subprocess.run([sys.executable,os.path.join(os.path.dirname(os.path.abspath(__file__)),'events.py'),seed,out,mode],check=True)
L=open(out).read().split('\n'); a=L.index('sti',L.index('out 0xE0,al')); b=max(i for i,l in enumerate(L) if l=='cli')
D,C=(16,8) if pm else (0x1000,0xF000)
new=['jmp near far_end','far_a: inc dx','retf','far_b: push bp','pop bp','retf 0','far_end:']
for i in range(900):
    o=r.choice([0,1,2,3,0x10,0x21,0x40,0x55,0x7C]); g=r.choice(['si','di']); w=r.randrange(65536); e=r.choice([D,D,D,0,D|3] if pm else [D,w,0xB800,0,0x2000])
    p='mov word [%s+%d],%d\nmov word [%s+%d],%d\n'%(g,o,w,g,o+2,e); q='mov word [%s+%d],%%s\nmov word [%s+%d],%d\n'%(g,o,g,o+2,C)
    x={0:p+'les bx,[%s+byte %d]\nmov cx,es\nadd dx,bx'%(g,o),1:p+'les %s,[%s+byte %d]\npush es\npop ax'%(r.choice(['ax','bx','cx','dx','bp']),g,o),
       2:'mov word [%s+%d],%d\nmov word [%s+%d],%d\nlds bx,[%s+byte %d]\nmov ax,[si]\nadd dx,bx'%(g,o,w,g,o+2,D,g,o),
       3:q%'far_a'+'call far [%s+byte %d]\nmov ax,dx'%(g,o),4:q%'far_b'+'call far [%s+byte %d]\ninc ax'%(g,o),
       5:q%('n%d'%i)+'jmp far [%s+byte %d]\nhlt\nn%d: inc cx'%(g,o,i),
       6:'mov ax,%d\nmov word [%s+%d],-%d\nmov word [%s+%d],%d\nbound ax,[%s+byte %d]\nmov cx,ax'%(r.randrange(-50,50),g,o,r.randrange(50,900),g,o+2,r.randrange(50,900),g,o),
       7:'push word [%s+byte %d]\npop cx'%(g,o),8:'push word [%s+byte %d]\npush word [%s]\npop ax\npop dx\nadd ax,dx'%(g,o,g),
       9:'push bp\nmov bp,sp\npush word [bp]\npop bx\npop bp',
       10:p+'mov es,[%s+byte %d]\nmov ax,es\nmov cx,[%s]'%(g,o+2,g),11:'mov ax,%d\nmov es,ax\nmov [es:di],dx\nmov cx,[es:di+1]'%D,
       12:'mov ax,%d\nmov es,ax\nmov es,ax\nes\nlodsb\nmov si,0x100'%D,13:'mov cx,%d\nmov ss,cx\nmov [bp],ax\npush ax\npop bx'%D if not pm else 'mov cx,%d\nmov ss,cx\npush ax\npop bx'%D,
       14:'push %d\npop es\nstosw\nmov di,0x4000'%D,15:'mov ax,%d\nmov ds,ax\nmov dx,[%s+%d]'%(D,g,o),
       16:'push %s\nmov %s,0x%x\n%s\nmov %s,0\npop %s'%(g,g,r.randrange(0xFFF8,0x10000),r.choice(['les dx,[%s+byte 0]','push word [%s+byte 0]\npop dx','les cx,[%s+byte 1]'])%g,g,g),
       17:'push sp\npop ax\npush word [ss:0xF100]\npop word [ss:0xF102]'}[r.randrange(18)]
    if r.randrange(4)==0: x='sti\n'+x
    new+=(x+'\npushf\npop word [ss:0xF104]\nmov [ss:0xF106],%s\nmov [ss:0xF108],bx\nmov [ss:0xF10A],es'%r.choice(['ax','cx','dx'])).split('\n')
    if r.randrange(8)==0: new+=['push %d'%D,'pop es']
s='\n'.join(L[:a+1]+new+['mov ax,%d'%D,'mov ds,ax']+L[b:])
s=re.sub(r'\[(\w+)\+byte (\d+)\]',r'[byte \1+\2]',s)
if lv: s=s.replace('irq: inc word [0xF000]\niret','irq: push bp\nmov bp,sp\nand word [bp+6],0xFDFF\ninc word [ss:0xF000]\npop bp\niret')
open(out,'w').write(s)
