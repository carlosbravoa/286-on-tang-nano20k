/*******************************************************************************
#   +html+<pre>
#
#   FILENAME: calc_phase_inc.sv
#   AUTHOR: Greg Taylor     CREATION DATE: 13 Oct 2014
#
#   DESCRIPTION:
#   Prepare the phase increment for the NCO (calc multiplier and vibrato)
#
#   CHANGE HISTORY:
#   13 Oct 2014    Greg Taylor
#       Initial version
#
#   16 Nov 2026        opl3-tang20k project (WP3, PROPOSED FIX, simulation only)
#       Vibrato reimplemented like the YMF262 / Nuked-OPL3: a signed offset of
#       +-((fnum>>7)&7) (halved at positions 1,3,5,7, zero at 0,4, halved again
#       when DVB=0, negated in the second half) is added to fnum BEFORE the
#       block shift and multiplier. The 8-step LFO advances every 1024 samples
#       (upstream: unsigned 3-bit value added after block/mult, and the LFO
#       counter advanced on every operator slot, i.e. 36x per sample).
#       Not used by default; build with `make -C sim/opl3 FIXES=1`. See
#       docs/wp3-simulation.md section 6.
#       WP4: copied unchanged into rtl/opl3_fixes/ for the FIXES=1 build.
#
#   30 Dec 2026        286-on-tang-nano20k
#       From opl3-tang20k (rtl/opl3_fixes) with its vibrato fix; one bank instead of two.
#
#   Copyright (C) 2014 Greg Taylor <gtaylor@sonic.net>
#
#   This file is part of OPL3 FPGA.
#
#   OPL3 FPGA is free software: you can redistribute it and/or modify
#   it under the terms of the GNU Lesser General Public License as published by
#   the Free Software Foundation, either version 3 of the License, or
#   (at your option) any later version.
#
#   OPL3 FPGA is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU Lesser General Public License for more details.
#
#   You should have received a copy of the GNU Lesser General Public License
#   along with OPL3 FPGA.  If not, see <http://www.gnu.org/licenses/>.
#
#   Original Java Code:
#   Copyright (C) 2008 Robson Cozendey <robson@cozendey.com>
#
#   Original C++ Code:
#   Copyright (C) 2012  Steffen Ohrendorf <steffen.ohrendorf@gmx.de>
#
#   Some code based on forum posts in:
#   http://forums.submarine.org.uk/phpBB/viewforum.php?f=9,
#   Copyright (C) 2010-2013 by carbon14 and opl3
#
#******************************************************************************/
`timescale 1ns / 1ps
`default_nettype none

module calc_phase_inc
    import opl2_pkg::*;
(
    input wire clk,
    input wire sample_clk_en,
    input wire [OP_NUM_WIDTH-1:0] op_num,
    input wire [REG_FNUM_WIDTH-1:0] fnum,
    input wire [REG_MULT_WIDTH-1:0] mult,
    input wire [REG_BLOCK_WIDTH-1:0] block,
    input wire vib,
    input wire dvb,
    output logic [PHASE_ACC_WIDTH-1:0] phase_inc_p2
);
    localparam PIPELINE_DELAY = 2;

    logic signed [REG_FNUM_WIDTH+2**REG_BLOCK_WIDTH+1-1:0] pre_mult_p0; // opl3-tang20k: +1 bit (fnum+vibrato)
    logic signed [REG_FNUM_WIDTH+2**REG_BLOCK_WIDTH+1-1:0] pre_mult_p1 = 0;
    logic signed [PHASE_ACC_WIDTH-1:0] post_mult_p2 = 0;
    logic [VIB_VAL_WIDTH-1:0] vib_val_p2;
    logic [PIPELINE_DELAY:1] vib_p;
    logic [$clog2(30)-1:0] multiplier_p1 = 0;

    // opl3-tang20k fix: vibrato applied to fnum (see header)
    logic [12:0] vib_counter = 0;
    logic [2:0] vibpos;
    logic [2:0] vib_range;
    logic signed [REG_FNUM_WIDTH+1:0] fnum_vib;

    always_ff @(posedge clk)
        if (sample_clk_en && op_num == 0)
            vib_counter <= vib_counter + 1;

    always_comb begin
        vibpos = vib_counter[12:10];
        vib_range = (fnum >> 7) & 7;
        if (vibpos[1:0] == 0)
            vib_range = 0;
        else if (vibpos[0])
            vib_range = vib_range >> 1;
        if (!dvb)
            vib_range = vib_range >> 1;
        fnum_vib = {2'b0, fnum};
        if (vib)
            fnum_vib = vibpos[2] ? fnum_vib - vib_range : fnum_vib + vib_range;
    end

    always_comb pre_mult_p0 = (fnum_vib << block) >> 1;

    always_ff @(posedge clk)
        unique case (mult)
        'h0: multiplier_p1 <= 1;
        'h1: multiplier_p1 <= 2;
        'h2: multiplier_p1 <= 4;
        'h3: multiplier_p1 <= 6;
        'h4: multiplier_p1 <= 8;
        'h5: multiplier_p1 <= 10;
        'h6: multiplier_p1 <= 12;
        'h7: multiplier_p1 <= 14;
        'h8: multiplier_p1 <= 16;
        'h9: multiplier_p1 <= 18;
        'hA: multiplier_p1 <= 20;
        'hB: multiplier_p1 <= 20;
        'hC: multiplier_p1 <= 24;
        'hD: multiplier_p1 <= 24;
        'hE: multiplier_p1 <= 30;
        'hF: multiplier_p1 <= 30;
        endcase

    always_ff @(posedge clk) begin
        pre_mult_p1 <= pre_mult_p0;
        post_mult_p2 <= (pre_mult_p1*multiplier_p1) >> 1;
    end

    pipeline_sr #(
        .ENDING_CYCLE(PIPELINE_DELAY)
    ) vib_sr (
        .clk,
        .in(vib),
        .out(vib_p)
    );

    always_comb phase_inc_p2 = post_mult_p2; // opl3-tang20k: vibrato now applied to fnum
endmodule
`default_nettype wire
