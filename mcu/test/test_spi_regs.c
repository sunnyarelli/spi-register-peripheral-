/* PC test of the register logic shared by the Arduino peripheral, with the same checks as the
 * FPGA testbench (fpga/sim/tb_spi_regs.v).
 *   gcc -std=c99 -Wall -Wextra -I../spi_peripheral_uno -o test_spi_regs test_spi_regs.c ../spi_peripheral_uno/spi_regs.c
 */
#include <stdio.h>
#include "spi_regs.h"

static spi_regs_t r;
static int errors;

/* One frame: send tx[0..n-1], return what the peripheral sent back in rx. */
static void frame(const uint8_t *tx, uint8_t *rx, int n)
{
    uint8_t out = spi_regs_begin(&r);
    for (int i = 0; i < n; i++) {
        rx[i] = out;                   /* shifted out while tx[i] is shifted in */
        out = spi_regs_byte(&r, tx[i]);
    }
    spi_regs_end(&r);
}

static uint8_t read_reg(uint8_t a)
{
    uint8_t tx[2] = {a & 0x7F, 0}, rx[2];
    frame(tx, rx, 2);
    return rx[1];
}

static void write_reg(uint8_t a, uint8_t v)
{
    uint8_t tx[2] = {0x80 | a, v}, rx[2];
    frame(tx, rx, 2);
}

static void check(const char *what, unsigned got, unsigned want)
{
    if (got != want) {
        errors++;
        printf("FAIL %s: got 0x%02x, want 0x%02x\n", what, got, want);
    } else {
        printf("ok   %s = 0x%02x\n", what, got);
    }
}

int main(void)
{
    uint8_t rx[3];
    spi_regs_init(&r);

    check("ID", read_reg(REG_ID), 0x5A);
    check("VERSION", read_reg(REG_VERSION), 0x01);

    const uint8_t burst_rd[3] = {0x00, 0, 0};
    frame(burst_rd, rx, 3);
    check("MISO during command", rx[0], 0x00);
    check("burst ID", rx[1], 0x5A);
    check("burst VERSION", rx[2], 0x01);

    write_reg(REG_SCRATCH, 0xA5); check("SCRATCH after 0xA5", read_reg(REG_SCRATCH), 0xA5);
    write_reg(REG_SCRATCH, 0x3C); check("SCRATCH after 0x3C", read_reg(REG_SCRATCH), 0x3C);
    write_reg(REG_ID, 0xFF);      check("ID is read-only", read_reg(REG_ID), 0x5A);
    check("unused address", read_reg(0x40), 0x00);

    const uint8_t burst_wr[3] = {0x82, 0x77, 0x02};
    frame(burst_wr, rx, 3);
    check("LED output", r.led, 0x02);
    const uint8_t burst_rd2[3] = {0x02, 0, 0};
    frame(burst_rd2, rx, 3);
    check("burst SCRATCH", rx[1], 0x77);
    check("burst LED", rx[2], 0x02);

    uint8_t x0 = read_reg(REG_XFERS);
    check("XFER_COUNT counts frames", read_reg(REG_XFERS), (uint8_t)(x0 + 1));

    r.buttons = 0x01; check("BUTTONS pressed", read_reg(REG_BUTTONS), 0x01);
    r.buttons = 0x00; check("BUTTONS released", read_reg(REG_BUTTONS), 0x00);

    /* address wraps from 0x7F to 0x00 within a burst */
    const uint8_t wrap[3] = {0x7F, 0, 0};
    frame(wrap, rx, 3);
    check("burst wraps to ID", rx[2], 0x5A);

    puts(errors ? "FAILED" : "PASS");
    return errors != 0;
}
