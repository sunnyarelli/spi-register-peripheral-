// iCEBreaker (iCE40UP5K-SG48) top level: SPI on PMOD1A, LEDs and button on the main board.
// Pin numbers are in ../icebreaker.pcf.
module top (
    input  wire CLK,        // 12 MHz
    input  wire BTN_N,      // user button, low when pressed
    output wire LEDR_N,     // red LED, active low   (LED register bit 1)
    output wire LEDG_N,     // green LED, active low (LED register bit 0)
    input  wire SPI_CS_N,   // PMOD1A pin 1
    input  wire SPI_MOSI,   // PMOD1A pin 2
    output wire SPI_MISO,   // PMOD1A pin 3
    input  wire SPI_SCK     // PMOD1A pin 4
);
    // Power-on reset: hold for 16 clocks after configuration.
    reg [4:0] por = 0;
    always @(posedge CLK) if (!por[4]) por <= por + 1'b1;
    wire rst = !por[4];

    wire [7:0] led;
    wire miso, miso_oe;

    spi_regs u_regs (
        .clk(CLK), .rst(rst),
        .sck(SPI_SCK), .cs_n(SPI_CS_N), .mosi(SPI_MOSI),
        .miso(miso), .miso_oe(miso_oe),
        .led(led), .buttons({7'b0, ~BTN_N})
    );

    // MISO is released (high impedance) while CS is high, so the bus can be shared.
    SB_IO #(.PIN_TYPE(6'b1010_01), .PULLUP(1'b0)) miso_io (
        .PACKAGE_PIN(SPI_MISO), .OUTPUT_ENABLE(miso_oe), .D_OUT_0(miso)
    );

    assign LEDG_N = ~led[0];
    assign LEDR_N = ~led[1];
endmodule
