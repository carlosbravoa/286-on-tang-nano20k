// Random traffic for rtl/sdram_bridge.sv: the CPU, the sound and monitor port, video and planes at
// once. Every byte the CPU or the sound port reads is compared with a model of the memory.
//   verilator --cc --exe --build -O3 --no-timing -Wno-fatal --top-module sdram_bridge \
//     -Mdir build/obj_bridge rtl/sdram_bridge.sv $PWD/tests/bridge_test.cpp
//   build/obj_bridge/Vsdram_bridge SEED CLOCKS LATENCY       (say 1 2000000 5; "bad 0" is right)
#include "Vsdram_bridge.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
int main(int c,char**v){ unsigned long r=88172645463325252UL^(atol(v[1])*7919); long N=atol(v[2]); int LAT=atoi(v[3]);
 auto R=[&]{r^=r<<13;r^=r>>7;r^=r<<17;return (unsigned)(r>>16);};
 std::vector<unsigned char> sd(1<<23,0), md(1<<23,0); auto d=new Vsdram_bridge; long rd=0,wr=0,dr=0,dw=0,vr=0,swr=0,bad=0; 
 d->reset=1; for(int i=0;i<4;i++){d->clk=0;d->eval();d->clk=1;d->eval();} d->reset=0;
 bool cq=false,dq=false,vq=false,pq=false; int lat=0,idle=0,seq=0; unsigned sa=0,nwe=0,nbe=3,nwd=0; bool sdone=false; long stuck=0,dstuck=0;
 for(int i=0;i<2100;i++){d->clk=0;d->eval();d->clk=1;d->eval();}
 for(long t=0;t<N;t++){ d->clk=0; d->eval();
  // SDRAM
  d->sd_complete=0; if(d->sd_req){ if(++lat>=LAT+(int)(sdone?0:0)){ d->sd_complete=1; unsigned a=d->sd_addr&0x7FFFFC;
     if(d->sd_write){ } else if(d->sd_burst){ a&=0x7FFFF0; for(int i=0;i<4;i++) d->sd_brdata[i]=*(unsigned*)&sd[a+4*i]; } else d->sd_brdata[0]=*(unsigned*)&sd[a]; } } else lat=0;
  // CPU
  d->mem_we=nwe; d->mem_addr=sa; d->mem_be=nbe; d->mem_wdata=nwd;
  if(!dq&&(R()&63)==0){ dq=true; d->dm_we=(R()&3)==0; d->dm_addr=((R()&3)<<15)|(R()%600); d->dm_wdata=R(); }
  if(!vq&&(R()&31)==0){ vq=true; d->vf_addr=((R()&3)<<15)|((R()%600)&~15); }
  if(!pq&&(R()&127)==0){ pq=true; d->px_we=R()&1; d->px_addr=R(); d->px_wdata=R(); d->px_wmask=255; }
  d->mem_req=cq; d->dm_req=dq; d->vf_req=vq; d->vf_more=t>>3&1; d->px_req=pq; d->eval();
  bool ca=cq&&d->mem_ack; if(ca){ stuck=0; if(d->mem_we){ wr++; if(d->mem_be&1) md[sa]=d->mem_wdata; if(d->mem_be&2) md[sa+1]=d->mem_wdata>>8; } else { rd++; unsigned x=md[sa]|md[sa+1]<<8; if(x!=d->mem_rdata&&bad++<5) printf("BAD cpu read %06x got %04x want %04x t %ld\n",sa,d->mem_rdata,x,t); } } else if(cq&&++stuck>5000){ puts("STUCK cpu"); return 1; }
  bool pa=pq&&d->px_ack;                             // the planes take their answer in this clock
  bool sc=d->sd_complete&&d->sd_req; if(sc&&d->sd_write){ swr++; for(int i=0;i<8;i++) if(d->sd_wmask>>i&1) sd[(d->sd_addr&0x7FFFF8)+i]=d->sd_wdata>>(8*i); }
  // what the CPU does in the next clock; most of the time the bridge is told its address now
  if(ca){ cq=false; idle=seq?R()%4:R()%8; if(R()&1) idle=0; }
  if(!cq){ if(idle>0) idle--; else { cq=true; if(seq>0){seq--; sa+=2;} else { nwe=R()&1; sa=((R()&3)<<15)|(R()%600)*(R()&1?1:2); sa&=~1u; if((R()&7)==0) sa=(R()%0x7B0000)&~1u; if((R()&3)==0) seq=R()%30; }
      nbe=(R()&3)?3:1+(R()&1); nwd=R(); } }
  d->mem_next_ok=!cq||(R()&7); d->mem_next=(cq&&d->mem_next_ok?sa:R())>>1; d->eval();
  d->clk=1; d->eval();
  if(dq){ if(d->dm_ack){ dstuck=0; if(d->dm_we){ dw++; md[d->dm_addr]=d->dm_wdata; } else { dr++; if(d->dm_rdata!=md[d->dm_addr]&&bad++<5) printf("BAD dma read %06x got %02x want %02x\n",(unsigned)d->dm_addr,d->dm_rdata,md[d->dm_addr]); } dq=false; } else if(++dstuck>2000){ puts("STUCK dma"); return 1; } }
  if(vq&&d->vf_ack){ vr++; vq=false; } if(pa) pq=false; }
 printf("seed %s lat %d: cpu reads %ld writes %ld (SDRAM writes %ld), dma %ld/%ld, video %ld, bad %ld\n",v[1],LAT,rd,wr,swr,dr,dw,vr,bad); return bad!=0; }
