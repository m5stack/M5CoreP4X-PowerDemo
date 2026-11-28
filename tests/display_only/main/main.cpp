/*
 * display_only - display load: one static white frame at 100 % backlight.
 *
 * Console contract (identical in every project):
 *   TEST_START test_id=<id> reset_reason=<n>
 *   BOARD_OK
 *   TEST_READY
 *   STATE_ENTERED mode=<id>
 *
 * The LCD and the touch controller are brought up, one white frame is written
 * and the backlight is set to 100 %, then the CPU goes idle: no frame is
 * refreshed and no peripheral is polled. Audio, Wi-Fi/BLE, SD and the IR
 * transceiver stay off; the ESP32-C6 companion is not initialised.
 * Reference: M5CoreP4X-UserDemo main.cpp:236-243.
 *
 * Note: an MIPI-DSI panel keeps scanning its frame buffer even when the host
 * writes no new frame, so this state still contains the panel refresh current.
 * The panel has no 1 Hz power-save mode, which is the real behaviour of this
 * board and not a firmware omission.
 */

#include <cstdio>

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
#define CONFIG_PDEMO_TEST_ID "display_only"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

namespace {

const char *const TAG = "pdemo";

/* main.cpp:242 in the reference firmware. */
constexpr uint8_t kBacklightPct = 100;

/* Static white frame, written once before the contract. */
constexpr uint16_t kStaticFrame = 0xFFFF;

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

    ret = corep4x_display_fill(kStaticFrame);
    if (ret != ESP_OK) {
        test_support_fail("display_fill");
    }
    ret = corep4x_display_set_brightness(kBacklightPct);
    if (ret != ESP_OK) {
        test_support_fail("backlight");
    }
}

/* Stop refreshing: the frame buffer is already written and stays on screen. */
void run_state(void)
{
    for (;;) {
        vTaskDelay(portMAX_DELAY);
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
