/*
 * L0 power-off with the RX8130CE 16-bit timer armed every 240 s.
 *
 * The board is switched off with the LDO hold released; the RX8130 keeps
 * running from the always-on 3V3_L0 domain. When the timer expires it raises
 * PM1 GPIO4, PM1 pulls its IRQ line (P4 GPIO0) low and the board powers up
 * again, so app_main runs from the start: the wake cause is reported, the
 * timer is armed again and the board is switched off again. Unlike the alarm
 * variant, the 16-bit timer does not depend on the wall clock being set.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1139-1152 (RTC wake
 *   through PM1 GPIO4), :1432-1451 (RX8130 timer arming),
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
#define CONFIG_PDEMO_TEST_ID "rtc_timer_wake_shutdown"
#endif

/* 240 s timer: the RX8130 raises PM1 GPIO4 and PM1 powers the board up. */
static corep4x_wake_cfg wake_cfg()
{
    corep4x_wake_cfg cfg;
    cfg.rtc         = COREP4X_RTC_TIMER;
    cfg.rtc_seconds = 240;
    return cfg;
}

/* The RX8130 has to answer: it is the only wake source of this state, so a
 * missing RTC fails the state instead of producing a board that never wakes. */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RTC bring-up failed: %s", esp_err_to_name(ret));
    }
    return ret;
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

    /* Every wake powers the board up from scratch, so this line reports the
     * wake source of this boot before the timer is armed again. */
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
     * corep4x_shutdown() re-arms the 240 s timer, releases the LDO hold and
     * calls pm1.shutdown(); this call does not return. */
    corep4x_shutdown(false, wake_cfg());
}
