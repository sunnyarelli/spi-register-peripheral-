# SPI register peripheral: FPGA or MCU

A small proof of concept of an SPI peripheral with a register map. You can build it two ways:

- **FPGA:** Verilog for a Lattice iCE40 (iCEBreaker board), built with the open-source yosys / nextpnr flow.
- **MCU:** an Arduino Uno / Nano running as an SPI peripheral, in plain C with the same protocol.

An Arduino sketch acts as the SPI controller. It reads and writes every register, prints PASS or FAIL,
then counts on the peripheral's LEDs and reports its button.

```
 controller (MCU)                         peripheral (FPGA or MCU)
 Nucleo-64 / ESP32 / Uno   ── SCK  ──▶   iCEBreaker (iCE40UP5K)   or   Arduino Uno
                           ── MOSI ──▶
                           ◀── MISO ──   registers: ID, VERSION, SCRATCH, LED, XFERS, BUTTONS
                           ── CS   ──▶   LEDs + button
```

## Folder layout

```
fpga/rtl/spi_regs.v           SPI peripheral and registers (portable Verilog)
fpga/rtl/top_icebreaker.v     iCEBreaker top level (LEDs, button, tristate MISO)
fpga/icebreaker.pcf           FPGA pin constraints
fpga/sim/tb_spi_regs.v        self-checking testbench
fpga/Makefile                 sim, gatesim, bitstream, program
mcu/spi_controller/           Arduino sketch: SPI controller and self-test
mcu/spi_peripheral_uno/       Arduino sketch: SPI peripheral on an Uno / Nano
mcu/test/test_spi_regs.c      PC test of the peripheral's register logic
```

## SPI protocol

- **SPI mode:** mode 0 (CPOL 0, CPHA 0), MSB first, 8-bit bytes.
- **Frame:** CS low, then a command byte, then one or more data bytes, then CS high.
- **Command byte:** `{RW, ADDR[6:0]}`. RW = 1 writes and RW = 0 reads.
- **Data bytes:** each one reads (on MISO) or writes (from MOSI) the register at ADDR. ADDR then
  increments, so one frame can read or write several consecutive registers. It wraps from 0x7F to 0x00.
- **MISO:** 0x00 during the command byte. The FPGA releases MISO (high impedance) while CS is high,
  so the bus can be shared with other devices.

Example frames:

| Action | MOSI | MISO |
|---|---|---|
| Read ID | `00 00` | `00 5A` |
| Read ID and VERSION | `00 00 00` | `00 5A 01` |
| Write 0x03 to LED | `83 03` | `00 xx` |
| Write SCRATCH = 0x77, LED = 0x01 | `82 77 01` | `00 xx xx` |

## Register map

| Addr | Name | Access | Reset | Description |
|---|---|---|---|---|
| 0x00 | ID | R | 0x5A | Fixed device ID |
| 0x01 | VERSION | R | 0x01 | Design version |
| 0x02 | SCRATCH | R/W | 0x00 | Free byte for read-back tests |
| 0x03 | LED | R/W | 0x00 | Bit 0 = LED0, bit 1 = LED1 |
| 0x04 | XFERS | R | 0x00 | Completed frames (CS low to high), wraps at 256 |
| 0x05 | BUTTONS | R | – | Bit 0 = 1 while the button is pressed |
| 0x06–0x7F | – | R | 0x00 | Unused: read as 0, writes ignored |

Writes to read-only registers are ignored.

## SPI pins

### Controller boards (`mcu/spi_controller`, default hardware SPI pins)

| Signal | Direction | Arduino Uno / Nano | Nucleo-64 (STM32, e.g. F401RE) | ESP32 DevKit (VSPI) |
|---|---|---|---|---|
| SCK | out | D13 | D13 = PA5 | GPIO18 |
| MISO | in | D12 | D12 = PA6 | GPIO19 |
| MOSI | out | D11 | D11 = PA7 | GPIO23 |
| CS | out | D10 | D10 = PB6 | GPIO5 |
| GND | – | GND | GND | GND |

On a Nucleo-F401RE, the green user LED LD2 is also on PA5, so it flickers with SCK. That is
harmless. To use another CS pin, define `CS_PIN` at the top of the sketch.

### FPGA peripheral: iCEBreaker v1.0 (iCE40UP5K-SG48), PMOD1A

