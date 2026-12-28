import sys,os,random,runpy
# stepped.py SEED OUT rm|pm tf|lv : the programs of events.py, tf = single step all the way, lv = INTR always high
seed,out,mode,kind=sys.argv[1:5]; sys.argv=['events.py',seed,out,mode]; runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)),'events.py')); r=random.Random(int(seed)*77+1)
L=open(out).read().split('\n'); a=L.index('sti'); b=L.index('cli',a); body=L[a+1:b]; body=body[:900]
X=["push ss\npop ss","mov bx,ss\nmov ss,bx","push word %s\npopf","sti\nnop","sti\npush ss\npop ss\nnop","cli\nsti\ncli","sti\ncs mov ax,[si]","sti\nlock xchg ax,[si]","sti\nes\ncs\nmov ax,[si]","sti\nsti\nnop",
   "pushf\npush cs\npush word %%%%n%d\niret\n%%%%n%d: nop","sti\nmov bx,ss\nmov ss,bx\nmov cx,3\nrep movsw","sti\npushf\npopf\ninc ax","push word %s\npopf\nmov bx,ss\nmov ss,bx\ninc ax"]
new=[]; skip=False
fl='0x0302' if kind=='tf' else '0x0202'
for i,l in enumerate(body):
    new.append(l)
    if r.random()<.35 and not l.endswith(':'):
        x=r.choice(X)
        if 'iret' in x: x="pushf\npush cs\npush word nn%d\niret\nnn%d: nop"%(i,i)
        elif '%s' in x: x=x%fl
        new+=['push bx','push cx','push ax']+x.split('\n')+['pop ax','pop cx','pop bx']
s='\n'.join(L[:a+1])+'\n'+('push word 0x0302\npopf\n' if kind=='tf' else '')+'\n'.join(new)+'\n'+'\n'.join(L[b:])
if kind=='tf': s=s.replace('and word [bp+6],0xFEFF\n','').replace('trap: push bp','trap: push bp',1).replace('dw trap,8','dw trap,8')
else: s=s.replace('irq: inc word [0xF000]\niret','irq: push bp\nmov bp,sp\nand word [bp+6],0xFDFF\ninc word [0xF000]\npop bp\niret')
open(out,'w').write(s)
