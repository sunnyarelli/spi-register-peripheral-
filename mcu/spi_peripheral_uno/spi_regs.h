/* SPI register peripheral: the same protocol and register map as the FPGA version
 * (fpga/rtl/spi_regs.v). Hardware independent, so it also builds on a PC for tests. */
#ifndef SPI_REGS_H
#define SPI_REGS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SPI_REGS_ID       0x5A
#define SPI_REGS_VERSION  0x01

enum {
    REG_ID      = 0x00,  /* R   0x5A */
    REG_VERSION = 0x01,  /* R   0x01 */
    REG_SCRATCH = 0x02,  /* R/W free byte for read-back tests */
    REG_LED     = 0x03,  /* R/W bit 0 = LED0, bit 1 = LED1 */
    REG_XFERS   = 0x04,  /* R   completed frames (CS low to high), wraps at 256 */
    REG_BUTTONS = 0x05   /* R   bit 0 = button pressed */
};

typedef struct {
    volatile uint8_t scratch, led, xfers, buttons;  /* shared with the main loop */
    uint8_t addr, write, count;                     /* frame state, used in the ISR only */
} spi_regs_t;

void    spi_regs_init(spi_regs_t *r);
/* CS went low. Returns the byte to send during the command byte (always 0x00). */
uint8_t spi_regs_begin(spi_regs_t *r);
/* One byte received. Returns the byte to send during the next transfer. */
uint8_t spi_regs_byte(spi_regs_t *r, uint8_t in);
/* CS went high. */
void    spi_regs_end(spi_regs_t *r);
uint8_t spi_regs_read(const spi_regs_t *r, uint8_t addr);

#ifdef __cplusplus
}
#endif

#endif
