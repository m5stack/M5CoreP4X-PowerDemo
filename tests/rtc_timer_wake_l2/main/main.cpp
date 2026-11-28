/*
 * L2 deep sleep with an RX8130CE 16-bit timer wake every `rtc_seconds`
 * (120 s, auto reload).
 *
 * The 16-bit timer does not depend on the wall-clock registers being set, so
 * this state is the more robust of the two RTC wake states. Every wake
 * restarts app_main, which reports WAKE_EVENT and re-arms the timer before
 * going back to deep sleep.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1139-1152 (RTC wake
 *   through PM1 GPIO4) and :1432-1451 (RX8130 arming), :1089-1209 (deep sleep).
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
#define CONFIG_PDEMO_TEST_ID "rtc_timer_wake_l2"
#endif

/* 120 s timer: the RX8130 raises PM1 GPIO4, PM1 pulls the P4 IRQ line low and
 * EXT1 (GPIO0) wakes the chip. */
static corep4x_wake_cfg wake_cfg()
{
    corep4x_wake_cfg cfg;
    cfg.rtc         = COREP4X_RTC_TIMER;
    cfg.rtc_seconds = 120;
    return cfg;
}

/* The RX8130 has to answer: it is the only wake source of this state. */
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

    /* Every wake restarts app_main, so this line reports the wake source of
     * this boot before the timer is armed again. */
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
