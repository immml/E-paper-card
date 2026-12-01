/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "keys.h"

void keys_init(keys_t *keys, uint32_t now_ms)
{
    keys->raw = 0;
    keys->stable = 0;
    for (uint8_t i = 0; i < KEY_COUNT; ++i) {
        keys->raw_changed_ms[i] = now_ms;
        keys->pressed_ms[i] = now_ms;
    }
}

key_event_type_t keys_classify(uint32_t held_ms)
{
    if (held_ms < KEY_TAP_MAX_MS) {
        return KEY_EV_TAP;
    }
    if (held_ms <= KEY_SHORT_MAX_MS) {
        return KEY_EV_SHORT;
    }
    if (held_ms <= KEY_INVALID_MAX_MS) {
        return KEY_EV_INVALID;
    }
    return KEY_EV_LONG;
}

uint8_t keys_scan(keys_t *keys, uint8_t raw_mask, uint32_t now_ms, key_event_t events[KEY_COUNT])
{
    uint8_t count = 0;

    for (uint8_t i = 0; i < KEY_COUNT; ++i) {
        bool raw_down = (raw_mask & (1u << i)) != 0;
        bool raw_was_down = (keys->raw & (1u << i)) != 0;
        if (raw_down != raw_was_down) {
            keys->raw ^= (uint8_t)(1u << i);
            keys->raw_changed_ms[i] = now_ms;
        }
        if ((now_ms - keys->raw_changed_ms[i]) >= KEY_DEBOUNCE_MS) {
            bool stable_down = (keys->stable & (1u << i)) != 0;
            if (raw_down && !stable_down) {
                keys->stable |= (uint8_t)(1u << i);
                keys->pressed_ms[i] = now_ms;
            } else if (!raw_down && stable_down) {
                keys->stable &= (uint8_t)~(1u << i);
                events[count].index = (key_index_t)i;
                events[count].type = keys_classify(now_ms - keys->pressed_ms[i]);
                ++count;
            }
        }
    }
    return count;
}
