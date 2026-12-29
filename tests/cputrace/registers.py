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
gdtr: dw 23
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
R8=['al','ah','bl','bh','cl','ch','dl','dh']; SH=['rol','ror','rcl','rcr','shl','shr','sar']
def imm(): return r.choice([0,1,2,0x7F,0x80,0xFF,0x7FFF,0x8000,0xFFFF,0xFF80,r.randrange(65536)])
for i in range(1400):
    a,b=r.choice(R),r.choice(R); c,d=r.choice(R8),r.choice(R8); m=r.choice(M); k=r.randrange(24); o=r.choice(['add','sub','xor','and','or','adc','sbb','cmp']); h=r.choice(SH)
    q=r.choice(['clc','stc','cmc','add ax,bx'])
    s+={0:"%s\n%s %s,1"%(q,h,a),1:"%s\n%s %s,1"%(q,h,c),2:"%s\n%s word %s,1"%(q,h,m),3:"%s\n%s byte %s,1"%(q,h,m),
     4:"neg %s"%a,5:"neg %s"%c,6:"not %s"%a,7:"not %s"%c,8:"neg word %s"%m,9:"not byte %s"%m,
     10:"%s\n%s %s,%d"%(q,o,a,imm()),11:"%s\n%s %s,%d"%(q,o,c,imm()&255),12:"%s\n%s %s,byte %d"%(q,o,a,r.randrange(-128,128)),
     13:"%s\n%s word %s,%d"%(q,o,m,imm()),14:"%s\n%s byte %s,%d"%(q,o,m,imm()&255),
     15:"%s\n%s %s,%d"%(q,h,a,r.randrange(0,33)),16:"push cx\nmov cl,%d\n%s\n%s %s,cl\npop cx"%(r.randrange(0,33),q,h,r.choice(['ax','dl','bx',"word "+m])),
     17:"push es\nmov %s,ds\nmov es,%s\nmov [es:di],%s\npop es"%(a,a,b),18:"mov %s,es\nmov %s,ss"%(m,a),19:"push es\nmov word %s,ds\nmov es,%s\nmov %s,[es:di]\npop es"%(m,m,b),
     20:"xchg %s,%s"%(a,b),21:"xchg %s,%s\nxchg ax,%s"%(c,d,b),22:"mov %s,%d\ntest %s,%d\nmul %s"%(a,imm(),c,imm()&255,d),
     23:"inc %s\ndec %s\ntest %s,%d\nimul %s"%(c,d,b,imm(),b)}[k]+"\npushf\npop word [0xF100]\nmov [0xF102],%s\n"%r.choice(['ax','bx','cx','dx'])
    if i%7==0: s+="push cx\nmov cx,ds\nmov ss,cx\nmov [0xF110],%s\npop cx\n"%a
s+="cli\npusha\npushf\nout 0xE4,al\nhlt\nf0: mov [si+4],ax\nret\nf1: push bx\npop word [di]\nret 0\nf2: pushf\npopf\nret\n"
s+="irq: inc word [0xF000]\niret\ngp: push bp\nmov bp,sp\nadd word [bp+%d],3\ninc word [0xF002]\npop bp\n%siret\n"%((4,"add sp,2\n") if pm else (2,""))
s+="times 0xFFF0-($-$$) db 0xF4\njmp 0xF000:start\ntimes 0x10000-($-$$) db 0xF4\n"
open(sys.argv[2],'w').write(s)
