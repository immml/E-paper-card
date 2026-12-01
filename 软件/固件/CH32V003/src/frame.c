/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "frame.h"

uint16_t los_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) ? (uint16_t)((crc >> 1) ^ 0xA001u) : (uint16_t)(crc >> 1);
        }
    }
    return crc;
}

size_t los_frame_encode(const los_frame_t *frame, uint8_t *out, size_t capacity)
{
    if (frame->length > LOS_MAX_PAYLOAD) {
        return 0;
    }
    size_t total = LOS_HEADER_SIZE + frame->length + 2u;
    if (capacity < total) {
        return 0;
    }
    out[0] = LOS_SOF;
    out[1] = LOS_VERSION;
    out[2] = frame->command;
    out[3] = frame->sequence;
    out[4] = (uint8_t)(frame->length & 0xFFu);
    out[5] = (uint8_t)(frame->length >> 8);
    out[6] = 0;
    for (uint8_t i = 0; i < frame->length; ++i) {
        out[LOS_HEADER_SIZE + i] = frame->payload[i];
    }
    uint16_t crc = los_crc16(&out[1], LOS_HEADER_SIZE - 1u + frame->length);
    out[total - 2u] = (uint8_t)(crc & 0xFFu);
    out[total - 1u] = (uint8_t)(crc >> 8);
    return total;
}

int los_frame_decode(const uint8_t *data, size_t length, los_frame_t *frame)
{
    if (length < LOS_HEADER_SIZE + 2u || data[0] != LOS_SOF || data[1] != LOS_VERSION) {
        return 1;
    }
    uint16_t payload_length = (uint16_t)(data[4] | ((uint16_t)data[5] << 8));
    if (payload_length > LOS_MAX_PAYLOAD || length != LOS_HEADER_SIZE + payload_length + 2u) {
        return 2;
    }
    uint16_t expected = (uint16_t)(data[length - 2u] | ((uint16_t)data[length - 1u] << 8));
    if (los_crc16(&data[1], LOS_HEADER_SIZE - 1u + payload_length) != expected) {
        return 3;
    }
    frame->command = data[2];
    frame->sequence = data[3];
    frame->length = (uint8_t)payload_length;
    for (uint8_t i = 0; i < frame->length; ++i) {
        frame->payload[i] = data[LOS_HEADER_SIZE + i];
    }
    return 0;
}
