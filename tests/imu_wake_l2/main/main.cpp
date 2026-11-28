/*
 * L2 deep sleep with the LSM6DS3TR-C any-motion interrupt armed.
 *
 * The accelerometer runs at the ODR selected by CONFIG_PDEMO_IMU_ODR_SEL
 * (52 Hz, the closest step to 50 Hz, or 12 for the 12.5 Hz step). ANY_MOTION
 * is routed to INT1, which reaches PM1 GPIO0; PM1 then wakes the P4 through
 * the EXT1 mask on GPIO0. The state is held without triggering the sensor.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0,
 *   components/m5_corep4_component/m5_corep4_component.cpp:1131-1137 (PM1
 *   GPIO0 wake), :1122-1123 (EXT1), :4494-4568 (IMU sleep preparation) and
 *   otool_lsm6ds3trc/include/lsm6ds3trc_tools.h:49-59 (ODR enum).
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
#define CONFIG_PDEMO_TEST_ID "imu_wake_l2_odr52"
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

/* Validate and arm the motion path before the contract is completed; the
 * shared sleep preparation re-arms it with the same parameters. The RX8130 is
 * initialised so that its interrupt can be disabled on a live device. */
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

    /* Run the convergence once before the contract so the register snapshot
     * is printed while the console is open. The sleep preparation repeats it
     * after the observation window; the setting is idempotent. */
    return corep4x_imu_prepare_sleep(true, imu_odr_hz());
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

    /* Wake source of this boot. A motion wake restarts app_main, so this line
     * also appears after the board was woken by the sensor. */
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
