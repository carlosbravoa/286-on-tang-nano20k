// Between the machine and the SDRAM controller (gw2ar_sdram).
// Two clients: the video line fetch (first) and the CPU (16-bit accesses).
//
// A cache in block RAM keeps what was read: 2048 lines of 16 bytes (32 KB), one line per
// place (the line of address A is kept at A[14:4]). A read looks there first; if the line is
// not there, the 16 bytes are read from the SDRAM in one burst and kept. A write goes to the
// SDRAM and, if its line is kept, into the cache as well, so the cache is always true. The
// CPU is told at once that a write is done and goes on while the SDRAM takes it; reads the
// cache can answer are answered meanwhile (also during a video read).
// Writes wait for the SDRAM in a buffer of 64 bits: the next write joins the one waiting there
// if it is to the same 64 bits, so a fill or a copy needs one SDRAM write for up to four words. Reads
// of the SDRAM by the CPU, the sound and the monitor go after the write that waits.
// Memory that is read in order is read ahead: when two lines after each other were not there, the
// next one is fetched as soon as the CPU begins with the one before it and the SDRAM is free.
// The video and the planes do not wait for it: the picture may show a word one fetch late, and
// the planes have addresses of their own (the top 256 KB).
// Video reads 16 bytes at a time; they stay in vf_rdata until its next read.
// The Sound Blaster and the monitor read single bytes (a plain SDRAM read; the SDRAM always has
// what was written). The monitor also writes them: the cache then forgets the line at that place.
`timescale 1ns/1ps
module cache_ram #(parameter int W = 8, parameter int A = 11) (
    input  logic         clk,
    input  logic         we,
    input  logic [A-1:0] wa,
    input  logic [W-1:0] wd,
    input  logic [A-1:0] ra,
    output logic [W-1:0] rd
);
    logic [W-1:0] mem [0:(1 << A) - 1];
    always_ff @(posedge clk) begin
        if (we) mem[wa] <= wd;
        rd <= mem[ra];
    end
endmodule

module sdram_bridge (
    input  logic        clk,
    input  logic        reset,
    // CPU
    input  logic        mem_req,
    input  logic        mem_fetch,      // the read is code (not used: all reads are alike)
    input  logic        mem_we,
    input  logic [23:0] mem_addr,
    input  logic [1:0]  mem_be,
    input  logic [15:0] mem_wdata,
    output logic [15:0] mem_rdata,
    output logic        mem_ack /*verilator public_flat_rd*/,   // (means nothing without mem_req)
    input  logic [23:1] mem_next,       // the next clock's mem_addr, and whether it can be relied
    input  logic        mem_next_ok,    // on if there is a request then
    // video: 16 bytes from vf_addr (a multiple of 16)
    input  logic        vf_req,
    input  logic [22:0] vf_addr,
    input  logic        vf_more,        // with vf_ack: the next request comes in the next clock
    output logic [127:0] vf_rdata,
    output logic        vf_ack,
    // sound and the monitor: one byte
    input  logic        dm_req,
    input  logic        dm_we,
    input  logic [7:0]  dm_wdata,
    input  logic [22:0] dm_addr,
    output logic [7:0]  dm_rdata,
    output logic        dm_ack,
    // the EGA planes: a 32-bit word is read, or two in order (px_two); 64 bits are written (px_addr = number of the 32-bit word in their 256 KB)
    input  logic        px_req,
    input  logic        px_we, px_two,
    input  logic [15:0] px_addr,
    input  logic [63:0] px_wdata,
    input  logic [7:0]  px_wmask,
    output logic [63:0] px_rdata,
    output logic        px_ack,
    // SDRAM controller: req held until complete, then low for a cycle
    output logic        sd_req,
    output logic        sd_read, sd_write,
    output logic        sd_burst,       // with sd_read: four words, in sd_brdata,
    output logic        sd_long,        // ... or two if not sd_long
    output logic [22:0] sd_addr,
    output logic [63:0] sd_wdata,       // written to the 8 bytes at sd_addr[22:3]
    output logic [7:0]  sd_wmask,
    input  logic [127:0] sd_brdata,     // what was read, the first word lowest
    input  logic        sd_complete,
    output logic        sd_refresh
);
    typedef enum logic [1:0] {IDLE, BUSY, DONE, CLEAR} state_t;
    state_t st_q;
    logic        owner_video_q, owner_dma_q, owner_px_q, owner_ah_q;
    logic        lk_q;                  // the cache's answer is for the present request
    logic [10:0] clr_q;
    logic [8:0]  ref_q;
    assign sd_refresh = ref_q[8];
    logic        px_two_q;
    assign sd_long    = !owner_px_q;
    // the planes take their answer in the clock in which it comes
    assign px_ack     = st_q == BUSY && sd_complete && owner_px_q;
    assign px_rdata   = sd_brdata[63:0];
    assign sd_burst   = sd_read && !owner_dma_q && (!owner_px_q || px_two_q);

    logic [23:1] at_q;                  // while lk_q: mem_addr, from a register
    wire above   = at_q[23];                          // nothing above 8 MB
    wire cpu_new = mem_req;             // a request ends in the clock of its mem_ack

    // ── the cache ──
    logic [127:0] line;                 // the line at mem_addr[14:4]
    logic [8:0]   tag;                  // which line that is: {kept, address 22:15}
    logic         upd_q;                // the CPU wrote into the line upd_at_q in the clock before:
    logic [10:0]  upd_at_q;             // what was looked up of that line then is old
    wire old   = upd_q && upd_at_q == at_q[14:4];
    wire hit   = tag[8] && tag[7:0] == at_q[22:15];
    wire take  = cpu_new && lk_q && !above;
    wire free   = st_q == IDLE || st_q == DONE;       // sd_req is low: the next access can start
    logic        wb_q;                  // the write that waits
    logic [22:3] wb_addr_q;
    logic [63:0] wb_data_q;
    logic [7:0]  wb_mask_q;
    logic        ah_keep_q;             // the line that was read ahead has come (it can be the one that the CPU waits for)
    // When a line of the SVGA mode is in a hurry (vf_more) its reads go in pairs: after the first of two the
    // others wait the one clock until the second starts. One for one, the CPU's reads would make it late.
    logic       vid_two_q;
    wire vid_hold = vf_ack && vf_more && vid_two_q;
    wire vid_go = free && vf_req && !vf_ack;
    wire dma_go = free && !vid_go && !vid_hold && dm_req && !dm_ack && !wb_q;
    wire px_go  = free && !vid_go && !vid_hold && !dma_go && px_req;
    wire can_go = free && !vid_go && !vid_hold && !dma_go && !px_go;
    wire rd_go  = take && !mem_we && !hit && can_go && !wb_q && !ah_keep_q;   // read the line from the SDRAM
    // Reading ahead. The line comes while the CPU goes on: it is kept in the clock after it has come
    // (no write is taken then), and not at all if the CPU wrote to it in the meantime.
    logic [22:4] seq_q;                 // the last line that was fetched
    logic [22:4] next_q;                // the one after it
    logic        seq_ok_q, ah_want_q;   // ... it came in order; the next one is wanted
    logic        ah_drop_q;             // it is out of date
    wire at_next = at_q[22:4] == next_q;
    wire ah_go  = ah_want_q && can_go && !wb_q && !rd_go;
    wire wb_go  = can_go && wb_q;                     // the write that waits goes to the SDRAM
    wire join_ok = wb_q && !wb_go && !ah_keep_q && wb_addr_q == at_q[22:3];
    wire room   = (!wb_q || wb_go) && !dm_req && !ah_keep_q;        // (the sound does not wait for a long fill)
    wire wr_go  = take && mem_we && (room || join_ok);
    wire fill   = (st_q == BUSY && sd_complete && !owner_video_q && !owner_dma_q && !owner_px_q && !owner_ah_q && sd_read) ||
                  (ah_keep_q && !ah_drop_q);
    wire clear  = st_q == CLEAR;
    wire forget = st_q == BUSY && sd_complete && owner_dma_q && sd_write;   // a byte was written behind the cache
    // The answer goes to the CPU in the same clock: a kept read takes one clock, if the
    // CPU told its address in the clock before (it nearly always does), and two if not.
    assign mem_ack   = lk_q && (above || (mem_we ? room || join_ok : hit && !old));
    assign mem_rdata = above ? 16'hFFFF : line[{at_q[3:1], 4'b0} +: 16];

    cache_ram #(.W(9)) tags (.clk, .we(fill || clear || forget), .wa(clear ? clr_q : sd_addr[14:4]),
        .wd(clear || forget ? 9'd0 : {1'b1, sd_addr[22:15]}), .ra(mem_next[14:4]), .rd(tag));
    for (genvar i = 0; i < 16; i++) begin : lane
        wire upd = wr_go && hit && at_q[3:1] == 3'(i / 2) && mem_be[i % 2];
        cache_ram bytes (.clk, .we(fill || upd), .wa(fill ? sd_addr[14:4] : at_q[14:4]),
            .wd(fill ? sd_brdata[i*8 +: 8] : mem_wdata[(i % 2)*8 +: 8]),
            .ra(mem_next[14:4]), .rd(line[i*8 +: 8]));
    end

`ifdef VERILATOR
    always_ff @(posedge clk)
        if (!reset && mem_req && lk_q && at_q != mem_addr[23:1]) $fatal(1, "announced %h, came %h", {at_q, 1'b0}, mem_addr);
    always_ff @(posedge clk)
        if (!reset && fill && wr_go) $fatal(1, "a write to %h in the clock in which a line is kept", {at_q, 1'b0});
`endif

    always_ff @(posedge clk) begin
        vf_ack <= 1'b0; dm_ack <= 1'b0;
        ref_q <= ref_q + 9'd1;
        if (vid_go) vid_two_q <= !vid_two_q;
        // the cache is looked up in the clock before; not if a line was written in that clock
        lk_q <= mem_next_ok && !fill && !clear && !forget;
        at_q <= mem_next;
        upd_q <= wr_go && hit; upd_at_q <= at_q[14:4];
        ah_keep_q <= st_q == BUSY && sd_complete && owner_ah_q;
        if (wr_go && at_q[22:4] == seq_q) ah_drop_q <= 1'b1;     // (seq_q: the one that is on its way)
        if (take && !mem_we && hit && seq_ok_q && at_q[22:4] == seq_q && !ah_want_q && !owner_ah_q) ah_want_q <= 1'b1;
        if (rd_go) begin
            seq_q <= at_q[22:4]; next_q <= at_q[22:4] + 19'd1;
            seq_ok_q <= at_next; ah_want_q <= 1'b0;
        end
        if (ah_go) begin
            seq_q <= next_q; next_q <= next_q + 19'd1;
            ah_want_q <= 1'b0; ah_drop_q <= wr_go && at_next;
        end
        case (st_q)
            IDLE, DONE: begin
                st_q <= IDLE; owner_ah_q <= 1'b0;
                if (vid_go) begin
                    owner_video_q <= 1'b1; owner_dma_q <= 1'b0; owner_px_q <= 1'b0;
                    sd_addr <= vf_addr; sd_read <= 1'b1; sd_write <= 1'b0;
                    sd_req <= 1'b1; st_q <= BUSY;
                end else if (dma_go) begin
                    owner_video_q <= 1'b0; owner_dma_q <= 1'b1; owner_px_q <= 1'b0;
                    sd_addr <= {dm_addr[22:2], 2'b00}; sd_read <= !dm_we; sd_write <= dm_we;
                    sd_wdata <= {8{dm_wdata}}; sd_wmask <= 8'd1 << dm_addr[2:0];
                    sd_req <= 1'b1; st_q <= BUSY;
                end else if (px_go) begin               // the planes are the top 256 KB of the SDRAM
                    owner_video_q <= 1'b0; owner_dma_q <= 1'b0; owner_px_q <= 1'b1;
                    sd_addr <= {5'h1F, px_addr, 2'b00}; sd_read <= !px_we; sd_write <= px_we;
                    px_two_q <= px_two;
                    sd_wdata <= px_wdata; sd_wmask <= px_wmask;
                    sd_req <= 1'b1; st_q <= BUSY;
                end else if (rd_go || wb_go) begin
                    owner_video_q <= 1'b0; owner_dma_q <= 1'b0; owner_px_q <= 1'b0;
                    sd_read <= !wb_q; sd_write <= wb_q;
                    sd_addr <= wb_q ? {wb_addr_q, 3'b000} : {at_q[22:4], 4'b0};
                    sd_wdata <= wb_data_q;
                    sd_wmask <= wb_mask_q;
                    sd_req <= 1'b1; st_q <= BUSY;
                end else if (ah_go) begin
                    owner_video_q <= 1'b0; owner_dma_q <= 1'b0; owner_px_q <= 1'b0; owner_ah_q <= 1'b1;
                    sd_read <= 1'b1; sd_write <= 1'b0; sd_addr <= {next_q, 4'b0};
                    sd_req <= 1'b1; st_q <= BUSY;
                end
            end
            BUSY: if (sd_complete) begin
                sd_req <= 1'b0; st_q <= DONE;
                if (owner_video_q) begin vf_rdata <= sd_brdata; vf_ack <= 1'b1; end
                if (owner_dma_q) begin dm_rdata <= sd_brdata[dm_addr[1:0]*8 +: 8]; dm_ack <= 1'b1; end
            end                                          // a CPU read: the line is now kept, see 'fill'
            CLEAR: begin                                 // after reset: nothing is kept
                clr_q <= clr_q + 11'd1;
                if (clr_q == '1) st_q <= IDLE;
            end
        endcase
        if (wb_go) begin wb_q <= 1'b0; wb_mask_q <= 8'b0; end
        if (wr_go) begin
            wb_q <= 1'b1; wb_addr_q <= at_q[22:3];
            for (int i = 0; i < 8; i++)
                if (at_q[2:1] == 2'(i / 2) && mem_be[i % 2]) begin
                    wb_data_q[i*8 +: 8] <= mem_wdata[(i % 2)*8 +: 8]; wb_mask_q[i] <= 1'b1;
                end
        end
        if (reset) begin
            wb_q <= 1'b0; wb_mask_q <= 8'b0;
            st_q <= CLEAR; clr_q <= '0; lk_q <= 1'b0; upd_q <= 1'b0;
            owner_ah_q <= 1'b0; ah_keep_q <= 1'b0; ah_drop_q <= 1'b0; ah_want_q <= 1'b0; seq_ok_q <= 1'b0;
            sd_req <= 1'b0; sd_read <= 1'b0; sd_write <= 1'b0; owner_dma_q <= 1'b0; dm_ack <= 1'b0; owner_px_q <= 1'b0;
            vf_ack <= 1'b0; vid_two_q <= 1'b0;
        end
    end
endmodule
