/* SPDX-License-Identifier: AGPL-3.0-or-later
 * CH32V003 management firmware baseline. All electrical behaviour is
 * unverified; see README.md. */
#include "ch32fun.h"
#include "board.h"
#include "drv/soft_i2c.h"
#include "frame.h"
#include "i2c_slave.h"
#include "keys.h"
#include "pmic.h"
#include "power_fsm.h"
#include "ws2812.h"

#define TICK_MS 5u
#define PMIC_PERIOD_MS 100u
#define BATTERY_DISPLAY_MS 3000u
#define BLINK_PERIOD_MS 500u

static keys_t g_keys;
static power_fsm_t g_fsm;
static pmic_status_t g_pmic;
static uint8_t g_last_stable;
static bool g_battery_display;
static uint32_t g_battery_until_ms;
static uint32_t g_blink_ms;

static void esp_run(void)
{
    funDigitalWrite(PIN_ESP_BOOT, FUN_LOW);
    /* DCDC1 supplies the ESP32 3V3 rail; EN alone cannot power it. */
    pmic_set_esp_power(true);
    Delay_Ms(10);
    funDigitalWrite(PIN_ESP_EN, FUN_LOW);
}

static void esp_off(void)
{
    funDigitalWrite(PIN_ESP_EN, FUN_HIGH);
    pmic_set_esp_power(false);
}

static void esp_rom_rescue(void)
{
    funDigitalWrite(PIN_ESP_EN, FUN_HIGH);
    funDigitalWrite(PIN_ESP_BOOT, FUN_HIGH);
    pmic_set_esp_power(true);
    Delay_Ms(100);
    funDigitalWrite(PIN_ESP_EN, FUN_LOW);
}

static void handle_requests(void)
{
    uint8_t raw[LOS_HEADER_SIZE + LOS_MAX_PAYLOAD + 2u];
    uint8_t raw_length;
    if (!i2c_slave_take_request(raw, sizeof(raw), &raw_length)) {
        return;
    }
    los_frame_t request;
    if (los_frame_decode(raw, raw_length, &request) != 0) {
        return;
    }

    los_frame_t response = {0};
    response.command = request.command;
    response.sequence = request.sequence;
    if (request.command == LOS_CMD_GET_POWER) {
        response.length = 3;
        response.payload[0] = (uint8_t)g_fsm.state;
        response.payload[1] = g_pmic.percent;
        response.payload[2] = g_pmic.vbus_good ? 1u : 0u;
    }
    uint8_t encoded[LOS_HEADER_SIZE + LOS_MAX_PAYLOAD + 2u];
    size_t size = los_frame_encode(&response, encoded, sizeof(encoded));
    if (size > 0) {
        i2c_slave_set_response(encoded, (uint8_t)size);
    }
}

static uint8_t read_keys(void)
{
    uint8_t mask = 0;
    if (funDigitalRead(PIN_KEY1)) mask |= 1u << KEY_INDEX_K1;
    if (funDigitalRead(PIN_KEY2)) mask |= 1u << KEY_INDEX_K2;
    if (funDigitalRead(PIN_KEY3)) mask |= 1u << KEY_INDEX_K3;
    if (funDigitalRead(PIN_KEY4)) mask |= 1u << KEY_INDEX_K4;
    if (!funDigitalRead(PIN_KPOWER)) mask |= 1u << KEY_INDEX_KPOWER;
    return mask;
}

static void show_battery(uint32_t now_ms)
{
    if (pmic_read_status(&g_pmic)) {
        g_battery_display = true;
        g_battery_until_ms = now_ms + BATTERY_DISPLAY_MS;
        g_blink_ms = now_ms;
    }
}

static void execute(power_action_t action, uint32_t now_ms)
{
    switch (action) {
    case ACT_ENABLE_ESP:
        esp_run();
        break;
    case ACT_DISABLE_ESP:
        esp_off();
        break;
    case ACT_ROM_RESCUE:
        esp_rom_rescue();
        break;
    case ACT_SHOW_BATTERY:
        show_battery(now_ms);
        break;
    case ACT_ENTER_SLEEP:
    case ACT_WAKE_ESP:
    case ACT_SHOW_HOME:
        /* Requires the ESP32-S3 management link, which is not implemented. */
        break;
    case ACT_NONE:
    default:
        break;
    }
}