| Signal | Direction | PMOD1A pin | iCE40 package pin |
|---|---|---|---|
| CS (active low) | in | 1 | 4 |
| MOSI | in | 2 | 2 |
| MISO | out (tristate) | 3 | 47 |
| SCK | in | 4 | 45 |
| GND | – | 5 or 11 | – |
| 3.3 V | – | 6 or 12 | – (do not connect to the controller's supply) |

On-board parts: green LED = register bit 0 (pin 37), red LED = bit 1 (pin 11), user button =
BUTTONS bit 0 (pin 10), 12 MHz clock on pin 35. To move the SPI pins, edit `fpga/icebreaker.pcf`.

### MCU peripheral: Arduino Uno / Nano (`mcu/spi_peripheral_uno`)

| Signal | Direction | Pin |
|---|---|---|
| CS (active low) | in | D10 |
| MOSI | in | D11 |
| MISO | out | D12 |
| SCK | in | D13 |
| LED0 / LED1 | out | D7 / D6 (each through a 330 Ω resistor to an LED to GND) |
| Button | in | D2 to GND (internal pull-up) |

D13 is SCK, so the Uno's on-board LED cannot be used for the LED register.

## Wiring

**Path A: MCU controller and FPGA peripheral (3.3 V).** Use a Nucleo-64 or ESP32. Connect
SCK, MOSI, MISO and CS to the PMOD1A pins above, and connect GND to GND.

> The iCE40 pins are 3.3 V only. **Do not drive them from a 5 V Uno** unless you add a level shifter.

**Path B: MCU controller and MCU peripheral (two Uno / Nano boards, 5 V).** Connect D10, D11,
D12 and D13 straight across between the boards, and connect GND to GND.

Keep the wires short (under 20 cm) and run a ground wire alongside them.

## Timing

| Peripheral | SCK | Gap between bytes | Notes |
|---|---|---|---|
| FPGA | up to 1.5 MHz (tested in simulation at 1 and 1.5 MHz) | none | SCK, CS and MOSI are sampled by the 12 MHz clock; SCK must stay below clk / 8 |
| Arduino Uno | up to 250 kHz | ≥ 20 µs | each reply is loaded in the SPI interrupt |

The controller defaults to 250 kHz with a 20 µs gap between bytes, which works with both
peripherals. For the FPGA you can raise `SPI_HZ` to 1000000 and set `INTER_BYTE_US` to 0.

## Build and run

### FPGA

Open a shell with the oss-cad-suite tools on PATH (on Windows, run
`C:\Lattice\oss-cad-suite\environment.bat`, or `environment.ps1` in PowerShell), then:

```sh
cd fpga
make sim        # RTL testbench, prints "PASS"
make gatesim    # same testbench on the synthesized netlist
make            # bitstream: build/top.bin
make prog       # program the iCEBreaker flash over USB (iceprog)
```

If `make` is not available, run the equivalent commands directly:

```sh
mkdir -p build
iverilog -g2012 -o build/tb.vvp sim/tb_spi_regs.v rtl/spi_regs.v && vvp -n build/tb.vvp
yosys -q -p "synth_ice40 -top top -json build/top.json" rtl/spi_regs.v rtl/top_icebreaker.v
nextpnr-ice40 --up5k --package sg48 --freq 12 --json build/top.json --pcf icebreaker.pcf --asc build/top.asc
icepack build/top.asc build/top.bin
iceprog build/top.bin
```

On Windows, iceprog needs the iCEBreaker's FTDI interface 0 bound to the WinUSB driver (for
example with Zadig).

### MCU

Open the sketches in the Arduino IDE, or build them with arduino-cli:

```sh
arduino-cli compile -b arduino:avr:uno mcu/spi_peripheral_uno
arduino-cli compile -b arduino:avr:uno mcu/spi_controller
arduino-cli compile -b STMicroelectronics:stm32:Nucleo_64:pnum=NUCLEO_F401RE mcu/spi_controller
```

Upload the peripheral sketch first (path B only), then the controller. Open the controller's
serial monitor at 115200 baud and expect output like this:

```
spi_controller self-test
ok   ID = 0x5A
ok   VERSION = 0x01
...
PASS
```

After the self-test, the two LEDs count 0 to 3 and every button press is printed. Send `t` to
run the self-test again.

PC test of the peripheral's register logic (any C compiler):

```sh
cd mcu/test
gcc -std=c99 -Wall -Wextra -I../spi_peripheral_uno -o test_spi_regs test_spi_regs.c ../spi_peripheral_uno/spi_regs.c
./test_spi_regs     # prints "PASS"
```

## What has been checked

- **FPGA RTL simulation:** every register, bursts, read-only protection, the frame counter, the
  button, and MISO released while CS is high. It passes at 1 MHz and 1.5 MHz SCK; at 3 MHz it
  fails, as expected.
- **Gate-level simulation:** the synthesized iCE40 netlist passes the same testbench.
- **iCEBreaker build:**
  - The design places and routes on the iCEBreaker: 140 of 5280 logic cells.
  - Timing: about 63 MHz possible against the 12 MHz clock.
  - It produces a bitstream.
- **Arduino sketches:** both compile without warnings for the Uno, and the controller also compiles
  for the Nucleo-F401RE.
- **PC test:** the Uno peripheral's register logic passes the same checks as the FPGA testbench.

It has not yet been run on real boards.

## Ideas for next steps

- A longer burst register (for example a small FIFO or a block of RAM) to measure throughput.
- An interrupt line from the peripheral to the controller when the button changes.
- A CRC byte at the end of each frame.
- Porting the FPGA top level to another board: write a new top file and constraints file; `spi_regs.v`
  does not change.
