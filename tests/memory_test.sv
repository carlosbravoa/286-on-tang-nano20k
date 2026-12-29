module top(input logic clk, reset, sel_seq, sel_gc, a0, wr, input logic [7:0] io_wdata,
 input logic pl_req, mem_req, we, input logic [23:0] addr, input logic [1:0] be, input logic [15:0] wdata,
 output logic [15:0] pl_rdata, mem_rdata, output logic pl_ack, mem_ack, input logic [23:1] mem_next, input logic mem_next_ok,
 input logic vf_req, input logic [22:0] vf_addr, output logic [127:0] vf_rdata, output logic vf_ack,
 input logic dm_req, dm_we, input logic [7:0] dm_wdata, input logic [22:0] dm_addr, output logic [7:0] dm_rdata, output logic dm_ack,
 output logic sd_req, sd_read, sd_write, sd_burst, sd_long, output logic [22:0] sd_addr, output logic [63:0] sd_wdata, output logic [7:0] sd_wmask,
 input logic [31:0] sd_rdata, input logic [127:0] sd_brdata, input logic sd_complete, output logic sd_refresh);
 logic px_req, px_we, px_two, px_ack; logic [15:0] px_addr; logic [63:0] px_wdata; logic [7:0] px_wmask; logic [63:0] px_rdata; logic [7:0] io_rdata;
 ega_planes p(.req(pl_req), .addr({addr[15:1],1'b0}), .rdata(pl_rdata), .ack(pl_ack), .mode_set(1'b0), .chain4(), .*);
 sdram_bridge b(.mem_we(we), .mem_fetch(1'b0), .mem_addr(addr), .mem_be(be), .mem_wdata(wdata), .*);
endmodule
