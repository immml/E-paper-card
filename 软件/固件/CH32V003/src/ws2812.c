/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "ch32fun.h"
#include "board.h"
#include "ws2812.h"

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
