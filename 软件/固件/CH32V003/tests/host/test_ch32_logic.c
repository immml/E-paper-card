/* SPDX-License-Identifier: AGPL-3.0-or-later
 * Host-side unit tests. They compile the real C sources (frame, keys,
 * power_fsm, battery_led, pmic, control_service) with mock I2C backends.
 * They do not exercise the MCU, its peripherals, or real timing. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "battery_led.h"
#include "control_service.h"
#include "frame.h"
#include "i2c_slave.h"
#include "keys.h"
#include "pmic.h"
#include "power_fsm.h"
#include "drv/soft_i2c.h"

static int g_failures;
static int g_checks;

#define CHECK(cond)                                                            \
    do {                                                                       \
        ++g_checks;                                                            \
        if (!(cond)) {                                                         \
            ++g_failures;                                                      \
            printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);              \
        }                                                                      \
    } while (0)

/* ---- mock soft I2C ------------------------------------------------------ */
static uint8_t g_regs[256];
static bool g_read_ok = true;
static bool g_write_ok = true;
static unsigned g_reads;
static unsigned g_writes;

bool soft_i2c_read_regs(uint8_t address7, uint8_t reg, uint8_t *data, uint8_t length)
{
    (void)address7;
    ++g_reads;
    if (!g_read_ok) {
        return false;
    }
    for (uint8_t i = 0; i < length; ++i) {
        data[i] = g_regs[(uint8_t)(reg + i)];
    }
    return true;
}

bool soft_i2c_write_reg(uint8_t address7, uint8_t reg, uint8_t value)
{
    (void)address7;
    ++g_writes;
    if (!g_write_ok) {
        return false;
    }
    g_regs[reg] = value;
    return true;
}

/* ---- mock I2C slave for control_service -------------------------------- */
static uint8_t g_request[80];
static uint8_t g_request_length;
static bool g_request_ready;
static uint8_t g_response[80];
static uint8_t g_response_length;
static unsigned g_responses;

bool i2c_slave_take_request(uint8_t *request, uint8_t capacity, uint8_t *length)
{
    if (!g_request_ready) {
        return false;
    }
    uint8_t count = g_request_length < capacity ? g_request_length : capacity;
    memcpy(request, g_request, count);
    *length = count;
    g_request_ready = false;
    return true;
}

void i2c_slave_set_response(const uint8_t *response, uint8_t length)
{
    memcpy(g_response, response, length);
    g_response_length = length;
    ++g_responses;
}

/* ---- helpers ------------------------------------------------------------ */
static void queue_frame(uint8_t command, uint8_t sequence, const uint8_t *payload,
                        uint8_t length)
{
    los_frame_t frame = {0};
    frame.command = command;
    frame.sequence = sequence;
    frame.length = length;
    if (length != 0) {
        memcpy(frame.payload, payload, length);
    }
    g_request_length = (uint8_t)los_frame_encode(&frame, g_request, sizeof(g_request));
    g_request_ready = true;
}

static uint8_t response_status(void)
{
    los_frame_t frame = {0};
    if (los_frame_decode(g_response, g_response_length, &frame) != 0) {
        return 0xFF;
    }
    return frame.payload[0];
}

static void reset_control(void)
{
    g_request_ready = false;
    g_response_length = 0;
    g_responses = 0;
}

/* ---- frame -------------------------------------------------------------- */
static void test_frame(void)
{
    CHECK(los_crc16((const uint8_t *)"123456789", 9) == 0x4B37);

    los_frame_t in = {0}, out = {0};
    in.command = 0x10;
    in.sequence = 0x22;
    in.length = 64;
    for (uint8_t i = 0; i < 64; ++i) {
        in.payload[i] = (uint8_t)(i * 7 + 3);
    }
    uint8_t buffer[80];
    size_t size = los_frame_encode(&in, buffer, sizeof(buffer));
    CHECK(size == 73);
    CHECK(los_frame_decode(buffer, size, &out) == 0);
    CHECK(out.command == in.command && out.sequence == in.sequence && out.length == 64);
    CHECK(memcmp(out.payload, in.payload, 64) == 0);

    in.length = 65;
    CHECK(los_frame_encode(&in, buffer, sizeof(buffer)) == 0);

    in.length = 3;
    size = los_frame_encode(&in, buffer, sizeof(buffer));
    CHECK(size == 12);
    CHECK(los_frame_encode(&in, buffer, 11) == 0);

    uint8_t broken[80];
    memcpy(broken, buffer, size);
    broken[0] ^= 1;
    CHECK(los_frame_decode(broken, size, &out) == 1);
    memcpy(broken, buffer, size);
    broken[4] = 5;
    CHECK(los_frame_decode(broken, size, &out) == 2);
    memcpy(broken, buffer, size);
    broken[size - 1] ^= 1;
    CHECK(los_frame_decode(broken, size, &out) == 3);
}

