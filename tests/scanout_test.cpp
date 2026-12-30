// Does the picture of the SVGA mode keep up with a CPU that keeps the memory busy? (tests/scanout_test.sv)
// Every line of 640 bytes must be read, from its own address, before it is shown, and its 160 words stored in their places.
// The last row has a split screen: 200 lines from line 7 on, then from line 0 on.
//   verilator --cc --exe --build -O3 --no-timing -Wno-fatal -Wno-lint --top-module top -Mdir build/obj_scan $PWD/tests/scanout_test.sv \
//     rtl/video.sv rtl/sdram_bridge.sv rtl/board/gw2ar_sdram.sv rtl/board/sdram_nestang.v $PWD/tests/scanout_test.cpp
//   build/obj_scan/Vtop [FRAMES]          ("wrong 0, bad words 0, late 0" in every row is right)
#include "Vtop.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
typedef unsigned U;
static unsigned long r=88172645463325252UL; static U R(){r^=r<<13;r^=r>>7;r^=r<<17;return U(r>>16);}
struct Kind { const char*name; int gap; int sound; };
static const Kind K[]={{"no CPU",0,0},{"fill, 3 clocks a word",2,0},{"fill, as fast as it goes",0,0},{"copy, 5 clocks a word",2,0},{"copy, as fast as it goes",0,0},
 {"points all over, 12 clocks",11,0},{"points all over, 6 clocks",5,0},{"points all over, no pause",0,0},{"invert points in a column",6,0},{"reads all over",0,0},{"reads and writes all over",0,0},{"the same, and sound",0,1},
 {"code not in the cache",3,0},{"read a word, write a point",2,0},{"the same, and sound",2,1},
 {"reads in order, no pause",0,0},{"reads in order, 2 clocks",1,0},{"reads down a column",3,0},{"down a column, 8 clocks",7,0},{"down a column, 12 clocks",11,0},{"the same, split screen",11,0}};
int main(int c,char**v){
 int frames=c>1?atoi(v[1]):3, fail=0;
 for(int k=0;k<21;k++){
  auto d=new Vtop; d->vid_ctrl=0x20; bool split=k==20; d->crtc_lc=split?199:0x3FF; d->crtc_start=split?40*7:0; d->rst_n=0; d->reset=1; d->cx=0; d->cy=0; d->clk=0; d->clk_mem=0; d->clk_pix=0; d->eval();
  bool act=false,we=false; U a=0; int gap=0; long n=0,ph=0; U A=0x7B0000,B=0x7D0000,at=0; int step=0; bool clk=false;
  long bad=0,put=0; long wrong=0,late=0,busy=0,lines=0,ops=0; int px=0,py=485,want=-1,got=0; long maxt=0; long asked=0; long t0=0; double pix=0; bool run=false;
  auto next=[&]{ ops++; switch(k){ case 1: case 2: a=A; A+=2; we=true; break; case 3: case 4: if(step^=1){a=A;A+=2;we=false;}else{a=B;B+=2;we=true;} break;
    case 5: case 6: case 7: a=0x7B0000+R()%307200; we=true; break; case 8: a=A; if(!(step^=1)){we=true;A+=640;} else we=false; break;
    case 9: a=R()&0x7FFFFF; we=false; break; case 12: if(!(step++&7)) at=R()&0x3FFFF0; a=at+(step-1&7)*2; we=false; break;
    case 13: case 14: if(step^=1){a=R()&0x3FFFFF;we=false;}else{a=0x7B0000+R()%307200;we=true;} break; case 15: case 16: a=A; A+=2; we=false; break; case 17: case 18: case 19: case 20: a=A; A+=640; we=false; if(A>=0x7FB000) A=0x7B0000+(at=(at+2)%640); break;
    default: a=R()&0x7FFFFF; we=R()&1; }
    if(A>=0x7FB000) A=0x7B0000+(R()%640&~1u); if(B>=0x7FB000) B=0x7B0000; a&=~1u; };
  next(); act=false; gap=5;
  long end=(long)(frames*525*803.6)+20000;
  for(long t=0;t<end;t++){
   if(t==20) d->rst_n=1;
   if(!run&&d->sdram_ready&&t>4000){ d->reset=0; run=true; t0=t; }
   bool on=run&&t>t0+3000&&k;
   // half clocks: clk_mem runs twice as fast
   d->mem_req=on&&act; d->mem_we=we; d->mem_be=k>=5&&k<=8?(R()&1?1:2):3; d->mem_addr=a; d->mem_next=a>>1; d->mem_next_ok=on; d->dm_req=on&&K[k].sound&&t%80<9&&!d->dm_ack; d->eval();
   if(on){ if(act){ if(d->mem_ack){ next(); gap=K[k].gap; act=gap==0; } } else if(--gap<=0) act=true; d->mem_next=a>>1; d->eval(); }
   // what the video reads
   if(run){ if(d->vf_req&&d->vf_ack){ U w=0x7B0000+(!split?want:want<200?want+7:want-200)*640+got*16; if(got==39){ long u=t-asked; if(u>maxt) maxt=u; } if(want>=0&&want<480&&d->vf_addr!=w) wrong++; got++; } }
   if(run&&d->gb_we&&want>=0){ U w=(0x7B0000+(!split?want:want<200?want+7:want-200)*640)/4+put; if(d->gb_waddr!=U((want&1)<<8|put)||d->gb_wdata!=w) bad++; put++; }
   d->clk_mem=1; d->clk=1; d->eval(); d->clk_mem=0; d->eval(); d->clk_mem=1; d->clk=0; d->eval(); d->clk_mem=0; d->eval();
   pix+=25.2/25.3125;
   if(pix>=1){ pix-=1; d->clk_pix=0; d->eval();
     if(run){ if(++px==800){ px=0; if(++py==525) py=0; } }
     d->cx=px; d->cy=py; d->eval();
     if(run&&px==798){ // the raster is three pixels ahead: a line begins here, the one after it is asked for
       int h=py==524?0:py+1; if(want>=0){ lines++; if(got<40) late++; if(got>40) wrong++; if(put!=160) bad++; }
       asked=t; want=h==493?0:h<479?h+1:-1; got=0; put=0; }
     d->clk_pix=1; d->eval(); }
  }
  printf("%-28s %6ld lines, wrong addresses %6ld, bad words %6ld, late %5ld, longest %3ld%% of a line   (%ld accesses of the CPU)\n",K[k].name,lines,wrong,bad,late,maxt*1000/8036,ops); if(wrong||bad||late) fail=1; delete d; }
 return fail; }
