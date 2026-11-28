/*
 * L0 power-off: the M5PM1 switches the board off and the LDO power hold is
 * released, so only the always-on 3V3_L0 domain (PM1 + RX8130CE) stays
 * powered. No wake source is armed: the board stays off until the power
 * button is pressed again.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/corep4_lvgl_ui_sync/ui_sleep_sync.cpp:117
 *   (the reference power-off entry only calls pm1.shutdown()),
 *   components/M5PM1/src/M5PM1.h:1472 (ldoSetPowerHold) and :2356 (shutdown).
 */

#include <cstdio>

#include "esp_log.h"
#include "esp_system.h"
#include "sdkconfig.h"

#include "corep4x_board.hpp"
#include "corep4x_power.hpp"
#include "test_support.h"

static const char *TAG = "pdemo";

#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "l0_shutdown"
#endif

/* Shutdown without a wake source and without LDO power hold: L0. */
static corep4x_wake_cfg wake_cfg()
{
    return corep4x_wake_cfg{};
}

/* Board side of this state, before the contract is completed. The RX8130 is
 * brought up so that its interrupt can be disabled on a live device; a
 * missing RTC is not fatal here because it is not a wake source. */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "RTC bring-up reported %s", esp_err_to_name(ret));
    }
    /* Read-only reference point for the L1 items: L0 releases the hold, and
     * the shutdown logging happens after the console is released. */
    corep4x_ldo_hold_report("pre-contract");
    return ESP_OK;
}

extern "C" void app_main(void)
{
    test_support_boot_delay();
    setvbuf(stdout, NULL, _IONBF, 0);

    ESP_LOGI(TAG, "TEST_START test_id=%s reset_reason=%d", CONFIG_PDEMO_TEST_ID, static_cast<int>(esp_reset_reason()));

    esp_err_t ret = corep4x_board_begin();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "board bring-up failed: %s", esp_err_to_name(ret));
        test_support_fail("board_begin");
    }
    ESP_LOGI(TAG, "BOARD_OK");

    /* Wake source of this boot, reported before the state is prepared. */
    corep4x_log_wake_cause();

    ret = enter_state();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "state preparation failed: %s", esp_err_to_name(ret));
        test_support_fail("state_prepare");
    }

    ESP_LOGI(TAG, "TEST_READY");

    test_support_state_entered(CONFIG_PDEMO_TEST_ID);

    /* The observation window and the console release are handled inside
     * test_support_state_entered(); this project adds no delay of its own.
     * corep4x_shutdown() releases the LDO hold and calls pm1.shutdown(), so
     * this call does not return. */
    corep4x_shutdown(false, wake_cfg());
}
