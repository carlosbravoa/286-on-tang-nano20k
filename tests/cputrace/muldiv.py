import random,sys
r=random.Random(int(sys.argv[1])); pm=sys.argv[3]=='pm'
R=['ax','bx','cx','dx','bp']; M=['[si]','[di]','[si+2]','[di+5]','[si+0x101]','[di+0x33]','[si+1]']
s="cpu 286\norg 0\nstart: cli\nxor ax,ax\nmov ds,ax\nmov word [0],de\nmov word [2],cs\nmov word [0x34],gp\nmov word [0x36],cs\nmov word [0x80],irq\nmov word [0x82],cs\n"
if pm: s+="""lgdt [cs:gdtr]
lidt [cs:idtr]
smsw ax
or al,1
lmsw ax
jmp 8:pstart
align 8
gdt: dw 0,0,0,0
 dw 0xFFFF,0,0x9A0F,0
 dw 0xFFFF,0,0x9201,0
gdtr: dw 23
 dw gdt
 dw 0x000F
idtr: dw 0x107
 dw idt
 dw 0x000F
align 8
idt:
%rep 33
%if ($-idt)/8 == 0
 dw de,8,0x8600,0
%elif ($-idt)/8 == 13
 dw gp,8,0x8600,0
%elif ($-idt)/8 == 32
 dw irq,8,0x8600,0
%else
 dw bad,8,0x8600,0
%endif
%endrep
bad: hlt
pstart: mov ax,16
"""
else: s+="mov ax,0x1000\n"
s+="mov ds,ax\nmov es,ax\nmov ss,ax\nmov sp,0x8000\nmov word [0xF000],0\nmov word [0xF002],0\ncld\nmov si,0x100\nmov di,0x4000\n"
for x in R: s+="mov %s,%d\n"%(x,r.randrange(65536))
s+="out 0xE0,al\nsti\n"
def md(i,a,b,m,o):
    x=r.choice([b,'word '+m,'byte '+m,'bl','ch','dh']); q=r.choice(['div','idiv','div','idiv','mul','imul'])
    pre='' if r.random()<.4 else 'xor dx,dx\n' if r.random()<.5 else 'cwd\n'
    if r.random()<.3: pre+='mov ah,%d\n'%r.choice([0,0,1,255,127])
    t='%s %s'%(q,x) if r.random()<.85 else 'imul %s,%s,%s'%(a,r.choice([b,m]),r.choice(['7','-3','0x1234','-300']))
    return pre+'mov word [0xF006],e%d-b%d\nb%d: %s\ne%d:'%(i,i,i,t,i)+(' pushf\npop word %s'%m if r.random()<.3 else '')+'\nmov %s,ax\nmov [di+0x40],dx'%m
for i in range(2500):
    a,b=r.choice(R),r.choice(R); m=r.choice(M); k=r.randrange(34); o=r.choice(['add','sub','xor','and','or','adc','sbb'])
    s+=({0:"mov %s,%s"%(m,a),1:"mov %s,%s"%(a,m),2:"%s %s,%s"%(o,m,a),3:"%s %s,%s"%(o,a,m),4:"push %s\npop %s"%(a,b),
     5:"push %s\npush %s\npush word %s\npop %s\npop %s\npop %s"%(a,b,m,a,b,m),6:"xchg %s,%s"%(a,m),
     7:"push cx\nmov cx,%d\nrep movsw\npop cx\nmov si,%d\nmov di,%d"%(r.randrange(9),r.randrange(0x100,0x900),r.randrange(0x4000,0x4900)),
     8:"push cx\nmov cx,%d\nrep stosw\npop cx\nmov di,%d"%(r.randrange(9),r.randrange(0x4000,0x4900)),9:"call f%d"%r.randrange(3),
     10:"mov byte %s,%d"%(m,r.randrange(256)),11:"inc word %s\npushf\npop %s"%(m,a),12:"pusha\nadd word %s,7\npopa"%m,13:"enter 6,0\nmov [bp-2],ax\nleave",14:"mul word %s"%m,
     15:"mov %s,%s\nout 0x%x,al"%(m,a,r.choice([0xC4,0xCE,0xCF])),16:"mov %s,al\nin al,0x%x\nmov %s,al"%(m,r.choice([0x40,0x60]),r.choice(M)),
     17:"db 0xA3,0xFF,0xFF",18:"mov %s,%s\nmov %s,%s"%(m,a,b,m),19:"lock xchg %s,%s"%(a,m),20:"push word %s\npopf\nsti"%'0x0202',21:"shl word %s,3\nneg byte %s"%(m,r.choice(M))}.get(k) or md(i,a,b,m,o))+"\n"
s+="cli\npusha\npushf\nout 0xE4,al\nhlt\nf0: mov [si+4],ax\nret\nf1: push bx\npop word [di]\nret 0\nf2: pushf\npopf\nret\n"
s+="irq: inc word [0xF000]\niret\nde: push bp\nmov bp,sp\npush ax\nmov ax,[0xF006]\nadd [bp+2],ax\npop ax\ninc word [0xF004]\npop bp\niret\ngp: push bp\nmov bp,sp\nadd word [bp+%d],3\ninc word [0xF002]\npop bp\n%siret\n"%((4,"add sp,2\n") if pm else (2,""))
s+="times 0xFFF0-($-$$) db 0xF4\njmp 0xF000:start\ntimes 0x10000-($-$$) db 0xF4\n"
open(sys.argv[2],'w').write(s)
