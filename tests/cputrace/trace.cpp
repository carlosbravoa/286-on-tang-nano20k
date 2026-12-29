// The core alone, with 16 MB of RAM. Used by compare.py.
#include "Vspk286.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
// The next bus cycle as the CPU announces it a clock ahead (SPK286 as it comes does not).
template<class T> auto announced(T*d,unsigned&a,int)->decltype(d->next_known,true){ a=d->next_address; return d->next_known; }
template<class T> bool announced(T*,unsigned&,long){ return false; }
// ... and what it expects of ready: right or not, only next_known may depend on it.
template<class T> auto expect(T*d,bool x,int)->decltype(d->expect_ready,void()){ d->expect_ready=x; d->data_in_memory=d->data_in; }
template<class T> void expect(T*,bool,long){}
// tbt BIN WAITS IRQPERIOD TRACEFILE : every non-prefetch bus cycle goes to the trace. WAITS: 0,1,.. fixed; 9 = pseudo random 0-6
int main(int c,char**v){ int mode=atoi(v[2]), irq=atoi(v[3]); FILE*t=fopen(v[4],"w"); std::vector<unsigned char> m(1<<24,0xF4);
 FILE*f=fopen(v[1],"rb"); fread(&m[0xF0000],1,65536,f); fclose(f);
 for(int i=0;i<65536;i++) m[0xFF0000+i]=m[0xF0000+i];
 Vspk286*d=new Vspk286; d->timing_policy_request=2; d->execute_enable=1; d->reset=1; d->ready=0;
 for(int i=0;i<4;i++){d->clk=0;d->eval();d->clk=1;d->eval();} d->reset=0;
 long cyc=0,start=0; int w=0; unsigned rng=12345; int need=1; bool on=false; int ack=0; long irqs=0; bool told=false; unsigned told_a=0;
 while(cyc<4000000){ d->clk=0; if(irq<0) d->intr=on; else if(irq && on && cyc%irq==0) d->intr=1; d->eval();
  bool bv=d->bus_valid; int st=d->bus_status; unsigned a=d->address&0xFFFFFE;
  bool rdy= w>=(mode==9?need:mode);
  d->data_in= st==0 ? 0x2020 : (st==9 ? (a*7+3)&0xFFFF : m[a]|m[a+1]<<8); d->ready=bv&&rdy; expect(d,mode==9?(cyc*2654435761u>>13)&1:told,0); d->eval();
  if(bv&&told&&(st==5||st==6||st==0xD)&&told_a!=d->address){ printf("announced %06x, came %06x\n",told_a,(unsigned)d->address); return 1; }
  if(bv&&rdy){ rng=rng*1103515245+12345; need=(rng>>16)%7;
   if(st==0 && ++ack==2){ ack=0; if(irq>=0) d->intr=0; irqs++; }
   if(st!=0xD && on) fprintf(t,"%x %06x %d %04x\n",st,(unsigned)d->address,(int)d->bus_bhe_n,d->bus_write?(unsigned)d->data_out:(unsigned)d->data_in);
   if(d->bus_write){ if(st==0xA){ unsigned p=d->address&0xFFFF; if(p==0xE0){on=true;start=cyc;} if(p==0xE4){ unsigned long h=14695981039346656037UL; for(int i=0x10000;i<0x17000;i++) h=(h^m[i])*1099511628211UL; printf("cycles %ld irqs %ld faults %d hash %lx\n",cyc-start,irqs,m[0x1F002]|m[0x1F003]<<8,h); fclose(t); return 0; } }
    else { if(!(d->address&1)) m[a]=d->data_out; if(!d->bus_bhe_n) m[a+1]=d->data_out>>8; } } }
  w = bv&&!rdy ? w+1 : 0;
  told=announced(d,told_a,0);
  d->clk=1; d->eval(); cyc++; }
 puts("timeout"); return 1; }
