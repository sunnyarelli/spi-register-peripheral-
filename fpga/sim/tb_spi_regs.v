// Self-checking testbench: an SPI mode 0 master exercises every register.
//   make sim   (or: iverilog -g2012 -o tb.vvp sim/tb_spi_regs.v rtl/spi_regs.v && vvp tb.vvp)
`timescale 1ns / 1ps
module tb_spi_regs;
    reg  clk = 0, rst = 1;
    reg  sck = 0, cs_n = 1, mosi = 0;
    reg  [7:0] buttons = 8'h00;
    wire miso_core, miso_oe;
    wire [7:0] led;
    wire miso = miso_oe ? miso_core : 1'bz;   // as the tristate pad drives it

    spi_regs dut (.clk(clk), .rst(rst), .sck(sck), .cs_n(cs_n), .mosi(mosi),
                  .miso(miso_core), .miso_oe(miso_oe), .led(led), .buttons(buttons));

    always #41.667 clk = ~clk;                // 12 MHz, as on the iCEBreaker

    real half_ns = 500.0;                     // SCK half period: 500 ns = 1 MHz
    integer errors = 0;

    task xfer_byte(input [7:0] tx, output [7:0] rx);
        integer i;
        begin
            for (i = 7; i >= 0; i = i - 1) begin
                mosi = tx[i];
                #(half_ns) sck = 1; rx[i] = miso;     // sample on the rising edge
                #(half_ns) sck = 0;
            end
        end
    endtask

    task frame_begin; begin cs_n = 0; #(half_ns); end endtask
    task frame_end;   begin #(half_ns) cs_n = 1; #(4 * half_ns); end endtask

    task write_reg(input [6:0] a, input [7:0] d);
        reg [7:0] rx;
        begin frame_begin; xfer_byte({1'b1, a}, rx); xfer_byte(d, rx); frame_end; end
    endtask

    task read_reg(input [6:0] a, output [7:0] d);
        reg [7:0] rx;
        begin frame_begin; xfer_byte({1'b0, a}, rx); xfer_byte(8'h00, d); frame_end; end
    endtask

    task check(input [255:0] what, input [7:0] got, input [7:0] want);
        if (got !== want) begin
            errors = errors + 1;
            $display("FAIL %0s: got 0x%02h, want 0x%02h", what, got, want);
        end else
            $display("ok   %0s = 0x%02h", what, got);
    endtask

    reg [7:0] d, d1, x0;
    integer k;
    initial begin
        repeat (20) @(posedge clk);
        rst = 0;
        repeat (5) @(posedge clk);

        for (k = 0; k < 2; k = k + 1) begin
            half_ns = (k == 0) ? 500.0 : 333.0;      // 1 MHz, then 1.5 MHz
            $display("-- SCK %0d kHz", $rtoi(500000.0 / half_ns));

            if (miso !== 1'bz) begin errors = errors + 1; $display("FAIL MISO driven while CS high"); end

            read_reg(7'h00, d); check("ID", d, 8'h5A);
            read_reg(7'h01, d); check("VERSION", d, 8'h01);

            // burst read: one command, two data bytes
            frame_begin; xfer_byte(8'h00, d); check("MISO during command", d, 8'h00);
            xfer_byte(8'h00, d); xfer_byte(8'h00, d1); frame_end;
            check("burst ID", d, 8'h5A); check("burst VERSION", d1, 8'h01);

            write_reg(7'h02, 8'hA5); read_reg(7'h02, d); check("SCRATCH after 0xA5", d, 8'hA5);
            write_reg(7'h02, 8'h3C); read_reg(7'h02, d); check("SCRATCH after 0x3C", d, 8'h3C);

            write_reg(7'h00, 8'hFF); read_reg(7'h00, d); check("ID is read-only", d, 8'h5A);
            read_reg(7'h40, d); check("unused address", d, 8'h00);

            // burst write SCRATCH and LED, then read both back in one burst
            frame_begin; xfer_byte(8'h82, d); xfer_byte(8'h77, d); xfer_byte(8'h02, d); frame_end;
            check("LED output", led, 8'h02);
            frame_begin; xfer_byte(8'h02, d); xfer_byte(8'h00, d); xfer_byte(8'h00, d1); frame_end;
            check("burst SCRATCH", d, 8'h77); check("burst LED", d1, 8'h02);

            read_reg(7'h04, x0); read_reg(7'h04, d);
            check("XFER_COUNT counts frames", d, x0 + 8'd1);

            buttons = 8'h01; repeat (3) @(posedge clk);
            read_reg(7'h05, d); check("BUTTONS pressed", d, 8'h01);
            buttons = 8'h00; repeat (3) @(posedge clk);
            read_reg(7'h05, d); check("BUTTONS released", d, 8'h00);
        end

        if (errors == 0) $display("PASS");
        else             $display("FAILED: %0d error(s)", errors);
        $finish;
    end
endmodule
