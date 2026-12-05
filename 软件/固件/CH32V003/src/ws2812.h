/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_WS2812_H
#define LOS_WS2812_H

#include <stdbool.h>
#include <stdint.h>
#include "battery_led.h"

#define WS2812_COUNT BATTERY_LED_COUNT

void ws2812_init(void);
/* Sends GRB data to LED4, LED3, LED2 in that wire order. Timing is not yet
 * verified with a logic analyzer. */
void ws2812_show(const rgb_t leds[WS2812_COUNT]);

#endif
