/*
 * wifi_scan - continuous active scanning (no association) with the display at
 * 100 % brightness.
 *
 * Contract order is fixed and must not be reordered:
 *   TEST_START -> BOARD_OK -> TEST_READY -> STATE_ENTERED mode=wifi_scan
 * The first scan result and the display setup are printed before TEST_READY;
 * the scan loop never prints after the contract.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0
 *   m5_corep4_component.cpp:4017-4091  wifi_scan_aps (active scan, all channels)
 *   :4059                              WIFI_SCAN_TYPE_ACTIVE
 *   :4064                              esp_wifi_scan_start(..., block=true)
 *   :4175                              esp32c6_wifi_scan entry
 *   main.cpp:242                       POWER_LCD_BRIGHTNESS = 100
 */

#include <cstdio>

#include "esp_log.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "corep4x_board.hpp"
#include "corep4x_power.hpp"
#include "test_support.h"

static const char *TAG = "pdemo";

#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "wifi_scan"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

/* One blocking active scan with the reference parameters (:4048-4088). The
 * results are drained so the next scan can start cleanly. */
static esp_err_t active_scan_and_drain(void)
{
    wifi_scan_config_t scan_config   = {};
    scan_config.channel              = 0;
    scan_config.show_hidden          = true;
    scan_config.scan_type            = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.scan_time.active.min = 120;
    scan_config.scan_time.active.max = 350;
    scan_config.scan_time.passive    = 600;

    esp_err_t ret = esp_wifi_scan_start(&scan_config, true);
    if (ret != ESP_OK) {
        return ret;
    }

    uint16_t total = 0;
    ret            = esp_wifi_scan_get_ap_num(&total);
    if (ret != ESP_OK) {
        return ret;
    }
    wifi_ap_record_t records[8] = {};
    uint16_t wanted             = (total > 8) ? 8 : total;
    if (wanted > 0) {
        ret = esp_wifi_scan_get_ap_records(&wanted, records);
    }
    return ret;
}

static void enter_state(void)
{
    esp_err_t ret = corep4x_display_begin();
    if (ret != ESP_OK) {
        test_support_fail("display_begin");
    }
    ret = corep4x_display_fill(0xFFFF);
    if (ret != ESP_OK) {
        test_support_fail("display_fill");
    }
    ret = corep4x_display_set_brightness(100);
    if (ret != ESP_OK) {
        test_support_fail("display_brightness");
    }

    /* Bring the hosted link up and prove that scanning works before the
     * contract. The driver stays started, so the loop below only scans. */
    uint16_t ap_count = 0;
    ret               = corep4x_wifi_scan_once(&ap_count);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "initial scan failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_scan");
    }
    ESP_LOGI(TAG, "SCAN_READY aps=%u brightness=100", static_cast<unsigned>(ap_count));
}

/* State behaviour: back-to-back active scans, no console output. */
static void run_state(void)
{
    for (;;) {
        if (active_scan_and_drain() != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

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

    /* Report the wake source of this boot before touching the state. */
    corep4x_log_wake_cause();

    enter_state();

    ESP_LOGI(TAG, "TEST_READY");

    test_support_state_entered(CONFIG_PDEMO_TEST_ID);

    run_state();
}
