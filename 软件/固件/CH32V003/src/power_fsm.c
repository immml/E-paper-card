/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "power_fsm.h"

void power_fsm_init(power_fsm_t *fsm, bool usb_present)
{
    fsm->state = PWR_OFF;
    fsm->kpower_down = false;
    fsm->pending_rescue = false;
    fsm->usb_present = usb_present;
}

void power_fsm_kpower_pressed(power_fsm_t *fsm)
{
    if (fsm->state == PWR_OFF) {
        fsm->kpower_down = true;
    }
}

power_action_t power_fsm_usb_edge(power_fsm_t *fsm, bool usb_present)
{
    bool inserted = usb_present && !fsm->usb_present;
    fsm->usb_present = usb_present;

    if (!inserted) {
        return ACT_NONE;
    }
    if (fsm->state == PWR_OFF) {
        if (fsm->kpower_down) {
            fsm->pending_rescue = true;
            return ACT_NONE;
        }
        fsm->state = PWR_BOOTING;
        return ACT_ENABLE_ESP;
    }
    if (fsm->state == PWR_SLEEP) {
        fsm->state = PWR_RUN;
        return ACT_WAKE_ESP;
    }
    return ACT_NONE;
}

power_action_t power_fsm_key_released(power_fsm_t *fsm, key_index_t key, key_event_type_t type)
{
    if (key != KEY_INDEX_KPOWER) {
        return ACT_NONE;
    }
    if (fsm->state == PWR_OFF) {
        fsm->kpower_down = false;
        if (fsm->pending_rescue) {
            fsm->pending_rescue = false;
            if (fsm->usb_present) {
                fsm->state = PWR_RESCUE;
                return ACT_ROM_RESCUE;
            }
            return ACT_NONE;
        }
        if (type == KEY_EV_LONG) {
            fsm->state = PWR_BOOTING;
            return ACT_ENABLE_ESP;
        }
        if (type == KEY_EV_TAP) {
            return ACT_SHOW_BATTERY;
        }
        return ACT_NONE;
    }

    if (fsm->state == PWR_RUN) {
        if (type == KEY_EV_TAP) {
            return ACT_SHOW_HOME;
        }
        if (type == KEY_EV_SHORT) {
            fsm->state = PWR_SLEEP;
            return ACT_ENTER_SLEEP;
        }
        if (type == KEY_EV_LONG) {
            fsm->state = PWR_OFF;
            return ACT_DISABLE_ESP;
        }
        return ACT_NONE;
    }

    if (fsm->state == PWR_SLEEP && type == KEY_EV_LONG) {
        fsm->state = PWR_RUN;
        return ACT_WAKE_ESP;
    }
    return ACT_NONE;
}

power_action_t power_fsm_esp_reported(power_fsm_t *fsm, power_state_t reported)
{
    if (fsm->state == PWR_BOOTING && reported == PWR_RUN) {
        fsm->state = PWR_RUN;
    }
    return ACT_NONE;
}
