# iCEBreaker (iCE40UP5K) build with the open-source flow (oss-cad-suite: yosys, nextpnr, icestorm).
#   make sim      RTL testbench
#   make gatesim  same testbench on the synthesized netlist
#   make          bitstream build/top.bin
#   make prog     program the board's SPI flash with iceprog

RTL   = rtl/spi_regs.v rtl/top_icebreaker.v
BUILD = build
CELLS = $(shell yosys-config --datdir)/ice40/cells_sim.v

all: $(BUILD)/top.bin

$(BUILD):
	mkdir -p $(BUILD)

sim: | $(BUILD)
	iverilog -g2012 -Wall -o $(BUILD)/tb.vvp sim/tb_spi_regs.v rtl/spi_regs.v
	vvp -n $(BUILD)/tb.vvp

gatesim: | $(BUILD)
	yosys -q -p "read_verilog rtl/spi_regs.v; synth_ice40 -top spi_regs; write_verilog -noattr $(BUILD)/spi_regs_syn.v"
	iverilog -g2012 -o $(BUILD)/tb_syn.vvp sim/tb_spi_regs.v $(BUILD)/spi_regs_syn.v $(CELLS)
	vvp -n $(BUILD)/tb_syn.vvp

$(BUILD)/top.json: $(RTL) | $(BUILD)
	yosys -q -p "synth_ice40 -top top -json $@" $(RTL)

$(BUILD)/top.asc: $(BUILD)/top.json icebreaker.pcf
	nextpnr-ice40 --up5k --package sg48 --freq 12 --json $< --pcf icebreaker.pcf --asc $@

$(BUILD)/top.bin: $(BUILD)/top.asc
	icepack $< $@

prog: $(BUILD)/top.bin
	iceprog $<

clean:
	rm -rf $(BUILD)

.PHONY: all sim gatesim prog clean
