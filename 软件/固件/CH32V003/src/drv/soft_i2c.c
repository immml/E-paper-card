/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Bit-banged master. The bus is open-drain and relies on external pull-ups;
 * internal pull-ups are enabled as a fallback. */
#include "ch32fun.h"
#include "board.h"
#include "soft_i2c.h"

#define HALF_PERIOD_US 3u

static inline void scl_low(void) { funDigitalWrite(PIN_PMIC_SCL, FUN_LOW); }
static inline void scl_release(void) { funDigitalWrite(PIN_PMIC_SCL, FUN_HIGH); }
static inline void sda_low(void) { funDigitalWrite(PIN_PMIC_SDA, FUN_LOW); }
static inline void sda_release(void) { funDigitalWrite(PIN_PMIC_SDA, FUN_HIGH); }
static inline bool sda_read(void) { return funDigitalRead(PIN_PMIC_SDA); }

static void i2c_delay(void) { Delay_Us(HALF_PERIOD_US); }

void soft_i2c_init(void)
{
    funPinMode(PIN_PMIC_SCL, GPIO_Speed_10MHz | GPIO_CNF_OUT_OD);
    funPinMode(PIN_PMIC_SDA, GPIO_Speed_10MHz | GPIO_CNF_OUT_OD);
    scl_release();
    sda_release();
    i2c_delay();
}

static void i2c_start(void)
{
    sda_release();
    scl_release();
    i2c_delay();
    sda_low();
    i2c_delay();
    scl_low();
}

static void i2c_stop(void)
{
    sda_low();
    i2c_delay();
    scl_release();
    i2c_delay();
    sda_release();
    i2c_delay();
}

static bool i2c_write_byte(uint8_t value)
{
    for (uint8_t bit = 0; bit < 8; ++bit) {
        if (value & 0x80u) {
            sda_release();
        } else {
            sda_low();
        }
        value = (uint8_t)(value << 1);
        i2c_delay();
        scl_release();
        i2c_delay();
        scl_low();
    }
    sda_release();
    i2c_delay();
    scl_release();
    i2c_delay();
    bool ack = !sda_read();
    scl_low();
    return ack;
}

static uint8_t i2c_read_byte(bool ack)
{
    uint8_t value = 0;
    sda_release();
    for (uint8_t bit = 0; bit < 8; ++bit) {
        scl_release();
        i2c_delay();
        value = (uint8_t)((value << 1) | (sda_read() ? 1u : 0u));
        scl_low();
        i2c_delay();
    }
    if (ack) {
        sda_low();
    } else {
        sda_release();
    }
    i2c_delay();
    scl_release();
    i2c_delay();
    scl_low();
    sda_release();
    return value;
}

bool soft_i2c_write_reg(uint8_t address7, uint8_t reg, uint8_t value)
{
    i2c_start();
    bool ok = i2c_write_byte((uint8_t)(address7 << 1));
    ok = ok && i2c_write_byte(reg);
    ok = ok && i2c_write_byte(value);
    i2c_stop();
    return ok;
}

bool soft_i2c_read_regs(uint8_t address7, uint8_t reg, uint8_t *data, uint8_t length)
{
    i2c_start();
    bool ok = i2c_write_byte((uint8_t)(address7 << 1));
    if (!ok) {
        i2c_stop();
        return false;
    }
    ok = i2c_write_byte(reg);
    if (!ok) {
        i2c_stop();
        return false;
    }
    i2c_start();
    ok = i2c_write_byte((uint8_t)((address7 << 1) | 1u));
    if (!ok) {
        i2c_stop();
        return false;
    }
    for (uint8_t i = 0; i < length; ++i) {
        data[i] = i2c_read_byte(i + 1u < length);
    }
    i2c_stop();
    return true;
}
