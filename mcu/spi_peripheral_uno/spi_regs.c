#include "spi_regs.h"

void spi_regs_init(spi_regs_t *r)
{
    r->scratch = r->led = r->xfers = r->buttons = 0;
    r->addr = r->write = r->count = 0;
}

uint8_t spi_regs_read(const spi_regs_t *r, uint8_t addr)
{
    switch (addr) {
    case REG_ID:      return SPI_REGS_ID;
    case REG_VERSION: return SPI_REGS_VERSION;
    case REG_SCRATCH: return r->scratch;
    case REG_LED:     return r->led;
    case REG_XFERS:   return r->xfers;
    case REG_BUTTONS: return r->buttons;
    default:          return 0x00;
    }
}

static void spi_regs_write(spi_regs_t *r, uint8_t addr, uint8_t v)
{
    switch (addr) {
    case REG_SCRATCH: r->scratch = v; break;
    case REG_LED:     r->led = v;     break;
    default:          break;          /* read-only or unused */
    }
}

uint8_t spi_regs_begin(spi_regs_t *r)
{
    r->count = 0;
    return 0x00;
}

uint8_t spi_regs_byte(spi_regs_t *r, uint8_t in)
{
    if (r->count == 0) {                       /* command byte: {rw, addr[6:0]} */
        r->write = in >> 7;
        r->addr = in & 0x7F;
    } else {                                   /* data byte, then the next address */
        if (r->write)
            spi_regs_write(r, r->addr, in);
        r->addr = (r->addr + 1) & 0x7F;
    }
    if (r->count < 2)
        r->count++;
    return spi_regs_read(r, r->addr);
}

void spi_regs_end(spi_regs_t *r)
{
    r->xfers++;
}
