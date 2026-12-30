// Random traffic for the bridge and the planes together (tests/memory_test.sv): RAM, planes with their
// registers, the sound port, video, and resets of the CPU alone or of everything in the middle of accesses.
//   verilator --cc --exe --build -O3 --no-timing -Wno-fatal -Wno-lint --top-module top -Mdir build/obj_mem \
//     $PWD/tests/memory_test.sv rtl/ega_planes.sv rtl/sdram_bridge.sv $PWD/tests/memory_test.cpp
//   build/obj_mem/Vtop SEED CLOCKS LATENCY CPU_RESETS RESETS      (say 1 3000000 5 1 0; "bad 0" is right)
#include "Vtop.h"
#include "Vtop___024root.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
typedef unsigned char B; typedef unsigned U;
unsigned long r; U R(){r^=r<<13;r^=r>>7;r^=r<<17;return (U)(r>>16);}
std::vector<B> sd(1<<23), md(1<<23);
static bool RV=getenv("RV"); int main(int c,char**v){ r=88172645463325252UL^(atol(v[1])*7919); long N=atol(v[2]); int LAT=atoi(v[3]); bool cpurst=atoi(v[4]), mrst=atoi(v[5]);
 auto d=new Vtop; auto*q=d->rootp; for(U i=0;i<sd.size();i++) sd[i]=md[i]=R();
 // register model
 int gi=0,si=0,mask=15,sr=0,esr=0,cc=0,cdc=15,fn=0,rm=0,wm=0,rmo=0,bit=255; B lt[4]={0,0,0,0}; bool ltv=false;
 long bad=0,cnt[8]={0},ahs=0,drops=0,vb=0,crs=0,mrs=0; 
 auto BAD=[&](const char*s,U a,U g,U w,long t){ if(bad++<8) printf("BAD %s %06x got %x want %x t %ld\n",s,a,g,w,t); };
 enum{NONE,RAM,PL,IO}; int kind=NONE; U a=0,be=3,wd=0; bool we=false; int idle=0, dead=0, rstl=4+0; long stuck=0;
 bool lkprev=false; int mode=0,left=0; U A=0,Bp=0; int phase=0; U off=0;
 bool dq=false,vq=false,comp=false; int lat=0,need=LAT; long ds=0,vs=0; bool wsn=false; unsigned long hw=0; U hm=0,ha=0; bool in=false; U psi=0;
 U cx=0; long stillr=0,stillw=0, lastrs=0,mx=0,vn=0,vg=0;
 auto rst_regs=[&]{mask=15;sr=esr=cc=0;cdc=15;fn=rm=wm=rmo=0;bit=255;};
 for(long t=0;t<N;t++){
  d->clk=0; bool rs=rstl>0; d->reset=rs; if(rs) {rstl--;lastrs=t;}
  // CPU this clock
  if(rs||dead>0){ kind=NONE; if(dead>0&&--dead==0){ if(q->top__DOT__p__DOT__busy_q) stillr++; if(cx&&q->top__DOT__p__DOT__wq_q) stillw++; U L=q->top__DOT__p__DOT__latch_q; memcpy(lt,&L,4); if(cx&&!q->top__DOT__p__DOT__wq_q) memcpy(&md[cx],&sd[cx],8); cx=0; } }
  d->mem_req=kind==RAM; d->pl_req=kind==PL; d->we=we&&kind!=NONE; d->addr=kind==RAM||kind==PL?a:0; d->be=kind==RAM||kind==PL?be:0; d->wdata=(we&&kind!=NONE)?wd:0;
  d->wr=kind==IO; if(kind==IO){ d->sel_gc=a>>1&1; d->sel_seq=!(a>>1&1); d->a0=a&1; d->io_wdata=wd; }
  d->dm_req=dq; d->vf_req=vq; d->vf_more=t>>3&1; d->sd_complete=comp; d->eval();
  bool done=false;
  if(kind==RAM&&!rs){ if(d->mem_ack){ done=true; if(we){ cnt[0]++; if(a<0x800000){ if(be&1)md[a]=wd; if(be&2)md[a+1]=wd>>8; } }
      else { cnt[1]++; U w=a<0x800000?md[a]|md[a+1]<<8:0xFFFF; if(w!=d->mem_rdata) BAD("ram",a,d->mem_rdata,w,t); } } }
  else if(kind==PL&&!rs){ if(d->pl_ack){ done=true; U o=a&0xFFFE; if(we){ cnt[2]++; for(int h=0;h<2;h++) if(be>>h&1){ B x=wd>>(8*h); for(int p=0;p<4;p++) if(mask>>p&1){ B D,F,M,l=lt[p];
          D=wm==2?(x>>p&1?255:0):(wm==3||(esr>>p&1))?(sr>>p&1?255:0):x; int f=wm==3?0:fn; F=f==1?D&l:f==2?D|l:f==3?D^l:D; M=wm==3?bit&x:bit; md[0x7C0000+(o+h)*4+p]=wm==1?l:(F&M)|(l&~M); } } }
      else { cnt[3]++; U g=0,mm=0; for(int h=0;h<2;h++) if(be>>h&1){ memcpy(lt,&md[0x7C0000+(o+h)*4],4); B e=255; if(rmo){ for(int p=0;p<4;p++) if(cdc>>p&1) e&=~(lt[p]^(cc>>p&1?255:0)); } else e=lt[rm]; g|=e<<(8*h); mm|=255<<(8*h);} if((d->pl_rdata&mm)!=g) BAD("plane",a,d->pl_rdata&mm,g,t); } } }
  else if(kind==IO){ done=true; bool gc=a>>1&1; if(!(a&1)){ if(gc)gi=wd&15; else si=wd&7; } else if(!gc){ if(si==2)mask=wd&15; } else switch(gi){case 0:sr=wd&15;break;case 1:esr=wd&15;break;case 2:cc=wd&15;break;case 3:fn=wd>>3&3;break;case 4:rm=wd&3;break;case 5:wm=wd&3;rmo=wd>>3&1;break;case 7:cdc=wd&15;break;case 8:bit=wd&255;break;} }
  if(kind!=NONE&&!done){ if(++stuck>3000){ puts("STUCK cpu"); return 1; } } else stuck=0;
  if(q->top__DOT__b__DOT__ah_go) ahs++; if(q->top__DOT__b__DOT__ah_keep_q&&q->top__DOT__b__DOT__ah_drop_q) drops++;
  int okind=kind;
  if(done){ kind=NONE; idle=R()&1?0:R()%5; if((R()&63)==0) idle=R()%60; }
  bool crnow=false;
  if(cpurst&&!rs&&dead==0&&(R()%5000)==0){ dead=getenv("DEAD")?atoi(getenv("DEAD")):300; crnow=true; crs++; if(kind==PL&&we) cx=0x7C0000+(a&0xFFFE)*4; kind=NONE; }
  if(mrst&&!rs&&(R()%60000)==0){ rstl=1+R()%255; mrs++; }
  if(kind==NONE&&!rs&&dead==0&&rstl==0){ if(idle>0) idle--; else {
    if(left<=0){ mode=R()%7; left=R()%150; phase=0; static const U bs[6]={0,0x8000,0x10000,0x7B8000,0x7BFE00,0x7FF000}; A=bs[R()%5]+R()%0x400; if((R()&7)==0) A=0x7FFF00-0x40000+R()%0x100; Bp=(R()&1)?A+(R()%5)*8+(R()%8):bs[R()%5]+R()%0x400; A&=~1;Bp&=~1; off=R(); }
    left--; be=(R()%4)?3:1+(R()&1); wd=R()&0xFFFF; kind=RAM;
    auto lim=[&](U x){ return x>=0x7C0000&&x<0x800000? x-0x40000:x; };
    switch(mode){ case 0: a=A; A+=2; we=false; break; case 1: a=A; A+=2; we=true; break;
     case 2: if(phase^=1){a=A;A+=2;we=false;}else{a=Bp;Bp+=2;we=true;} break;
     case 3: a=A+(R()%0x200&~1u); we=R()&1; break;
     case 4: if(R()%5){a=A;A+=2;we=false;}else{a=A+(R()%64&~1u);we=true;} break;
     case 5: { int k=R()%8; if(k<2){kind=IO;a=(R()%3?2:0)|(phase^=1?0:1); we=true; if(!(a&1)) wd=(a&2)?R()%9:2; else if(R()&1) wd=R()&1?255:0; } else { kind=PL; we=k<6; a=0xA0000|((R()&3)?off+R()%16:R())&0xFFFE; } } break;
     case 6: { if(phase^=1){kind=PL;we=false;a=0xA0000|(off&0xFFFE);} else {kind=(R()&3)?PL:RAM;we=true;a=kind==PL?0xA0000|((off+0x100)&0xFFFE):A; off+=2;} } break; }
    if(kind==RAM) { a=lim(a); if((R()%200)==0) a|=0x800000; } } }
  // announced: only wrong announcements are withheld
  U nx=kind==RAM||kind==PL?a:R(); bool ok=(kind!=IO)&&okind!=IO&&(R()&7); if(kind==IO) ok=false; d->mem_next_ok=ok; d->mem_next=(ok?nx:R())>>1&0x7FFFFF; if(ok&&kind==NONE) d->mem_next=R()&0x7FFFFF;
  d->eval();
  // the SDRAM side: complete rises after 'need' clocks and stays while the request (one clock more)
  bool nc=comp; if(d->sd_req){ if(!in){ in=true; lat=0; need=LAT+(R()%3)+((R()%40)==0?8:0); ha=d->sd_addr;hw=d->sd_wdata;hm=d->sd_wmask; if(d->sd_read==d->sd_write) BAD("rd/wr",ha,0,0,t); }
     if(ha!=d->sd_addr||(d->sd_write&&(hw!=d->sd_wdata||hm!=d->sd_wmask))) BAD("unstable",ha,0,0,t);
     if(!comp&&++lat>=need){ nc=true; U b=ha&~7u; if(d->sd_write){ for(int i=0;i<8;i++) if(hm>>i&1) sd[b+i]=hw>>(8*i); } else if(d->sd_burst&&d->sd_long) memcpy(&d->sd_brdata,&sd[ha&~15u],16); else if(d->sd_burst) { for(int w=0;w<2;w++) memcpy((char*)&d->sd_brdata+4*w,&sd[(ha&~0x3FFu)|((ha+4*w)&0x3FC)],4); } else memcpy(&d->sd_brdata,&sd[ha&~3u],4); } }
  else { if(in&&!comp){ /* a reset dropped it: the chip still finishes it */ if(d->sd_wmask!=hm) BAD("mask after reset",0,0,0,t);} in=false; nc=false; }
  U wsa=d->vf_addr; 
  U opl=d->dm_addr;
  // commit an access whose request a reset drops, after the register update below
  bool preq=d->sd_req, pwr=d->sd_write, pin=in&&!nc; 
  d->clk=1; d->eval();
  if(rs&&pin&&pwr&&preq&&!d->sd_req){ U b=ha&~7u; for(int i=0;i<8;i++) if(hm>>i&1) sd[b+i]=hw>>(8*i); }
  comp=nc&&true; 
  if(rs){ rst_regs(); dq=vq=false; if(rstl==0) md=sd; ds=vs=0; idle=0; left=0; }
  else {
  if(dq){ if(d->dm_ack){ if(ds>mx&&t-lastrs>4000) mx=ds; ds=0; if(d->dm_we){cnt[5]++; md[opl]=d->dm_wdata;} else {cnt[4]++; if(d->dm_rdata!=md[opl]) BAD("dm",opl,d->dm_rdata,md[opl],t);} dq=false; } else if(++ds>(t-lastrs<2200?9999:3000)){puts("STUCK dm");return 1;} }
  else if((R()&63)==0){ dq=true; d->dm_we=(R()&3)==0; U x=(R()&1)?A+R()%64:Bp+R()%32; if(x>=0x7C0000) x-=0x40000; d->dm_addr=x&0x7FFFFF; if(d->dm_addr>=0x7C0000)d->dm_addr=1; d->dm_wdata=R(); }
  if(vq){ if(d->vf_ack){ vs=0; cnt[6]++; vq=false; if(memcmp(&d->vf_rdata,&sd[wsa],16)) BAD("video",wsa,0,0,t);} else if(++vs>(t-lastrs<2200?9999:200)){puts("STUCK video");return 1;} }
  else if(RV?(t%800==0?vn=21:0, vn>0&&++vg>=5):(R()%(R()&1?6:40))==0){ vg=0;vn--; vq=true; d->vf_addr=((R()&1)?0x7C0000+R()%0x40000:A&0x3FFFFF)&~15; } }
 }
 // drain and compare everything
 printf("read busy after reset %ld, write %ld; ",stillr,stillw); printf("longest dm wait %ld; ",mx); printf("ram w %ld r %ld planes w %ld r %ld dm r %ld w %ld video %ld | ahead %ld dropped %ld cpu resets %ld resets %ld | bad %ld\n",cnt[0],cnt[1],cnt[2],cnt[3],cnt[4],cnt[5],cnt[6],ahs,drops,crs,mrs,bad);
 return bad!=0; }