int main(void)
{
    SystemInit();
    funGpioInitAll();

    funPinMode(PIN_KEY1, GPIO_CNF_IN_PUPD);
    funPinMode(PIN_KEY2, GPIO_CNF_IN_PUPD);
    funPinMode(PIN_KEY3, GPIO_CNF_IN_PUPD);
    funPinMode(PIN_KEY4, GPIO_CNF_IN_PUPD);
    funPinMode(PIN_KPOWER, GPIO_CNF_IN_PUPD);
    funDigitalWrite(PIN_KEY1, FUN_LOW);
    funDigitalWrite(PIN_KEY2, FUN_LOW);
    funDigitalWrite(PIN_KEY3, FUN_LOW);
    funDigitalWrite(PIN_KEY4, FUN_LOW);
    funDigitalWrite(PIN_KPOWER, FUN_HIGH);

    funPinMode(PIN_MOTOR, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
    funDigitalWrite(PIN_MOTOR, FUN_LOW);
    funPinMode(PIN_ESP_EN, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);
    funPinMode(PIN_ESP_BOOT, GPIO_Speed_10MHz | GPIO_CNF_OUT_PP);

    /* The PMIC bus must be ready before touching DCDC1. */
    ws2812_init();
    soft_i2c_init();
    pmic_enable_fuel_gauge();

    bool usb_present = false;
    for (uint8_t attempt = 0; attempt < 3; ++attempt) {
        if (pmic_read_status(&g_pmic)) {
            usb_present = g_pmic.vbus_good;
            break;
        }
        Delay_Ms(10);
    }
    Delay_Ms(5); /* let the power-key pull-up settle */
    funDigitalWrite(PIN_ESP_BOOT, FUN_LOW);
    /* Kpower reads high when released; USB without a key press auto-boots. */
    if (usb_present && funDigitalRead(PIN_KPOWER)) {
        esp_run();
    } else {
        esp_off();
    }
    i2c_slave_init();

    uint32_t now_ms = 0;
    keys_init(&g_keys, now_ms);
    power_fsm_init(&g_fsm, usb_present);
    if (usb_present) {
        g_fsm.state = PWR_BOOTING;
    }
    g_last_stable = 0;

    while (1) {
        uint8_t raw = read_keys();
        key_event_t events[KEY_COUNT];
        uint8_t count = keys_scan(&g_keys, raw, now_ms, events);

        uint8_t newly_down = (uint8_t)(g_keys.stable & (uint8_t)~g_last_stable);
        if (newly_down & (1u << KEY_INDEX_KPOWER)) {
            power_fsm_kpower_pressed(&g_fsm);
        }
        g_last_stable = g_keys.stable;

        for (uint8_t i = 0; i < count; ++i) {
            execute(power_fsm_key_released(&g_fsm, events[i].index, events[i].type), now_ms);
        }

        if ((now_ms % PMIC_PERIOD_MS) == 0) {
            bool was_usb = g_fsm.usb_present;
            pmic_status_t status;
            if (pmic_read_status(&status)) {
                g_pmic = status;
            }
            if (g_pmic.vbus_good != was_usb) {
                execute(power_fsm_usb_edge(&g_fsm, g_pmic.vbus_good), now_ms);
            }
        }

        if (g_battery_display) {
            if (now_ms >= g_battery_until_ms) {
                g_battery_display = false;
            } else {
                bool blink = ((now_ms - g_blink_ms) / BLINK_PERIOD_MS) % 2u == 0u;
                rgb_t leds[WS2812_COUNT];
                ws2812_battery_pattern(g_pmic.percent, g_pmic.charging, blink, leds);
                ws2812_show(leds);
            }
        }

        handle_requests();
        Delay_Ms(TICK_MS);
        now_ms += TICK_MS;
    }
}