/* ---- keys --------------------------------------------------------------- */
static void test_keys(void)
{
    keys_t keys;
    key_event_t events[KEY_COUNT];
    const uint8_t k1 = 1u << KEY_INDEX_K1;

    keys_init(&keys, 1000);
    CHECK(keys_scan(&keys, k1, 1010, events) == 0);
    CHECK(keys.stable == 0);
    CHECK(keys_scan(&keys, k1, 1020, events) == 0);
    CHECK(keys.stable == 0);
    CHECK(keys_scan(&keys, k1, 1030, events) == 0);
    CHECK((keys.stable & k1) != 0);
    CHECK(keys_scan(&keys, 0, 1040, events) == 0);
    CHECK((keys.stable & k1) != 0);
    CHECK(keys_scan(&keys, 0, 1060, events) == 1);
    CHECK(events[0].index == KEY_INDEX_K1 && events[0].type == KEY_EV_TAP);

    keys_init(&keys, 0);
    keys_scan(&keys, k1, 0, events);
    keys_scan(&keys, k1, 20, events);
    CHECK(keys_scan(&keys, 0, 300, events) == 0);
    CHECK(keys_scan(&keys, 0, 320, events) == 1);
    CHECK(events[0].type == KEY_EV_SHORT);

    keys_init(&keys, 0);
    keys_scan(&keys, k1, 0, events);
    keys_scan(&keys, k1, 20, events);
    keys_scan(&keys, 0, 2002, events);
    CHECK(keys_scan(&keys, 0, 2022, events) == 1);
    CHECK(events[0].type == KEY_EV_LONG);

    keys_init(&keys, 0);
    keys_scan(&keys, k1, 0, events);
    keys_scan(&keys, k1, 20, events);
    keys_scan(&keys, 0, 1600 - 19, events);
    CHECK(keys_scan(&keys, 0, 1600, events) == 0);
    CHECK(keys_scan(&keys, 0, 1620, events) == 1);
    CHECK(events[0].type == KEY_EV_INVALID);

    /* Unsigned wrap: 0xFFFFFFF0 -> 0x00000004 is 20 ms. */
    keys_init(&keys, 0xFFFFFFF0u);
    CHECK(keys_scan(&keys, k1, 0xFFFFFFF0u, events) == 0);
    CHECK(keys_scan(&keys, k1, 0x00000004u, events) == 0);
    CHECK((keys.stable & k1) != 0);

    /* Two simultaneous releases are reported in index order. */
    keys_init(&keys, 0);
    uint8_t two = (uint8_t)((1u << KEY_INDEX_K1) | (1u << KEY_INDEX_K3));
    keys_scan(&keys, two, 0, events);
    CHECK(keys_scan(&keys, two, 20, events) == 0);
    CHECK(keys_scan(&keys, 0, 40, events) == 0);
    CHECK(keys_scan(&keys, 0, 60, events) == 2);
    CHECK(events[0].index == KEY_INDEX_K1 && events[1].index == KEY_INDEX_K3);
}

