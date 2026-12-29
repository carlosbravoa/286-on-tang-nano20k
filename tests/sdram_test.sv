// The SDRAM controller against a model of the chip that checks its rules: random writes and reads, and the
// clocks of each kind of access. With Icarus Verilog (it must say "bad 0, chip rules broken 0"):
//   iverilog -g2012 -o build/sdram_test tests/sdram_test.sv rtl/board/gw2ar_sdram.sv rtl/board/sdram_nestang.v && vvp build/sdram_test
`timescale 1ns/1ps
module tb;
 reg clk_mem=0, clk=0; always #10 clk_mem=~clk_mem; always @(posedge clk_mem) clk<=~clk;
 reg rst=0, req=0, rd=0, wr=0, bu=0; reg [22:0] ad=0; wire done, rdy; wire [31:0] dq; reg [31:0] keep=0; always @(dq) if (^dq !== 1'bx) keep = dq; assign (weak0,weak1) dq = keep; wire [255:0] br; wire [31:0] q;
 wire ck,cke,cs,ras,cas,we; wire [1:0] ba; wire [10:0] a; wire [3:0] dqm; reg [63:0] wd=0; reg [7:0] wm=0; reg rf=0, lg=1;
 gw2ar_sdram #(.FREQ(50_625_000)) d(.clk(clk),.clk_mem(clk_mem),.reset_n(rst),.req(req),.req_complete(done),.read_en(rd),.write_en(wr),
  .burst(bu),.burst_long(lg),.addr({2'b0,ad}),.rdata(q),.burst_rdata(br),.wdata(wd),.wmask(wm),.refresh(rf),
  .O_sdram_clk(ck),.O_sdram_cke(cke),.O_sdram_cs_n(cs),.O_sdram_ras_n(ras),.O_sdram_cas_n(cas),.O_sdram_wen_n(we),.O_sdram_ba(ba),.O_sdram_addr(a),.O_sdram_dqm(dqm),.IO_sdram_dq(dq),.sdram_ready(rdy));
 // chip: 4 banks, CAS 2, auto precharge; checks tRCD, tRP, tWR, open/closed rows
 reg [31:0] m [0:(1<<21)-1]; reg [10:0] row[0:3]; reg open[0:3]; integer tact[0:3], tpre[0:3], c=0, i, errs=0;
 reg [31:0] p1=0,p2=0; reg v1=0,v2=0; assign #1 dq = v2 ? p2 : 32'bz; reg [31:0] w;
 initial for(i=0;i<4;i=i+1) begin open[i]=0; tact[i]=-9; tpre[i]=-9; end
 task e(input integer n); begin errs=errs+1; if(errs<9) $display("CHIP RULE %0d broken at %0t", n, $time); end endtask
 always @(posedge ck) if (rst) begin c=c+1; p2<=p1; v2<=v1; v1<=0;
  case({ras,cas,we})
   3'b011: begin if(open[ba]) e(1); if(c<tpre[ba]+1) e(2); open[ba]=1; row[ba]=a; tact[ba]=c; end
   3'b101: begin if(!open[ba]) e(3); if(c<tact[ba]+1) e(4); p1<=m[{ba,row[ba],a[7:0]}]; v1<=1; if(a[10]) begin open[ba]=0; tpre[ba]=c+1; end end
   3'b100: begin if(!open[ba]) e(5); if(c<tact[ba]+1) e(6); if(v2||v1) e(7); if(^dq===1'bx) e(8); w=m[{ba,row[ba],a[7:0]}];
     for(i=0;i<4;i=i+1) if(!dqm[i]) w[i*8+:8]=dq[i*8+:8]; m[{ba,row[ba],a[7:0]}]=w; if(a[10]) begin open[ba]=0; tpre[ba]=c+2; end end
   3'b010: begin if(a[10]) for(i=0;i<4;i=i+1) begin if(open[i]) tpre[i]=c; open[i]=0; end end
   3'b001: for(i=0;i<4;i=i+1) if(open[i]||c<tpre[i]+1) e(9);
  endcase end
 reg [31:0] g [0:(1<<21)-1]; integer t=0, n, t0, k, x, bad=0; reg [20:0] wa; reg [7:0] col;
 always @(posedge clk) begin t=t+1; rf<=t[8]; end
 task acc(input integer r, input integer b); begin rd<=r; wr<=!r; bu<=b; req<=1; @(posedge clk); while(!done) @(posedge clk); req<=0; @(posedge clk); end endtask
 initial begin for(n=0;n<(1<<21);n=n+1) begin m[n]=n*32'h9E3779B1; g[n]=m[n]; end
  repeat(4) @(posedge clk); rst=1; wait(rdy); @(posedge clk);
  for(k=0;k<5;k=k+1) begin ad=0; wm=k==0?8'h0f:k==1?8'hf0:8'hff; wd={g[1],g[0]}; acc(k>2,k==4); t0=t; for(n=0;n<100;n=n+1) acc(k>2,k==4);
    $display("%s %0d clocks in 100", k==0?"write low ":k==1?"write high":k==2?"write both":k==3?"read      ":"burst read", t-t0); end
  lg=0; acc(1,1); t0=t; for(n=0;n<100;n=n+1) acc(1,1); $display("burst of 2 %0d clocks in 100", t-t0); lg=1;
  for(n=0;n<200000;n=n+1) begin ad={$random}; ad[1:0]=0; if($random&1) ad=ad&23'h600FFC; x={$random}%4; wa=ad[22:2];
   if(x<2) begin wd={$random,$random}; wm=$random; if({$random}%3==0) wm=8'hff; acc(0,0); for(k=0;k<8;k=k+1) if(wm[k]) g[{wa[20:1],k[2]}][(k%4)*8+:8]=wd[k*8+:8]; end
   else if(x==2) begin acc(1,0); if(q!==g[wa] || br[31:0]!==g[wa]) begin bad=bad+1; if(bad<5) $display("BAD read %h got %h want %h",ad,q,g[wa]); end end
   else if($random&1) begin lg=0; acc(1,1); lg=1; for(k=0;k<2;k=k+1) if(br[k*32+:32]!==g[{wa[20:8],wa[7:0]+k[7:0]}]) bad=bad+1; end   // two, from any word
   else begin ad[3:2]=0; wa=ad[22:2]; acc(1,1); for(k=0;k<4;k=k+1) if(br[k*32+:32]!==g[wa+k]) bad=bad+1; end end
  $display("200000 random accesses: bad %0d, chip rules broken %0d", bad, errs); $finish; end
endmodule
