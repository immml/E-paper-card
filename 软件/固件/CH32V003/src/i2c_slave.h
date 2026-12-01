/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_I2C_SLAVE_H
#define LOS_I2C_SLAVE_H

#include <stdbool.h>
#include <stdint.h>

#define LOS_SLAVE_ADDRESS 0x2Au

void i2c_slave_init(void);
/* Called from the main loop. Returns true and fills request when a complete
 * frame has been received; the response is sent on the next master read. */
bool i2c_slave_take_request(uint8_t *request, uint8_t capacity, uint8_t *length);
void i2c_slave_set_response(const uint8_t *response, uint8_t length);

#endif
