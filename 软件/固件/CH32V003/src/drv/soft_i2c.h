/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_SOFT_I2C_H
#define LOS_SOFT_I2C_H

#include <stdbool.h>
#include <stdint.h>

void soft_i2c_init(void);
bool soft_i2c_write_reg(uint8_t address7, uint8_t reg, uint8_t value);
bool soft_i2c_read_regs(uint8_t address7, uint8_t reg, uint8_t *data, uint8_t length);

#endif
