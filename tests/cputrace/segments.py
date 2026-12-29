import random,sys
# Loads of segment registers, good and bad ones, by every instruction that has them. In protected mode the
# descriptor tables hold one of each kind; a fault goes on behind the instruction, at the address in SS:F010.
r=random.Random(int(sys.argv[1])); pm=sys.argv[3]=='pm'; lv=sys.argv[4:]==['lv']
D=[(0xFFFF,0,0x9A0F),(0xFFFF,0,0x9201),(0xFFFF,0,0x1201),(0xFFFF,0,0x9001),(0xFFFF,0,0x980F),(0xFFFF,0,0x9A0F),(0xFFFF,0,0x9E0F),
   (0xFFFF,0,0xF201),(0xFFFF,0,0x8101),(0x00FF,0,0x9601),(0xFFFF,0,0x9301),(0xFFFF,0,0x1601),(0xFFFF,0,0xB201),(0xFFFF,0,0x8401)]
gone=r.choice([None,None,11,12,13]) if pm else None        # a gate that is not present: a double fault
s="cpu 286\norg 0\nstart: cli\nxor ax,ax\nmov ds,ax\nmov word [0x80],irq\nmov word [0x82],cs\n"
if pm:
    s+="lgdt [cs:gdtr]\nlidt [cs:idtr]\nsmsw ax\nor al,1\nlmsw ax\njmp 8:pstart\nalign 8\ngdt: dw 0,0,0,0\n"
    s+=''.join(" dw 0x%X,0x%X,0x%X,0\n"%d for d in D)
    s+="gdtr: dw %d\n dw gdt\n dw 0x000F\nidtr: dw 0x107\n dw idt\n dw 0x000F\nalign 8\nidt:\n"%(len(D)*8+7)
    for v in range(33): s+=" dw %s,8,0x%X,0\n"%('fault' if v in (8,10,11,12,13) else 'irq' if v==32 else 'bad',0x0600 if v==gone else 0x8600)
    s+="bad: hlt\npstart: mov ax,16\n"
else: s+="mov ax,0x1000\n"
s+="mov ds,ax\nmov es,ax\nmov ss,ax\nmov sp,0x8000\nmov word [0xF000],0\nmov word [0xF020],0\nmov word [0xF022],0\ncld\nmov si,0x100\nmov di,0x4000\nout 0xE0,al\nsti\n"
def sel():
    if not pm: return r.choice([0x1000,0x1000,0x1010,0x0FF0])
    return r.choice([16,16,88,0,3,r.randrange(1,len(D)+1)*8,r.randrange(1,len(D)+1)*8,r.randrange(1,len(D)+1)*8,r.randrange(0,160)])
for i in range(700):
    g=r.choice(['ds','es','ss','ds','es']); v=sel(); k=r.randrange(9); o=r.randrange(0x40)*2
    # in real mode the stack stays where it is, and DS too: the program needs them
    if not pm and g!='es': v=0x1000
    s+="mov word [ss:0xF010],L%d\n"%i; cut=len(s)
    s+={0:"mov ax,%d\nmov %s,ax"%(v,g),1:"push word %d\npop %s"%(v,g),2:"mov word [ss:0x%x],%d\nmov %s,[ss:0x%x]"%(o,v,g,o),
        3:"mov word [ss:0x%x],%d\nmov word [ss:0x%x],%d\n%s bx,[ss:0x%x]"%(o,r.randrange(65536),o+2,v,'les' if g!='ds' else 'lds',o),
        4:"mov ax,%s\nmov [ss:0x%x],%s\npush %s"%(g,o,g,g),5:"mov cx,%d\nmov %s,cx\nmov [es:di],cx\nmov dx,[si]"%(v,g),
        6:"mov ax,%d\nmov %s,ax\npush ax\npop bx"%(v,g),7:"mov ax,cs\nmov [ss:0x%x],cs\nxchg ax,bx"%o,8:"mov bp,0x%x\nmov word [bp],%d\nmov %s,[bp]\ninc bp"%(o,v,g)}[k]+"\n"
    # with INTR always high (lv) an interrupt is due during the load: it is behind STI, which lets one instruction by
    if lv:
        head,tail=s[:cut],s[cut:].split('\n'); q=[x for x,l in enumerate(tail) if l.startswith(('mov '+g+',','pop '+g,'les','lds'))]
        if q: tail.insert(q[0],'sti')
        s=head+'\n'.join(tail)
    s+="L%d: mov sp,0x8000\n"%i
    if r.randrange(3)==0: s+="mov ax,%s\nmov ds,ax\nmov es,ax\nmov ss,ax\nmov sp,0x8000\n"%('16' if pm else '0x1000')
s+="cli\nmov ax,%s\nmov ds,ax\npusha\npushf\nout 0xE4,al\nhlt\n"%('16' if pm else '0x1000')
s+="irq: push bp\nmov bp,sp\nand word [bp+6],0xFDFF\ninc word [ss:0xF000]\npop bp\niret\n"
s+="fault: push bp\nmov bp,sp\npush ax\nmov ax,[bp+2]\nadd [ss:0xF020],ax\nmov ax,[bp+4]\nadd [ss:0xF022],ax\nmov ax,[ss:0xF010]\nmov [bp+4],ax\npop ax\npop bp\nadd sp,2\niret\n"
s+="times 0xFFF0-($-$$) db 0xF4\njmp 0xF000:start\ntimes 0x10000-($-$$) db 0xF4\n"
open(sys.argv[2],'w').write(s)
