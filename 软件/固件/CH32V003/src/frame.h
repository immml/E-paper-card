/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Shared management frame format, identical to the ESP32-S3 implementation. */
#ifndef LOS_FRAME_H
#define LOS_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define LOS_SOF 0xA5u
#define LOS_VERSION 1u
#define LOS_MAX_PAYLOAD 64u
#define LOS_HEADER_SIZE 7u

#define LOS_CMD_GET_POWER 0x01u
#define LOS_CMD_SET_POWER 0x02u
#define LOS_CMD_BUTTON_EVENT 0x10u
#define LOS_CMD_USB_EVENT 0x11u

typedef struct {
    uint8_t command;
    uint8_t sequence;
    uint8_t length;
    uint8_t payload[LOS_MAX_PAYLOAD];
} los_frame_t;

uint16_t los_crc16(const uint8_t *data, size_t length);
/* Returns frame length, or 0 when payload is too large or the buffer is short. */
size_t los_frame_encode(const los_frame_t *frame, uint8_t *out, size_t capacity);
/* Returns 0 on success, non-zero when header, length or CRC is invalid. */
int los_frame_decode(const uint8_t *data, size_t length, los_frame_t *frame);

#endif
