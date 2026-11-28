/*
 * wifi_periodic_traffic - station connected with WIFI_PS_NONE and one 64-byte
 * ICMP echo request every 1000 ms towards the IPv4 gateway.
 *
 * Contract order is fixed and must not be reordered:
 *   TEST_START -> BOARD_OK -> TEST_READY -> STATE_ENTERED mode=wifi_periodic_traffic
 * The AP details and the ping target are printed before TEST_READY; the ping
 * session itself never prints after the contract.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0
 *   main/main.cpp:108                esp_hosted_manual_reset
 *   m5_corep4_component.cpp:4093     esp32c6_wifi_connect
 *   ui_function_ping_window.cpp:409-424  esp_ping session (500 ms / 32 B there;
 *                                    this state uses 1000 ms / 64 B)
 */

#include <cstdio>

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ping/ping_sock.h"
#include "sdkconfig.h"

#include "corep4x_board.hpp"
#include "corep4x_power.hpp"
#include "test_support.h"

static const char *TAG = "pdemo";

#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "wifi_periodic_traffic"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

static esp_ping_handle_t s_ping = nullptr;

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

/* One infinite ICMP session: the ping task owns the timing, the application
 * only keeps the handle alive. */
static void start_periodic_ping(void)
{
    esp_netif_t *netif          = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip_info = {};
    if (netif == nullptr || esp_netif_get_ip_info(netif, &ip_info) != ESP_OK || ip_info.gw.addr == 0) {
        ESP_LOGE(TAG, "no IPv4 gateway on the station netif");
        test_support_fail("wifi_gateway");
    }

    esp_ping_config_t ping_config           = ESP_PING_DEFAULT_CONFIG();
    ping_config.count                       = ESP_PING_COUNT_INFINITE;
    ping_config.interval_ms                 = 1000;
    ping_config.timeout_ms                  = 1000;
    ping_config.data_size                   = 64;
    ping_config.target_addr.type            = ESP_IPADDR_TYPE_V4;
    ping_config.target_addr.u_addr.ip4.addr = ip_info.gw.addr;

    /* Optional fixed target (CONFIG_PDEMO_PING_TARGET): an empty value keeps the
     * gateway, a literal IPv4 address pins the traffic to one host. */
    esp_ip4_addr_t fixed_target = {};
    if (CONFIG_PDEMO_PING_TARGET[0] != '\0') {
        if (esp_netif_str_to_ip4(CONFIG_PDEMO_PING_TARGET, &fixed_target) == ESP_OK) {
            ping_config.target_addr.u_addr.ip4.addr = fixed_target.addr;
        } else {
            ESP_LOGW(TAG, "CONFIG_PDEMO_PING_TARGET is not an IPv4 address, using the gateway");
        }
    }

    esp_err_t ret = esp_ping_new_session(&ping_config, nullptr, &s_ping);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_ping_new_session failed: %s", esp_err_to_name(ret));
        test_support_fail("ping_session");
    }
    ret = esp_ping_start(s_ping);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_ping_start failed: %s", esp_err_to_name(ret));
        test_support_fail("ping_start");
    }

    ESP_LOGI(TAG, "PING target=" IPSTR " interval_ms=1000 data_size=64 count=infinite",
             IP2STR(&ping_config.target_addr.u_addr.ip4));
}

static void enter_state(void)
{
    if (CONFIG_PDEMO_WIFI_SSID[0] == '\0') {
        test_support_fail("wifi_credentials_missing");
    }

    esp_err_t ret = corep4x_wifi_connect(CONFIG_PDEMO_WIFI_SSID, CONFIG_PDEMO_WIFI_PASSWORD, 60000);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi connect failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_connect");
    }

    ret = esp_wifi_set_ps(WIFI_PS_NONE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_ps failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_set_ps");
    }

    log_ap_info();
    start_periodic_ping();
}

/* State behaviour: the ping task generates the traffic. */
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
