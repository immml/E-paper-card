/* SPDX-License-Identifier: AGPL-3.0-or-later */
#include "control_service.h"
#include "board.h"
#include "i2c_slave.h"

#define FRAME_BUFFER_SIZE (LOS_HEADER_SIZE + LOS_MAX_PAYLOAD + 2u)
#define CMD_STATUS_OK 0u
#define CMD_STATUS_BAD_REQUEST 1u
#define CMD_STATUS_UNAUTHORIZED 3u

typedef enum {
    REQUEST_NEW,
    REQUEST_REPLAY,
    REQUEST_CONFLICT
} request_kind_t;

static power_fsm_t *g_fsm;
static pmic_status_t *g_pmic;
static uint8_t g_last_sequence;
static uint8_t g_last_command;
static uint8_t g_last_length;
static uint16_t g_last_payload_crc;
static bool g_sequence_valid;
static uint8_t g_cached_response[FRAME_BUFFER_SIZE];
static uint8_t g_cached_response_length;

static void set_response(const los_frame_t *request, uint8_t status,
                         const uint8_t *payload, uint8_t payload_length)
{
    los_frame_t response = {0};
    response.command = request->command;
    response.sequence = request->sequence;
    response.length = (uint8_t)(payload_length + 1u);
    response.payload[0] = status;
    for (uint8_t i = 0; i < payload_length; ++i) {
        response.payload[i + 1u] = payload[i];
    }
    uint8_t encoded[FRAME_BUFFER_SIZE];
    size_t length = los_frame_encode(&response, encoded, sizeof(encoded));
    if (length != 0) {
        g_cached_response_length = (uint8_t)length;
        for (uint8_t i = 0; i < g_cached_response_length; ++i) {
            g_cached_response[i] = encoded[i];
        }
        i2c_slave_set_response(g_cached_response, g_cached_response_length);
    }
}

static request_kind_t classify_request(const los_frame_t *request)
{
    uint16_t payload_crc = los_crc16(request->payload, request->length);
    if (g_sequence_valid && request->sequence == g_last_sequence) {
        if (request->command == g_last_command &&
            request->length == g_last_length &&
            payload_crc == g_last_payload_crc) {
            if (g_cached_response_length != 0) {
                i2c_slave_set_response(g_cached_response, g_cached_response_length);
            }
            return REQUEST_REPLAY;
        }
        /* Same sequence, different content: never silently re-execute or replay. */
        return REQUEST_CONFLICT;
    }
    g_last_sequence = request->sequence;
    g_last_command = request->command;
    g_last_length = request->length;
    g_last_payload_crc = payload_crc;
    g_sequence_valid = true;
    return REQUEST_NEW;
}

void control_service_init(power_fsm_t *fsm, pmic_status_t *pmic)
{
    g_fsm = fsm;
    g_pmic = pmic;
    g_sequence_valid = false;
    g_cached_response_length = 0;
}

void control_service_on_key(key_index_t key, key_event_type_t type)
{
    if (key == KEY_INDEX_KPOWER && type == KEY_EV_TAP && g_fsm->state == PWR_OFF) {
        return;
    }
    /* Event frames are not yet sent asynchronously; state queries remain authoritative. */
}

void control_service_on_usb(bool present)
{
    (void)present;
    /* USB state is returned by GET_POWER; unsolicited notifications are deferred. */
}

void control_service_poll(void)
{
    uint8_t raw[FRAME_BUFFER_SIZE];
    uint8_t length = 0;
    if (!i2c_slave_take_request(raw, sizeof(raw), &length)) {
        return;
    }

    los_frame_t request = {0};
    if (los_frame_decode(raw, length, &request) != 0) {
        return;
    }

    request_kind_t kind = classify_request(&request);
    if (kind == REQUEST_REPLAY) {
        return;
    }
    if (kind == REQUEST_CONFLICT) {
        set_response(&request, CMD_STATUS_BAD_REQUEST, NULL, 0);
        return;
    }

    uint8_t response[8] = {0};
    uint8_t response_length = 0;
    uint8_t status = CMD_STATUS_OK;

    switch (request.command) {
    case LOS_CMD_GET_POWER:
        if (request.length != 0) {
            status = CMD_STATUS_BAD_REQUEST;
            break;
        }
        response[0] = (uint8_t)g_fsm->state;
        response[1] = g_pmic->percent;
        response[2] = (uint8_t)g_pmic->vbus_good;
        response[3] = (uint8_t)g_pmic->charging;
        response_length = 4;
        break;

    case LOS_CMD_SET_POWER:
        /* Power transitions require a physical Kpower gesture; remote writes are denied. */
        status = CMD_STATUS_UNAUTHORIZED;
        break;

    case LOS_CMD_BUTTON_EVENT:
        /* Key events originate locally and are not accepted from a bus client. */
        status = CMD_STATUS_UNAUTHORIZED;
        break;

    case LOS_CMD_USB_EVENT:
        /* USB detection is sourced from AXP2101 and cannot be remotely asserted. */
        status = CMD_STATUS_UNAUTHORIZED;
        break;

    default:
        status = CMD_STATUS_BAD_REQUEST;
        break;
    }

    set_response(&request, status, response, response_length);
}
