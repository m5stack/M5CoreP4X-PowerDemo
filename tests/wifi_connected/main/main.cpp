/*
 * wifi_connected - station connected, no periodic traffic, WIFI_PS_NONE.
 *
 * Contract order is fixed and must not be reordered:
 *   TEST_START -> BOARD_OK -> TEST_READY -> STATE_ENTERED mode=wifi_connected
 * The AP details are printed before TEST_READY; nothing is printed after the
 * contract.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0
 *   main/main.cpp:108              esp_hosted_manual_reset
 *   m5_corep4_component.cpp:4093   esp32c6_wifi_connect
 *   :6151-6197                     hosted module reset (inside corep4x_wifi)
 *   esp_wifi_set_ps(WIFI_PS_NONE)  not called by the reference (new step)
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

/* Kept in sync with tests/<dir> and CONFIG_PDEMO_TEST_ID. */
#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "wifi_connected"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

/* Channel / RSSI / BSSID are recorded here, before the state contract. The
 * DTIM period is not exposed by esp_wifi; read it from the AP side. */
static void log_ap_info(void)
{
    wifi_ap_record_t ap = {};
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        ESP_LOGI(TAG, "AP_INFO channel=%u rssi=%d bssid=%02x:%02x:%02x:%02x:%02x:%02x",
                 static_cast<unsigned>(ap.primary), static_cast<int>(ap.rssi), ap.bssid[0], ap.bssid[1], ap.bssid[2],
                 ap.bssid[3], ap.bssid[4], ap.bssid[5]);
    } else {
        ESP_LOGW(TAG, "AP_INFO unavailable");
    }
}

/* State preparation: connect, then disable Wi-Fi power save. */
static void enter_state(void)
{
    if (CONFIG_PDEMO_WIFI_SSID[0] == '\0') {
        test_support_fail("wifi_credentials_missing");
    }

    /* :4093 corep4x_wifi_connect runs the C6 reset (:6151-6197) internally. */
    esp_err_t ret = corep4x_wifi_connect(CONFIG_PDEMO_WIFI_SSID, CONFIG_PDEMO_WIFI_PASSWORD, 60000);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi connect failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_connect");
    }

    /* Not used by the reference; the connected state is measured with the
     * radio fully awake so that only the association itself is charged. */
    ret = esp_wifi_set_ps(WIFI_PS_NONE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_ps failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_set_ps");
    }

    log_ap_info();
}

/* State behaviour: keep the link up without generating traffic. */
static void run_state(void)
{
    for (;;) {
        vTaskDelay(portMAX_DELAY);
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
