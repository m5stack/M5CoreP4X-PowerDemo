/*
 * L1 standby: the M5PM1 switches the board off but keeps the LDO power hold,
 * so 3V3_OUT_LDO (the L1 domain, which carries only the LSM6DS3TR-C) stays
 * powered while the P4 loses power. No wake source is armed: the board stays
 * standby until the power button is pressed again.
 *
 * The IMU is parked in power-down (ODR = 0) before the board is switched off.
 * The wake-up/motion path of this part is covered by the imu_wake_l1_* items.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/M5PM1/src/M5PM1.h:1852 (setLdoEnable), :1472 (ldoSetPowerHold),
 *   :1482 (ldoGetPowerHold read-back) and :2356 (shutdown);
 *   m5_corep4_component.cpp:6477-6488 (IMU power-down with ODR = 0).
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
#define CONFIG_PDEMO_TEST_ID "l1_standby"
#endif

/* Standby: LDO held, no wake source armed. */
static corep4x_wake_cfg wake_cfg()
{
    corep4x_wake_cfg cfg;
    cfg.imu = false;
    return cfg;
}

/* Board side of this state, before the contract is completed.
 *
 * The sensor is brought up only so that it can be parked explicitly: the IMU
 * stays powered through the held LDO while the P4 is off, and ODR = 0 is the
 * lowest-current state it can be left in. ODR 52 Hz is used for the bring-up
 * only (the closest step to 50 Hz); it is not part of the measured state.
 * A sensor or RTC that does not answer is not fatal here: neither is needed
 * to reach the state. */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "RTC bring-up reported %s", esp_err_to_name(ret));
    }

    ret = corep4x_imu_begin(52, false);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU bring-up reported %s; the sensor is left as it is", esp_err_to_name(ret));
    } else {
        /* Park the sensor while it is still reachable (ODR = 0). The shared
         * shutdown repeats the same convergence after the rails are handled. */
        ret = corep4x_imu_prepare_sleep(false, 0);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "IMU power-down reported %s", esp_err_to_name(ret));
        }
    }

    /* Show the LDO state while the USB console is still open: the shutdown
     * path applies (and logs) the same settings after test_support has
     * released the console, so that log is not visible over USB. Setting them
     * here is idempotent - corep4x_shutdown() writes the same bits again. */
    corep4x_pm1().setLdoEnable(true);
    corep4x_pm1().ldoSetPowerHold(true);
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
     * corep4x_shutdown() enables the LDO, sets and reads back the LDO power
     * hold and calls pm1.shutdown(); this call does not return. */
    corep4x_shutdown(true, wake_cfg());
}