/* ---- power FSM ---------------------------------------------------------- */
static void test_power_fsm(void)
{
    power_fsm_t fsm;

    power_fsm_init(&fsm, false);
    power_fsm_kpower_pressed(&fsm);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_LONG) == ACT_ENABLE_ESP);
    CHECK(fsm.state == PWR_BOOTING);

    power_fsm_init(&fsm, false);
    CHECK(power_fsm_usb_edge(&fsm, true) == ACT_ENABLE_ESP);
    CHECK(fsm.state == PWR_BOOTING);
    CHECK(power_fsm_usb_edge(&fsm, true) == ACT_NONE);
    CHECK(power_fsm_usb_edge(&fsm, false) == ACT_NONE);

    power_fsm_init(&fsm, false);
    power_fsm_kpower_pressed(&fsm);
    CHECK(power_fsm_usb_edge(&fsm, true) == ACT_NONE);
    CHECK(fsm.pending_rescue);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_LONG) == ACT_ROM_RESCUE);
    CHECK(fsm.state == PWR_RESCUE);

    power_fsm_init(&fsm, false);
    power_fsm_kpower_pressed(&fsm);
    power_fsm_usb_edge(&fsm, true);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_LONG) == ACT_ROM_RESCUE);

    /* USB present before the key is pressed is not a rescue gesture. */
    power_fsm_init(&fsm, true);
    fsm.state = PWR_RUN;
    power_fsm_kpower_pressed(&fsm);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_LONG) == ACT_DISABLE_ESP);
    CHECK(fsm.state == PWR_OFF);

    power_fsm_init(&fsm, true);
    fsm.state = PWR_RUN;
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_TAP) == ACT_SHOW_HOME);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_SHORT) == ACT_ENTER_SLEEP);
    CHECK(fsm.state == PWR_SLEEP);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_LONG) == ACT_WAKE_ESP);
    CHECK(fsm.state == PWR_RUN);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_K1, KEY_EV_LONG) == ACT_NONE);

    fsm.state = PWR_SLEEP;
    fsm.usb_present = false;
    CHECK(power_fsm_usb_edge(&fsm, true) == ACT_WAKE_ESP);
    CHECK(fsm.state == PWR_RUN);

    power_fsm_init(&fsm, false);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_SHORT) == ACT_NONE);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_INVALID) == ACT_NONE);
    CHECK(power_fsm_key_released(&fsm, KEY_INDEX_KPOWER, KEY_EV_TAP) == ACT_SHOW_BATTERY);

    power_fsm_init(&fsm, false);
    fsm.state = PWR_BOOTING;
    power_fsm_esp_reported(&fsm, PWR_RUN);
    CHECK(fsm.state == PWR_RUN);
}

/* ---- battery LED -------------------------------------------------------- */
static void test_battery_led(void)
{
    rgb_t leds[BATTERY_LED_COUNT];

    battery_led_pattern(0xFF, false, true, leds);
    for (int i = 0; i < 3; ++i) CHECK(leds[i].r == 0 && leds[i].g == 0 && leds[i].b == 0);

    battery_led_pattern(80, true, false, leds);
    for (int i = 0; i < 3; ++i) CHECK(leds[i].r == 0 && leds[i].g == 0 && leds[i].b == 0);

    battery_led_pattern(80, true, true, leds);
    CHECK(leds[0].g == 25 && leds[1].g == 25 && leds[2].g == 0);

    battery_led_pattern(19, false, true, leds);
    CHECK(leds[0].r == 25 && leds[1].r == 0 && leds[0].g == 0);
    battery_led_pattern(20, false, true, leds);
    CHECK(leds[0].g == 25 && leds[1].g == 0);
    battery_led_pattern(50, false, true, leds);
    CHECK(leds[0].g == 25 && leds[1].g == 0);
    battery_led_pattern(51, false, true, leds);
    CHECK(leds[0].g == 25 && leds[1].g == 25 && leds[2].g == 0);
    battery_led_pattern(100, false, true, leds);
    CHECK(leds[0].g == 25 && leds[1].g == 25 && leds[2].g == 0);
    battery_led_pattern(0, false, true, leds);
    CHECK(leds[0].r == 25 && leds[1].r == 0);
}

/* ---- PMIC --------------------------------------------------------------- */
static void reset_pmic(void)
{
    memset(g_regs, 0, sizeof(g_regs));
    g_read_ok = true;
    g_write_ok = true;
    g_reads = 0;
    g_writes = 0;
}

