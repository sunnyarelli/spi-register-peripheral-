// SPI register peripheral on an Arduino Uno / Nano (ATmega328P, 5 V), hardware SPI in
// peripheral (slave) mode 0. Same protocol and registers as the FPGA version.
//
//   D10 CS (in)   D11 MOSI (in)   D12 MISO (out)   D13 SCK (in)
//   D7  LED0 (register 0x03 bit 0)   D6 LED1 (bit 1)   D2 button to GND (register 0x05 bit 0)
//
// The reply to each byte is loaded in the SPI interrupt, so the controller must leave a short
// gap between bytes (spi_controller uses 20 us) and keep SCK at 250 kHz or below.

#include "spi_regs.h"

const uint8_t LED0_PIN = 7, LED1_PIN = 6, BUTTON_PIN = 2;

static spi_regs_t regs;

// CS (PB2 / D10) changed: start or end of a frame.
ISR(PCINT0_vect)
{
    if (PINB & _BV(PB2)) {
        spi_regs_end(&regs);
    } else {
        SPDR = spi_regs_begin(&regs);
    }
}

// One byte shifted in; load the reply for the next byte.
ISR(SPI_STC_vect)
{
    SPDR = spi_regs_byte(&regs, SPDR);
}

void setup()
{
    spi_regs_init(&regs);
    pinMode(LED0_PIN, OUTPUT);
    pinMode(LED1_PIN, OUTPUT);
    pinMode(BUTTON_PIN, INPUT_PULLUP);

    pinMode(SS, INPUT);
    pinMode(MOSI, INPUT);
    pinMode(SCK, INPUT);
    pinMode(MISO, OUTPUT);
    SPCR = _BV(SPE) | _BV(SPIE);          // enable, peripheral mode, mode 0, MSB first
    SPDR = 0x00;

    PCMSK0 |= _BV(PCINT2);                // pin-change interrupt on D10 (CS)
    PCICR |= _BV(PCIE0);

    Serial.begin(115200);
    Serial.println(F("spi_peripheral_uno ready (ID 0x5A)"));
}

void loop()
{
    uint8_t led = regs.led;
    digitalWrite(LED0_PIN, led & 0x01 ? HIGH : LOW);
    digitalWrite(LED1_PIN, led & 0x02 ? HIGH : LOW);
    regs.buttons = digitalRead(BUTTON_PIN) == LOW ? 0x01 : 0x00;
}
