/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_POWER_FSM_H
#define LOS_POWER_FSM_H

#include <stdbool.h>
#include <stdint.h>
#include "keys.h"

typedef enum {
    PWR_OFF = 0,
    PWR_BOOTING,
    PWR_RUN,
    PWR_SLEEP,
    PWR_RESCUE,
} power_state_t;

typedef enum {
    ACT_NONE = 0,
    ACT_ENABLE_ESP,
    ACT_DISABLE_ESP,
    ACT_ROM_RESCUE,
    ACT_SHOW_BATTERY,
    ACT_ENTER_SLEEP,
    ACT_WAKE_ESP,
    ACT_SHOW_HOME,
} power_action_t;

typedef struct {
    power_state_t state;
    bool kpower_down;
    bool pending_rescue;
    bool usb_present;
} power_fsm_t;

void power_fsm_init(power_fsm_t *fsm, bool usb_present);
void power_fsm_kpower_pressed(power_fsm_t *fsm);
/* Call only when the polled USB state changed. */
power_action_t power_fsm_usb_edge(power_fsm_t *fsm, bool usb_present);
power_action_t power_fsm_key_released(power_fsm_t *fsm, key_index_t key, key_event_type_t type);
/* USB wake policy while sleeping: any insertion edge requests a wake. */
power_action_t power_fsm_esp_reported(power_fsm_t *fsm, power_state_t reported);

#endif
