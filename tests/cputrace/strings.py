import random,sys
r=random.Random(int(sys.argv[1])); pm=sys.argv[3]=='pm'
R=['ax','bx','cx','dx','bp']; M=['[si]','[di]','[si+2]','[di+5]','[si+0x101]','[di+0x33]','[si+1]']
s="cpu 286\norg 0\nstart: cli\nxor ax,ax\nmov ds,ax\nmov word [0x34],gp\nmov word [0x36],cs\nmov word [0x80],irq\nmov word [0x82],cs\n"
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
 dw 0x4FFF,0,0x9201,0
gdtr: dw 31
 dw gdt
 dw 0x000F
idtr: dw 0x107
 dw idt
 dw 0x000F
align 8
idt:
%rep 33
%if ($-idt)/8 == 13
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
def st(i,m):
    q=r.choice(['movs','movs','movs','stos','stos','lods','lods','cmps','scas']); w=r.choice('bwww')
    near=[0xFFFF,0xFFFE,0xFFFD,0xFFF8,0xFFF9,0,1,2,3]
    es=pm and r.random()<.4
    e=lambda lo:r.choice(near) if r.random()<.25 else r.choice([0x4FFE,0x4FFF,0x5000,0x4FF9,0x4FF8]) if r.random()<.3 else r.randrange(lo,lo+0x800)
    rep=r.choice(['','rep ','rep ','rep ']) if q[0] in 'msl' and q!='scas' else r.choice(['','repe ','repne ','repe '])
    ov=r.choice(['','','es ']) if q in('movs','lods','cmps') else ''
    t='push es\n'+('push 24\npop es\n' if es else '')+r.choice(['cld','cld','std'])+'\npush si\npush di\npush cx\n'
    t+='mov si,%d\nmov di,%d\nmov cx,%d\n'%(e(0x100),e(0x4000),r.choice([0,1,1,2,3,5,9,17]))
    if r.random()<.4: t+='mov ax,%s\n'%r.choice(['[si]','[di+2]','0xF4F4'])
    t+='mov word [0xF008],e%d-b%d\nb%d: %s%s%s%s\ne%d:\n'%(i,i,i,ov,rep,q,w,i)
    t+='mov [0xF010],cx\nmov [0xF012],si\nmov [0xF014],di\nmov [0xF016],ax\npushf\npop word [0xF018]\ncld\npop cx\npop di\npop si\npop es'
    return t
for i in range(1500):
    a,b=r.choice(R),r.choice(R); m=r.choice(M); k=r.randrange(22) if r.random()<.4 else 99; o=r.choice(['add','sub','xor','and','or','adc','sbb'])
    s+=({0:"mov %s,%s"%(m,a),1:"mov %s,%s"%(a,m),2:"%s %s,%s"%(o,m,a),3:"%s %s,%s"%(o,a,m),4:"push %s\npop %s"%(a,b),
     5:"push %s\npush %s\npush word %s\npop %s\npop %s\npop %s"%(a,b,m,a,b,m),6:"xchg %s,%s"%(a,m),
     7:"push cx\nmov cx,%d\nrep movsw\npop cx\nmov si,%d\nmov di,%d"%(r.randrange(9),r.randrange(0x100,0x900),r.randrange(0x4000,0x4900)),
     8:"push cx\nmov cx,%d\nrep stosw\npop cx\nmov di,%d"%(r.randrange(9),r.randrange(0x4000,0x4900)),9:"call f%d"%r.randrange(3),
     10:"mov byte %s,%d"%(m,r.randrange(256)),11:"inc word %s\npushf\npop %s"%(m,a),12:"pusha\nadd word %s,7\npopa"%m,13:"enter 6,0\nmov [bp-2],ax\nleave",14:"mul word %s"%m,
     15:"mov %s,%s\nout 0x%x,al"%(m,a,r.choice([0xC4,0xCE,0xCF])),16:"mov %s,al\nin al,0x%x\nmov %s,al"%(m,r.choice([0x40,0x60]),r.choice(M)),
     17:"mov word [0xF008],3\ndb 0xA3,0xFF,0xFF",18:"mov %s,%s\nmov %s,%s"%(m,a,b,m),19:"lock xchg %s,%s"%(a,m),20:"push word %s\npopf\nsti"%'0x0202',21:"shl word %s,3\nneg byte %s"%(m,r.choice(M))}.get(k) or st(i,m))+"\n"
s+="cli\npusha\npushf\nout 0xE4,al\nhlt\nf0: mov [si+4],ax\nret\nf1: push bx\npop word [di]\nret 0\nf2: pushf\npopf\nret\n"
s+="irq: inc word [0xF000]\niret\ngp: push bp\nmov bp,sp\npush ax\nmov [0xF020],cx\nmov [0xF022],si\nmov [0xF024],di\nmov ax,[0xF008]\nadd [bp+%d],ax\npop ax\ninc word [0xF002]\npop bp\n%siret\n"%((4,"add sp,2\n") if pm else (2,""))
s+="times 0xFFF0-($-$$) db 0xF4\njmp 0xF000:start\ntimes 0x10000-($-$$) db 0xF4\n"
open(sys.argv[2],'w').write(s)
