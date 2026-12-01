/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_WS2812_H
#define LOS_WS2812_H

#include <stdbool.h>
#include <stdint.h>

#define WS2812_COUNT 3u

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} rgb_t;

void ws2812_init(void);
/* Sends GRB data to LED4, LED3, LED2 in that wire order. Timing is not yet
 * verified with a logic analyzer. */
void ws2812_show(const rgb_t leds[WS2812_COUNT]);

/* LED battery display decided for lighting OS. percent == 0xFF means unknown,
 * in which case no LED is lit (no invented percentage is shown). */
void ws2812_battery_pattern(uint8_t percent, bool charging, bool blink_on,
                            rgb_t leds[WS2812_COUNT]);

#endif
