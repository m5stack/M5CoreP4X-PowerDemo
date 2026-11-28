/*
 * backlight_levels - static white frame with the backlight at a fixed level.
 *
 * One project builds three items. The level comes from CONFIG_PDEMO_BL_LEVEL and
 * the item id from CONFIG_PDEMO_TEST_ID:
 *   sdkconfig.backlight-0.defaults    -> backlight_0    0 %
 *   sdkconfig.backlight-50.defaults   -> backlight_50   50 %
 *   sdkconfig.backlight-100.defaults  -> backlight_100  100 %
 * The base project is backlight_50 at 50 %.
 *
 * Console contract (identical in every project):
 *   TEST_START test_id=<id> reset_reason=<n>
 *   BOARD_OK
 *   TEST_READY
 *   STATE_ENTERED mode=<id>
 *
 * Everything except the backlight level matches display_only: LCD and touch are
 * brought up, one white frame is written, then the CPU goes idle with no
 * refresh and no polling. The backlight is the M5IOE1 PWM channel on
 * Pin_PYB_LCD_BL_PWM driving the AW9967; the reference firmware sets it at
 * main.cpp:242. Audio, Wi-Fi/BLE, SD and the IR transceiver stay off.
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

/* Kept in sync with the variant file and CONFIG_PDEMO_TEST_ID. */
#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "backlight_50"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

namespace {

const char *const TAG = "pdemo";

/* Set by Kconfig (range 0-100, base default 50) or overwritten by a variant. */
constexpr uint8_t kBacklightPct = CONFIG_PDEMO_BL_LEVEL;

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

/* The frame stays in the panel buffer; the backlight level is the only load
 * difference between the three builds of this project. */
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
