/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "ch32fun.h"
#include "board.h"
#include "ws2812.h"

#define LED_BRIGHTNESS 25u /* about 10 percent */
#define UNKNOWN_PERCENT 0xFFu

void ws2812_init(void)
{
    funPinMode(PIN_RGB, GPIO_Speed_50MHz | GPIO_CNF_OUT_PP);
    funDigitalWrite(PIN_RGB, FUN_LOW);
}

static inline void send_bit(bool one)
{
    if (one) {
        funDigitalWrite(PIN_RGB, FUN_HIGH);
        __asm__ volatile ("nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop;" ::: "memory");
        funDigitalWrite(PIN_RGB, FUN_LOW);
        __asm__ volatile ("nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop;" ::: "memory");
    } else {
        funDigitalWrite(PIN_RGB, FUN_HIGH);
        __asm__ volatile ("nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop;" ::: "memory");
        funDigitalWrite(PIN_RGB, FUN_LOW);
        __asm__ volatile ("nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;"
                          "nop; nop; nop; nop;" ::: "memory");
    }
}

static void send_byte(uint8_t value)
{
    for (uint8_t mask = 0x80u; mask != 0; mask >>= 1) {
        send_bit((value & mask) != 0);
    }
}

void ws2812_show(const rgb_t leds[WS2812_COUNT])
{
    for (uint8_t i = 0; i < WS2812_COUNT; ++i) {
        send_byte(leds[i].g);
        send_byte(leds[i].r);
        send_byte(leds[i].b);
    }
    Delay_Us(80);
}

static uint8_t scale(uint8_t value)
{
    return (uint8_t)(((uint16_t)value * LED_BRIGHTNESS) / 255u);
}

void ws2812_battery_pattern(uint8_t percent, bool charging, bool blink_on,
                            rgb_t leds[WS2812_COUNT])
{
    for (uint8_t i = 0; i < WS2812_COUNT; ++i) {
        leds[i] = (rgb_t){0, 0, 0};
    }
    if (percent == UNKNOWN_PERCENT) {
        return;
    }
    if (charging && !blink_on) {
        return;
    }

    bool low = percent < 20u;
    uint8_t count = percent > 50u ? 2u : 1u;
    for (uint8_t i = 0; i < count; ++i) {
        if (low) {
            leds[i].r = scale(255);
        } else {
            leds[i].g = scale(255);
        }
    }
}
