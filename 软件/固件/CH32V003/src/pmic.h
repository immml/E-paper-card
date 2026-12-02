/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_PMIC_H
#define LOS_PMIC_H

#include <stdbool.h>
#include <stdint.h>

#define BATTERY_PERCENT_UNKNOWN 0xFFu

typedef struct {
    uint8_t percent; /* 0..100, or BATTERY_PERCENT_UNKNOWN when not trustworthy */
    bool vbus_good;
    bool charging;
} pmic_status_t;

/* Reads AXP2101 registers 0x00, 0x01, 0xA4 (Datasheet section 6.13.2). */
bool pmic_read_status(pmic_status_t *status);
/* Enables the fuel gauge (REG 0x18 bit 3) so REG 0xA4 becomes meaningful. */
bool pmic_enable_fuel_gauge(void);
/* ESP32 3V3 rail: DCDC1 REG 0x82 set to 3.3V (0x12) and REG 0x80 bit0. */
bool pmic_set_esp_power(bool enable);

#endif