static void test_pmic(void)
{
    pmic_status_t status;

    reset_pmic();
    g_regs[0x00] = 0x20;
    g_regs[0x01] = 0x20;
    g_regs[0xA4] = 87;
    CHECK(pmic_read_status(&status));
    CHECK(status.vbus_good && status.charging && status.percent == 87);

    reset_pmic();
    g_regs[0x00] = 0x00;
    g_regs[0x01] = 0x40;
    g_regs[0xA4] = 101;
    CHECK(pmic_read_status(&status));
    CHECK(!status.vbus_good && !status.charging);
    CHECK(status.percent == BATTERY_PERCENT_UNKNOWN);

    reset_pmic();
    g_read_ok = false;
    CHECK(!pmic_read_status(&status));

    reset_pmic();
    g_regs[0x18] = 0x08;
    CHECK(pmic_enable_fuel_gauge());
    CHECK(g_writes == 0);

    reset_pmic();
    CHECK(pmic_enable_fuel_gauge());
    CHECK(g_writes == 1 && g_regs[0x18] == 0x08);

    reset_pmic();
    g_read_ok = false;
    CHECK(!pmic_enable_fuel_gauge());

    reset_pmic();
    g_regs[0x82] = 0x05;
    CHECK(pmic_set_esp_power(true));
    CHECK(g_regs[0x82] == 0x12 && (g_regs[0x80] & 1u) == 1u);
    CHECK(g_writes == 2);

    reset_pmic();
    g_regs[0x82] = 0x12;
    g_regs[0x80] = 0x01;
    CHECK(pmic_set_esp_power(true));
    CHECK(g_writes == 0);

    reset_pmic();
    g_regs[0x82] = 0x12;
    g_regs[0x80] = 0x01;
    CHECK(pmic_set_esp_power(false));
    CHECK((g_regs[0x80] & 1u) == 0);

    reset_pmic();
    g_write_ok = false;
    CHECK(!pmic_set_esp_power(true));
}

/* ---- control service ---------------------------------------------------- */
static void test_control_service(void)
{
    power_fsm_t fsm;
    pmic_status_t pmic = {42, true, false};
    power_fsm_init(&fsm, false);
    fsm.state = PWR_RUN;
    control_service_init(&fsm, &pmic);
    reset_control();

    queue_frame(LOS_CMD_GET_POWER, 1, NULL, 0);
    control_service_poll();
    CHECK(g_responses == 1);
    CHECK(response_status() == 0);
    CHECK(g_response_length == 14);

    /* Identical retry replays the cached response. */
    queue_frame(LOS_CMD_GET_POWER, 1, NULL, 0);
    control_service_poll();
    CHECK(g_responses == 2);
    CHECK(response_status() == 0);

    /* Same sequence with a different body must be rejected. */
    queue_frame(LOS_CMD_SET_POWER, 1, (const uint8_t *)"\x02", 1);
    control_service_poll();
    CHECK(g_responses == 3);
    CHECK(response_status() == 1);

    /* New sequence with a side-effecting command is unauthorized. */
    queue_frame(LOS_CMD_SET_POWER, 2, (const uint8_t *)"\x02", 1);
    control_service_poll();
    CHECK(response_status() == 3);
    queue_frame(LOS_CMD_BUTTON_EVENT, 3, (const uint8_t *)"\x04", 1);
    control_service_poll();
    CHECK(response_status() == 3);
    queue_frame(LOS_CMD_USB_EVENT, 4, (const uint8_t *)"\x01", 1);
    control_service_poll();
    CHECK(response_status() == 3);

    /* Malformed read and unknown command. */
    queue_frame(LOS_CMD_GET_POWER, 5, (const uint8_t *)"\x01", 1);
    control_service_poll();
    CHECK(response_status() == 1);
    queue_frame(0x77, 6, NULL, 0);
    control_service_poll();
    CHECK(response_status() == 1);
}

int main(void)
{
    test_frame();
    test_keys();
    test_power_fsm();
    test_battery_led();
    test_pmic();
    test_control_service();

    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
