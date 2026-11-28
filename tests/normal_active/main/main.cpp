/*
 * normal_active - typical operating state of the whole board.
 *
 * Console contract (identical in every project):
 *   TEST_START test_id=<id> reset_reason=<n>
 *   BOARD_OK
 *   TEST_READY
 *   STATE_ENTERED mode=<id>
 *
 * Load: backlight at 50 %, one full-frame refresh per second, the touch panel
 * polled every 20 ms and the RTC read once per second. Audio, Wi-Fi/BLE, SD and
 * the IR transceiver stay off; the ESP32-C6 companion is not initialised
 * (nothing outside the Wi-Fi projects links esp-hosted).
 * Reference: M5CoreP4X-UserDemo main.cpp:74-254 with the audio and wireless
 * sections removed. The reference firmware sets 100 % backlight (main.cpp:242);
 * this item is fixed at 50 %.
 */

#include <cstdio>
#include <ctime>

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "corep4x_board.hpp"
#include "corep4x_power.hpp"
#include "test_support.h"

/* Kept in sync with tests/<dir> and CONFIG_PDEMO_TEST_ID. */
#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "normal_active"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

namespace {

const char *const TAG = "pdemo";

/* main.cpp:242 uses 100 in the reference firmware; this item is fixed at 50. */
constexpr uint8_t kBacklightPct = 50;

/* Two plain frames alternated once per second. */
constexpr uint16_t kFrameColorA   = 0xFFFF;
constexpr uint16_t kFrameColorB   = 0x0000;
constexpr TickType_t kFramePeriod = pdMS_TO_TICKS(1000);
constexpr TickType_t kTouchPeriod = pdMS_TO_TICKS(20);
constexpr TickType_t kRtcPeriod   = pdMS_TO_TICKS(1000);

/* Audio, amplifier, Grove and the two USB outputs are written off explicitly so
 * the state does not depend on the M5IOE1 power-on defaults. Wi-Fi/BLE cannot
 * be switched off by a rail: the C6 keeps its own supply and is simply never
 * initialised here. */
void power_off_unused(void)
{
    corep4x_set_audio_chip_power(false);
    corep4x_set_audio_pa(false);
    corep4x_set_grove(false);
    corep4x_set_usba(false);
    corep4x_set_p4usbc(false);
}

/* Everything the measurement depends on is up before TEST_READY is printed. */
void enter_state(void)
{
    power_off_unused();

    esp_err_t ret = corep4x_display_begin();
    if (ret != ESP_OK) {
        test_support_fail("display_begin");
    }
    ret = corep4x_touch_begin();
    if (ret != ESP_OK) {
        test_support_fail("touch_begin");
    }
    ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        test_support_fail("rtc_begin");
    }

    ret = corep4x_display_fill(kFrameColorA);
    if (ret != ESP_OK) {
        test_support_fail("display_fill");
    }
    ret = corep4x_display_set_brightness(kBacklightPct);
    if (ret != ESP_OK) {
        test_support_fail("backlight");
    }
}

/* Steady load. Nothing is logged after the contract: the loop must not print. */
void run_state(void)
{
    uint16_t color        = kFrameColorA;
    TickType_t last_frame = xTaskGetTickCount();
    TickType_t last_touch = last_frame;
    TickType_t last_rtc   = last_frame;

    for (;;) {
        const TickType_t now = xTaskGetTickCount();

        if ((now - last_touch) >= kTouchPeriod) {
            last_touch   = now;
            uint16_t x   = 0;
            uint16_t y   = 0;
            bool pressed = false;
            (void)corep4x_touch_read(&x, &y, &pressed);
        }

        if ((now - last_frame) >= kFramePeriod) {
            last_frame = now;
            color      = (color == kFrameColorA) ? kFrameColorB : kFrameColorA;
            (void)corep4x_display_fill(color);
        }

        if ((now - last_rtc) >= kRtcPeriod) {
            last_rtc           = now;
            struct tm calendar = {};
            (void)corep4x_rtc_read_time(&calendar);
        }

        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

}  // namespace

extern "C" void app_main(void)
{
    test_support_boot_delay();
    setvbuf(stdout, NULL, _IONBF, 0);

    ESP_LOGI(TAG, "TEST_START test_id=%s reset_reason=%d", TEST_ID, static_cast<int>(esp_reset_reason()));

    esp_err_t ret = corep4x_board_begin();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "board bring-up failed: %s", esp_err_to_name(ret));
        test_support_fail("board_begin");
    }
    ESP_LOGI(TAG, "BOARD_OK");

    corep4x_log_wake_cause();

    enter_state();

    ESP_LOGI(TAG, "TEST_READY");

    test_support_state_entered(TEST_ID);

    run_state();
}
