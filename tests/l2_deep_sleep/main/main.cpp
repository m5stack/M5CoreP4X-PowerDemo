/*
 * L2 deep sleep state (no wake source).
 *
 * The console contract is printed first, then the state is entered through the
 * shared layer: corep4x_prepare_sleep() quiesces every peripheral and
 * corep4x_enter_deep_sleep() arms the wake inputs and calls
 * esp_deep_sleep_start().
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1089-1209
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
#define CONFIG_PDEMO_TEST_ID "l2_deep_sleep"
#endif

/* No wake source is armed: RTC interrupt disabled, IMU parked, touch line not
 * added to the EXT1 mask. */
static corep4x_wake_cfg wake_cfg()
{
    return corep4x_wake_cfg{};
}

/* Board side of this state, before the contract is completed. The RX8130 is
 * initialised so that its interrupt can be disabled on a live device; a
 * missing RTC is not fatal here because it is not a wake source. */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "RTC bring-up reported %s", esp_err_to_name(ret));
    }
    /* The console is released inside test_support_state_entered(), i.e. before
     * corep4x_prepare_sleep() runs, so the state the always-powered chips are
     * actually in has to be read back and printed here, while the log still
     * reaches the host. */
    corep4x_log_power_registers();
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
     * test_support_state_entered(); this project adds no delay of its own. */
    const corep4x_wake_cfg cfg = wake_cfg();
    corep4x_prepare_sleep(cfg);
    corep4x_enter_deep_sleep(cfg);
}
