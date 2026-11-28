/*
 * imu_sampling - LSM6DS3TR-C sampled at 104 Hz on both axes.
 *
 * Console contract (identical in every project):
 *   TEST_START test_id=<id> reset_reason=<n>
 *   BOARD_OK
 *   TEST_READY
 *   STATE_ENTERED mode=<id>
 *
 * The accelerometer and the gyroscope run at ODR_104HZ
 * (lsm6ds3trc_tools.h:82-83) and are read by a 10 ms polling loop. The IMU is
 * powered from 3V3_OUT_LDO (the L1 domain), so the M5PM1 LDO is enabled and read
 * back before the sensor is initialised; reference imu_init
 * (m5_corep4_component.cpp:4309) only raises L3B and never touches the LDO.
 * LCD, audio and the wireless companion stay off.
 *
 * Risk note: the polling loop is part of the measured state. Reading through the
 * FIFO or from the motion interrupt would produce a different current, so the
 * 10 ms poll below is fixed and must not be changed for a measurement.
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
#define CONFIG_PDEMO_TEST_ID "imu_sampling"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

namespace {

const char *const TAG = "pdemo";

/* lsm6ds3trc_tools.h:82-83: both sensors at ODR_104HZ. */
constexpr int kImuOdrHz = 104;

/* One poll every 10 ms while the sensor runs at 104 Hz. */
constexpr TickType_t kPollPeriod = pdMS_TO_TICKS(10);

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

/* The IMU sits on the L1 domain (3V3_OUT_LDO), not on an L3B branch. Enable the
 * LDO and read the power configuration back, so a mis-set rail fails loudly
 * instead of producing a plausible but wrong current. */
void ensure_imu_ldo(void)
{
    uint8_t config            = 0;
    const m5pm1_err_t set_ret = corep4x_pm1().setLdoEnable(true);
    const m5pm1_err_t get_ret = corep4x_pm1().getPowerConfig(&config);
    const bool ldo_on         = (config & M5PM1_PWR_CFG_LDO_EN) != 0;
    if (set_ret != M5PM1_OK || get_ret != M5PM1_OK || !ldo_on) {
        ESP_LOGE(TAG, "IMU LDO not enabled: set=%d get=%d cfg=0x%02x", static_cast<int>(set_ret),
                 static_cast<int>(get_ret), static_cast<unsigned>(config));
        test_support_fail("imu_ldo_off");
    }
    ESP_LOGI(TAG, "IMU LDO enabled (PWR_CFG=0x%02x)", static_cast<unsigned>(config));
}

/* Everything the measurement depends on is up before TEST_READY is printed. */
void enter_state(void)
{
    power_off_unused();
    corep4x_set_lcd_power(false); /* display off: the panel is never brought up */

    ensure_imu_ldo();

    const esp_err_t ret = corep4x_imu_begin(kImuOdrHz, false /* motion_irq */);
    if (ret != ESP_OK) {
        test_support_fail("imu_begin");
    }
}

/* Polling loop: the only activity after the contract. No logging, no timing
 * print, no other peripheral access. */
void run_state(void)
{
    for (;;) {
        float acc[3] = {};
        float gyr[3] = {};
        (void)corep4x_imu_read(acc, gyr);
        vTaskDelay(kPollPeriod);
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
