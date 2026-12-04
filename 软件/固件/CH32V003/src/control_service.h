/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_CONTROL_SERVICE_H
#define LOS_CONTROL_SERVICE_H

#include <stdbool.h>
#include <stdint.h>
#include "frame.h"
#include "pmic.h"
#include "power_fsm.h"

void control_service_init(power_fsm_t *fsm, pmic_status_t *pmic);
void control_service_poll(void);
void control_service_on_key(key_index_t key, key_event_type_t type);
void control_service_on_usb(bool present);

#endif
