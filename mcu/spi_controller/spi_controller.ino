// SPI controller (master) self-test for the SPI register peripheral, on either the FPGA or the
// Arduino Uno peripheral. Uses the board's default hardware SPI pins (see README.md):
//
//   board                 SCK        MISO       MOSI       CS
//   Arduino Uno / Nano    D13        D12        D11        D10
//   Nucleo-64 (STM32)     D13 PA5    D12 PA6    D11 PA7    D10 PB6
//   ESP32 DevKit (VSPI)   GPIO18     GPIO19     GPIO23     GPIO5
//
// The FPGA runs at 3.3 V: drive it from a 3.3 V board (Nucleo, ESP32), not a 5 V Uno.
// Serial monitor at 115200 baud prints each check and PASS or FAIL.

#include <SPI.h>

#ifndef CS_PIN
#define CS_PIN SS
#endif

// The FPGA accepts up to 1 MHz with no gaps. The Uno peripheral needs <= 250 kHz and a gap
// after each byte, and these defaults suit both.
const uint32_t SPI_HZ = 250000;
const unsigned INTER_BYTE_US = 20;
const unsigned CS_SETUP_US = 10;

enum { REG_ID = 0x00, REG_VERSION = 0x01, REG_SCRATCH = 0x02, REG_LED = 0x03,
       REG_XFERS = 0x04, REG_BUTTONS = 0x05 };

static unsigned failures = 0;

static uint8_t xfer(uint8_t b)
{
    uint8_t r = SPI.transfer(b);
    delayMicroseconds(INTER_BYTE_US);
    return r;
}

static void frame_begin()
{
    SPI.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(CS_PIN, LOW);
    delayMicroseconds(CS_SETUP_US);
}

static void frame_end()
{
    digitalWrite(CS_PIN, HIGH);
    SPI.endTransaction();
    delayMicroseconds(CS_SETUP_US);
}

// Read n consecutive registers starting at addr (one frame).
static void read_regs(uint8_t addr, uint8_t *buf, uint8_t n)
{
    frame_begin();
    xfer(addr & 0x7F);
    for (uint8_t i = 0; i < n; i++)
        buf[i] = xfer(0x00);
    frame_end();
}

// Write n consecutive registers starting at addr (one frame).
static void write_regs(uint8_t addr, const uint8_t *buf, uint8_t n)
{
    frame_begin();
    xfer(0x80 | (addr & 0x7F));
    for (uint8_t i = 0; i < n; i++)
        xfer(buf[i]);
    frame_end();
}

static uint8_t read_reg(uint8_t addr) { uint8_t v; read_regs(addr, &v, 1); return v; }
static void write_reg(uint8_t addr, uint8_t v) { write_regs(addr, &v, 1); }

static void check(const __FlashStringHelper *what, uint8_t got, uint8_t want)
{
    Serial.print(got == want ? F("ok   ") : F("FAIL "));
    Serial.print(what);
    Serial.print(F(" = 0x"));
    if (got < 0x10) Serial.print('0');
    Serial.print(got, HEX);
    if (got != want) {
        failures++;
        Serial.print(F(" (want 0x"));
        if (want < 0x10) Serial.print('0');
        Serial.print(want, HEX);
        Serial.print(')');
    }
    Serial.println();
}

static void self_test()
{
    uint8_t b[2];
    failures = 0;

    check(F("ID"), read_reg(REG_ID), 0x5A);
    check(F("VERSION"), read_reg(REG_VERSION), 0x01);

    read_regs(REG_ID, b, 2);
    check(F("burst ID"), b[0], 0x5A);
    check(F("burst VERSION"), b[1], 0x01);

    const uint8_t patterns[] = {0x00, 0xFF, 0xA5, 0x5A};
    for (uint8_t p : patterns) {
        write_reg(REG_SCRATCH, p);
        check(F("SCRATCH read-back"), read_reg(REG_SCRATCH), p);
    }

    write_reg(REG_ID, 0xFF);
    check(F("ID is read-only"), read_reg(REG_ID), 0x5A);

    const uint8_t pair[2] = {0x77, 0x01};          // SCRATCH, LED in one burst
    write_regs(REG_SCRATCH, pair, 2);
    read_regs(REG_SCRATCH, b, 2);
    check(F("burst SCRATCH"), b[0], 0x77);
    check(F("burst LED"), b[1], 0x01);

    uint8_t x0 = read_reg(REG_XFERS);
    check(F("XFER_COUNT +1 per frame"), read_reg(REG_XFERS), (uint8_t)(x0 + 1));

    Serial.println(failures == 0 ? F("PASS") : F("FAIL"));
}

void setup()
{
    Serial.begin(115200);
    while (!Serial && millis() < 3000) { }
    pinMode(CS_PIN, OUTPUT);
    digitalWrite(CS_PIN, HIGH);
    SPI.begin();
    delay(500);                                    // let the peripheral finish starting up
    Serial.println(F("spi_controller self-test"));
    self_test();
}

// Afterwards: count on the two LEDs and report button changes. Send 't' to repeat the test.
void loop()
{
    static uint8_t n = 0, last_btn = 0xFF;
    write_reg(REG_LED, n++ & 0x03);
    uint8_t btn = read_reg(REG_BUTTONS);
    if (btn != last_btn) {
        Serial.print(F("button "));
        Serial.println(btn & 0x01 ? F("pressed") : F("released"));
        last_btn = btn;
    }
    if (Serial.available() && Serial.read() == 't')
        self_test();
    delay(250);
}
