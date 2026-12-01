/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "pmic.h"
#include "drv/soft_i2c.h"

#define AXP2101_ADDR 0x34u
#define REG_PMU_STATUS1 0x00u
#define REG_PMU_STATUS2 0x01u
#define REG_FUEL_GAUGE_CTRL 0x18u
#define REG_BATTERY_PERCENT 0xA4u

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
