`timescale 1ns / 1ps
// SPI register peripheral (SPI mode 0, MSB first).
//
// Frame: CS low, command byte, then one or more data bytes, CS high.
//   command = {rw, addr[6:0]}; rw = 1 writes, rw = 0 reads.
//   Each data byte reads (MISO) or writes (MOSI) the register at addr, and addr then
//   increments, so one frame can read or write several consecutive registers.
//   MISO is 0x00 during the command byte and high impedance while CS is high.
//
// SCK, CS and MOSI are sampled with the system clock, so SCK must stay below clk / 8
// (1.5 MHz with a 12 MHz clock). See README.md for the register map.
module spi_regs #(
    parameter [7:0] ID      = 8'h5A,
    parameter [7:0] VERSION = 8'h01
) (
    input  wire       clk,
    input  wire       rst,       // synchronous, active high
    input  wire       sck,
    input  wire       cs_n,
    input  wire       mosi,
    output wire       miso,
    output wire       miso_oe,   // drive MISO only while selected
    output reg  [7:0] led,       // register 0x03
    input  wire [7:0] buttons    // register 0x05
);
    localparam [6:0] A_ID = 7'h00, A_VERSION = 7'h01, A_SCRATCH = 7'h02,
                     A_LED = 7'h03, A_XFERS = 7'h04, A_BUTTONS = 7'h05;

    // Two-flop synchronisers plus one more stage for edge detection.
    reg [2:0] sck_s, cs_s;
    reg [1:0] mosi_s;
    always @(posedge clk) begin
        sck_s  <= {sck_s[1:0], sck};
        cs_s   <= {cs_s[1:0], cs_n};
        mosi_s <= {mosi_s[0], mosi};
    end
    wire selected  = ~cs_s[1];
    wire sck_rise  = selected & ~sck_s[2] &  sck_s[1];
    wire sck_fall  = selected &  sck_s[2] & ~sck_s[1];
    wire cs_start  =  cs_s[2] & ~cs_s[1];
    wire cs_end    = ~cs_s[2] &  cs_s[1];

    reg [7:0] scratch, xfers;
    reg [7:0] buttons_s;
    always @(posedge clk) buttons_s <= buttons;

    reg [3:0] bitcnt;      // 0-7 command byte, 8-15 data byte
    reg [6:0] shift_in;
    reg [7:0] shift_out;
    reg       rw;
    reg [6:0] addr;

    reg [7:0] rdata;                // value of the register at addr
    always @* begin
        case (addr)
            A_ID:      rdata = ID;
            A_VERSION: rdata = VERSION;
            A_SCRATCH: rdata = scratch;
            A_LED:     rdata = led;
            A_XFERS:   rdata = xfers;
            A_BUTTONS: rdata = buttons_s;
            default:   rdata = 8'h00;
        endcase
    end

    wire [7:0] byte_in = {shift_in, mosi_s[1]};

    always @(posedge clk) begin
        if (rst) begin
            bitcnt <= 0; shift_in <= 0; shift_out <= 0; rw <= 0; addr <= 0;
            scratch <= 0; led <= 0; xfers <= 0;
        end else begin
            if (cs_start) begin
                bitcnt    <= 0;
                shift_out <= 8'h00;
            end
            if (cs_end) begin
                xfers     <= xfers + 1'b1;
                shift_out <= 8'h00;                   // no stale bit at the next CS fall
            end

            if (sck_rise) begin
                shift_in <= byte_in[6:0];
                if (bitcnt == 4'd7) begin
                    rw   <= byte_in[7];
                    addr <= byte_in[6:0];
                end
                if (bitcnt == 4'd15) begin
                    if (rw) begin
                        case (addr)
                            A_SCRATCH: scratch <= byte_in;
                            A_LED:     led     <= byte_in;
                            default:   ;              // read-only or unused
                        endcase
                    end
                    addr   <= addr + 1'b1;
                    bitcnt <= 4'd8;                   // next data byte
                end else begin
                    bitcnt <= bitcnt + 1'b1;
                end
            end

            // Mode 0: MISO changes after the falling edge; the master samples it on the
            // next rising edge. The register value is loaded once the command (or the
            // previous data byte) is complete.
            if (sck_fall) begin
                if (bitcnt == 4'd8)
                    shift_out <= rdata;
                else
                    shift_out <= {shift_out[6:0], 1'b0};
            end
        end
    end

    assign miso    = shift_out[7];
    assign miso_oe = selected;
endmodule
