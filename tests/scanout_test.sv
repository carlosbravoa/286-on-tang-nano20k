// The video, the bridge and the SDRAM controller together, for tests/scanout_test.cpp. No SDRAM chip:
// each four bytes read hold their own address / 4, there only in the clock in which the read is complete.
module top(input logic clk, clk_mem, clk_pix, rst_n, reset, input logic [9:0] cx, cy, input logic [7:0] vid_ctrl, input logic [9:0] crtc_lc, input logic [15:0] crtc_start,
 input logic mem_req, mem_we, input logic [23:0] mem_addr, input logic [1:0] mem_be, input logic [23:1] mem_next, input logic mem_next_ok, output logic mem_ack,
 input logic dm_req, output logic dm_ack,
 output logic gb_we, output logic [8:0] gb_waddr, output logic [31:0] gb_wdata,
 output logic vf_req, vf_ack, output logic [22:0] vf_addr, output logic sdram_ready);
 logic [127:0] vf_rdata; logic vf_more; logic sd_req, sd_read, sd_write, sd_burst, sd_long, sd_complete, sd_refresh; logic [22:0] sd_addr; logic [63:0] sd_wdata; logic [7:0] sd_wmask; logic [255:0] br;
 wire [31:0] dq;
 wire [127:0] pat = sd_complete ? {11'd0, sd_addr[22:4], 2'd3, 11'd0, sd_addr[22:4], 2'd2, 11'd0, sd_addr[22:4], 2'd1, 11'd0, sd_addr[22:4], 2'd0} : '1;
 assign gb_we = video.gb_we, gb_waddr = video.gb_waddr, gb_wdata = video.gb_wdata;
 video #(.FONT_HEX("fonts/vga8x16.hex")) video (.crtc_cursor(16'd0), .crtc_off(8'd40), .cursor_start(6'd0), .cursor_end(5'd0), .vid_mode(8'd0), .vid_color(8'd0),
   .vid_modex(1'b0), .vid_x480(1'b0), .vid_x1(1'b0), .vid_mode_wr(1'b0), .attr_reset(1'b0), .vio_wr(1'b0), .vio_rd(1'b0), .vio_addr(4'd0), .vio_wdata(8'd0),
   .vio_rdata(), .rgb(), .hsync(), .vsync(), .blank(), .vretrace(), .*);
 sdram_bridge bridge (.mem_fetch(1'b0), .mem_wdata(16'd0), .mem_rdata(), .dm_we(1'b0), .dm_wdata(8'd0), .dm_addr(23'h100000), .dm_rdata(),
   .px_req(1'b0), .px_we(1'b0), .px_two(1'b0), .px_addr(16'd0), .px_wdata(64'd0), .px_wmask(8'd0), .px_rdata(), .px_ack(), .sd_brdata(pat), .*);
 gw2ar_sdram #(.FREQ(50_625)) sdram (.clk, .clk_mem, .reset_n(rst_n), .req(sd_req), .req_complete(sd_complete), .read_en(sd_read), .write_en(sd_write),
   .burst(sd_burst), .burst_long(sd_long), .addr({2'b00, sd_addr}), .rdata(), .burst_rdata(br), .wdata(sd_wdata), .wmask(sd_wmask), .refresh(sd_refresh),
   .O_sdram_clk(), .O_sdram_cke(), .O_sdram_cs_n(), .O_sdram_ras_n(), .O_sdram_cas_n(), .O_sdram_wen_n(), .O_sdram_ba(), .O_sdram_addr(), .O_sdram_dqm(), .IO_sdram_dq(dq), .sdram_ready);
endmodule
