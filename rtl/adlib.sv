// AdLib: a YM3812 (OPL2) at ports 388h (register number; status when read) and 389h (data).
// The sound is Greg Taylor's opl2_fpga with the fixes of opl3-tang20k (rtl/opl2, LGPL-3.0), at the
// CPU clock; one sample every 1/49716 s. The registers take a write at once, however fast they come.
// The two timers and the clearing of the registers at reset are here.
`timescale 1ns/1ps
module adlib import opl2_pkg::*; #(parameter int CLK_HZ = 25_312_500) (
    input  logic        clk,
    input  logic        reset,
    input  logic        wr,             // write to 388h (a0 = 0) or 389h (a0 = 1)
    input  logic        a0,
    input  logic [7:0]  wdata,
    output logic [7:0]  status,
    output logic signed [15:0] snd,
    output logic        sample          // snd has a new value (one clock)
);
    // 3.579545 MHz / 72 from the CPU clock: a phase counter that overflows that often
    localparam int INC = int'(3579545.0 / 72.0 * 16777216.0 / CLK_HZ + 0.5);
    logic [23:0] phase_q = 0;
    logic        en_q = 0;
    always_ff @(posedge clk) {en_q, phase_q} <= {1'b0, phase_q} + 25'(INC);

    // After a reset every register gets 0, but first the release rates get 15 for about 5 ms, so
    // that a note that was sounding ends. A write of the CPU goes first.
    logic [17:0] clr_q = 0;             // [17]: done; [16:8]: 0 the first pass, all ones the second
    wire         clr_wr = !clr_q[17] && (clr_q[16:8] == 0 || &clr_q[16:8]);
    logic [7:0]  sel_q;
    opl2_reg_wr_t reg_wr;
    always_ff @(posedge clk) begin
        reg_wr <= '0;
        if (wr && !a0) sel_q <= wdata;
        if (wr && a0) reg_wr <= {1'b1, sel_q, wdata};
        else if (!clr_q[17]) begin
            if (clr_wr) reg_wr <= {1'b1, clr_q[7:0], clr_q[7:5] == 3'b100 && !clr_q[16] ? 8'h0F : 8'h00};
            clr_q <= clr_q + 18'd1;
        end
        if (reset) begin clr_q <= '0; sel_q <= '0; reg_wr <= '0; end
    end

    channels channels (.clk, .reset, .opl2_reg_wr(reg_wr), .sample_clk_en(en_q), .sample_valid(sample), .sample(snd));

    // Timer 1 counts every 4 samples (80 us), timer 2 every 16 (320 us)
    logic [7:0] pre1_q, pre2_q, cnt1_q, cnt2_q;
    logic [3:0] div_q;
    logic       run1_q, run2_q, mask1_q, mask2_q, flag1_q, flag2_q;
    always_ff @(posedge clk) begin
        if (en_q) begin
            div_q <= div_q + 4'd1;
            if (run1_q && &div_q[1:0]) begin
                cnt1_q <= &cnt1_q ? pre1_q : cnt1_q + 8'd1;
                if (&cnt1_q && !mask1_q) flag1_q <= 1'b1;
            end
            if (run2_q && &div_q) begin
                cnt2_q <= &cnt2_q ? pre2_q : cnt2_q + 8'd1;
                if (&cnt2_q && !mask2_q) flag2_q <= 1'b1;
            end
        end
        if (wr && a0) case (sel_q)
            8'h02: pre1_q <= wdata;
            8'h03: pre2_q <= wdata;
            8'h04: if (wdata[7]) {flag1_q, flag2_q} <= 2'b00;
                   else begin
                       {mask1_q, mask2_q, run2_q, run1_q} <= {wdata[6:5], wdata[1:0]};
                       if (wdata[6]) flag1_q <= 1'b0;
                       if (wdata[5]) flag2_q <= 1'b0;
                       if (wdata[0] && !run1_q) cnt1_q <= pre1_q;
                       if (wdata[1] && !run2_q) cnt2_q <= pre2_q;
                   end
            default: ;
        endcase
        if (reset) {pre1_q, pre2_q, div_q, run1_q, run2_q, mask1_q, mask2_q, flag1_q, flag2_q} <= '0;
    end
    assign status = {flag1_q | flag2_q, flag1_q, flag2_q, 5'd6};
endmodule
