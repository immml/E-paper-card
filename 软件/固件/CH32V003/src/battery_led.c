/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "battery_led.h"

#define LED_BRIGHTNESS 25u /* about 10 percent */
#define UNKNOWN_PERCENT 0xFFu

static uint8_t scale(uint8_t value)
{
    return (uint8_t)(((uint16_t)value * LED_BRIGHTNESS) / 255u);
}

void battery_led_pattern(uint8_t percent, bool charging, bool blink_on,
                         rgb_t leds[BATTERY_LED_COUNT])
{
    for (uint8_t i = 0; i < BATTERY_LED_COUNT; ++i) {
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
