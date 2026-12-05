/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Pure battery-to-LED mapping. Kept free of ch32fun so it can be unit-tested
 * on the host. */
#ifndef LOS_BATTERY_LED_H
#define LOS_BATTERY_LED_H

#include <stdbool.h>
#include <stdint.h>

#define BATTERY_LED_COUNT 3u

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb_t;

/* percent == 0xFF means unknown, in which case no LED is lit.
 * Charging only blinks; on the "off" phase no LED is lit. */
void battery_led_pattern(uint8_t percent, bool charging, bool blink_on,
                         rgb_t leds[BATTERY_LED_COUNT]);

#endif
