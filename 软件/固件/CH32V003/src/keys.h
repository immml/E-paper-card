/* SPDX-License-Identifier: AGPL-3.0-or-later */
#ifndef LOS_KEYS_H
#define LOS_KEYS_H

#include <stdbool.h>
#include <stdint.h>

#define KEY_COUNT 5
#define KEY_DEBOUNCE_MS 20u
#define KEY_TAP_MAX_MS 200u
#define KEY_SHORT_MAX_MS 1500u
#define KEY_INVALID_MAX_MS 2000u

typedef enum {
    KEY_EV_NONE = 0,
    KEY_EV_TAP,
    KEY_EV_SHORT,
    KEY_EV_LONG,
    KEY_EV_INVALID,
} key_event_type_t;

typedef enum {
    KEY_INDEX_K1 = 0,
    KEY_INDEX_K2,
    KEY_INDEX_K3,
    KEY_INDEX_K4,
    KEY_INDEX_KPOWER,
} key_index_t;

typedef struct {
    uint8_t raw;
    uint8_t stable;
    uint32_t raw_changed_ms[KEY_COUNT];
    uint32_t pressed_ms[KEY_COUNT];
} keys_t;

typedef struct {
    key_index_t index;
    key_event_type_t type;
} key_event_t;

void keys_init(keys_t *keys, uint32_t now_ms);
key_event_type_t keys_classify(uint32_t held_ms);
/* Returns the number of release events written to events[KEY_COUNT]. */
uint8_t keys_scan(keys_t *keys, uint8_t raw_mask, uint32_t now_ms, key_event_t events[KEY_COUNT]);

#endif
