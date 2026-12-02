/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "pmic.h"
#include "drv/soft_i2c.h"

#define AXP2101_ADDR 0x34u
#define REG_PMU_STATUS1 0x00u
#define REG_PMU_STATUS2 0x01u
#define REG_FUEL_GAUGE_CTRL 0x18u
#define REG_BATTERY_PERCENT 0xA4u
#define REG_DCDC_ONOFF 0x80u
#define REG_DCDC1_VOLTAGE 0x82u
#define DCDC1_3300MV 0x12u /* 1.5V + 0.1V * 18 */

bool pmic_enable_fuel_gauge(void)
{
    uint8_t control;
    if (!soft_i2c_read_regs(AXP2101_ADDR, REG_FUEL_GAUGE_CTRL, &control, 1)) {
        return false;
    }
    if (control & 0x08u) {
        return true;
    }
    return soft_i2c_write_reg(AXP2101_ADDR, REG_FUEL_GAUGE_CTRL, (uint8_t)(control | 0x08u));
}

bool pmic_set_esp_power(bool enable)
{
    uint8_t voltage;
    if (!soft_i2c_read_regs(AXP2101_ADDR, REG_DCDC1_VOLTAGE, &voltage, 1)) {
        return false;
    }
    uint8_t target = (uint8_t)((voltage & 0xE0u) | DCDC1_3300MV);
    if (target != voltage &&
        !soft_i2c_write_reg(AXP2101_ADDR, REG_DCDC1_VOLTAGE, target)) {
        return false;
    }

    uint8_t control;
    if (!soft_i2c_read_regs(AXP2101_ADDR, REG_DCDC_ONOFF, &control, 1)) {
        return false;
    }
    uint8_t updated = enable ? (uint8_t)(control | 0x01u) : (uint8_t)(control & ~0x01u);
    if (updated == control) {
        return true;
    }
    return soft_i2c_write_reg(AXP2101_ADDR, REG_DCDC_ONOFF, updated);
}

bool pmic_read_status(pmic_status_t *status)
{
    uint8_t regs[2];
    if (!soft_i2c_read_regs(AXP2101_ADDR, REG_PMU_STATUS1, regs, 2)) {
        return false;
    }
    status->vbus_good = (regs[0] & 0x20u) != 0;
    status->charging = ((regs[1] >> 5) & 0x03u) == 0x01u;

    uint8_t percent;
    if (!soft_i2c_read_regs(AXP2101_ADDR, REG_BATTERY_PERCENT, &percent, 1) || percent > 100u) {
        status->percent = BATTERY_PERCENT_UNKNOWN;
    } else {
        status->percent = percent;
    }
    return true;
}
