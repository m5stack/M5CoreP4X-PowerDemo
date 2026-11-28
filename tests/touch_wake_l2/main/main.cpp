/*
 * L2 deep sleep with the CST3XX touch interrupt armed on EXT1 (ANY_LOW).
 *
 * The touch controller is fed from the always-on rail, so it keeps working
 * while the LCD rail is off. Only the LCD power is switched off; the INT line
 * (GPIO1) is added to the EXT1 mask and its LP pull-up is frozen by the shared
 * layer. The state is held without touching the panel.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1116-1120 (EXT1
 *   touch mask), :1202-1203 (LP pull-up on GPIO1), :1400-1401 (LCD power off)
 *   and :1468-1477 (touch kept active).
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
#define CONFIG_PDEMO_TEST_ID "touch_wake_l2"
#endif

#ifndef CONFIG_PDEMO_TOUCH_WAKE_MODE
#define CONFIG_PDEMO_TOUCH_WAKE_MODE 3
#endif

/* Touch wake only: the INT line is added to the EXT1 mask by the shared
 * layer; every other wake source stays disabled. */
static corep4x_wake_cfg wake_cfg()
{
    corep4x_wake_cfg cfg;
    cfg.touch = true;
    return cfg;
}

/* The touch controller keeps its always-on supply; only the LCD rail is
 * switched off. The INT line must be configured before it becomes the EXT1
 * wake source, so the controller is brought up (or parked) here.
 *
 * CONFIG_PDEMO_TOUCH_WAKE_MODE selects the controller state that is armed for
 * wake; the default (3) is the low-power scan, which still drives INT but at a
 * lower scan current than the normal reporting scan (mode 0). */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "RTC bring-up reported %s", esp_err_to_name(ret));
    }
    corep4x_set_lcd_power(false);

#if CONFIG_PDEMO_TOUCH_WAKE_MODE == 1
    /* Reset pulse only: power-on default state, no I2C configuration. */
    return corep4x_touch_reset();
#elif CONFIG_PDEMO_TOUCH_WAKE_MODE == 2
    /* Same controller handling as l2_deep_sleep. GPIO1 stays in the EXT1 mask
     * so the wake wiring itself is part of the measurement. */
    ret = corep4x_touch_begin();
    if (ret != ESP_OK) {
        return ret;
    }
    return corep4x_touch_sleep();
#elif CONFIG_PDEMO_TOUCH_WAKE_MODE == 3
    /* Default: low-power scan. The controller keeps scanning and driving INT,
     * so the EXT1 wake edge is unchanged; only the scan duty cycle drops. */
    ret = corep4x_touch_begin();
    if (ret != ESP_OK) {
        return ret;
    }
    return corep4x_touch_low_power_scan();
#else
    return corep4x_touch_begin();
#endif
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

    /* Wake source of this boot. A touch wake restarts app_main, so this line
     * also appears after the panel was touched. */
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
