/*
 * L1 standby with the LSM6DS3TR-C any-motion interrupt armed.
 *
 * The board is switched off with the LDO power hold kept, so the L1 domain
 * (3V3_OUT_LDO, which carries the IMU) stays powered while the P4 loses
 * power. The accelerometer runs at the ODR selected by
 * CONFIG_PDEMO_IMU_ODR_SEL (52 Hz, the closest step to 50 Hz, or 12 for the
 * 12.5 Hz step) and ANY_MOTION is routed to INT1, which reaches PM1 GPIO0;
 * PM1 then powers the board up again. The board is left still, so the state
 * is held without triggering the sensor.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1131-1137 (PM1
 *   GPIO0 wake) and :4494-4568 (IMU sleep preparation),
 *   components/M5PM1/src/M5PM1.h:1852 (setLdoEnable), :1472
 *   (ldoSetPowerHold) and :2356 (shutdown).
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
#define CONFIG_PDEMO_TEST_ID "imu_wake_l1_odr52"
#endif

/* The part has no 50 Hz step, so the two supported selections are 52 Hz and
 * the lowest step, 12.5 Hz. */
static int imu_odr_hz()
{
#if CONFIG_PDEMO_IMU_ODR_SEL == 52
    return 52;
#elif CONFIG_PDEMO_IMU_ODR_SEL == 12
    return 12;
#else
#error "CONFIG_PDEMO_IMU_ODR_SEL must be 52 or 12"
#endif
}

static corep4x_wake_cfg wake_cfg()
{
    corep4x_wake_cfg cfg;
    cfg.imu        = true;
    cfg.imu_odr_hz = imu_odr_hz();
    return cfg;
}

/* Validate and arm the motion path before the contract is completed, so the
 * sensor is known good while the board is still fully powered. The shared
 * shutdown then only re-arms the same configuration; it is already
 * initialised here, so the convergence does not touch the rails again.
 * The RX8130 is brought up so that its interrupt can be disabled. */
static esp_err_t enter_state()
{
    esp_err_t ret = corep4x_rtc_begin();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "RTC bring-up reported %s", esp_err_to_name(ret));
    }

    ret = corep4x_imu_begin(imu_odr_hz(), true);
    if (ret != ESP_OK) {
        return ret;
    }

    /* Run the same convergence the shutdown path will run, while the console
     * is still open: it prints the sensor register snapshot and leaves the
     * accelerometer in its low-power mode before the contract. Idempotent with
     * the second run inside corep4x_shutdown(). */
    ret = corep4x_imu_prepare_sleep(true, imu_odr_hz());
    if (ret != ESP_OK) {
        return ret;
    }

    /* Same LDO state the shutdown applies; printed before the contract because
     * the shutdown logging happens after the console is released. */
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

    /* Wake source of this boot. A motion wake powers the board up from
     * scratch, so this line also appears after the sensor woke it. */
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
     * corep4x_shutdown() keeps the LDO held (the IMU domain), re-arms the
     * motion wake and calls pm1.shutdown(); this call does not return. */
    corep4x_shutdown(true, wake_cfg());
}
