/*
 * Wi-Fi (ESP32-C6 over esp-hosted) for the CoreP4X power project.
 *
 * This lives in its own component so that projects that do not use Wi-Fi never
 * link esp-hosted. The public prototypes stay in corep4x_board.hpp because the
 * module interface is frozen there.
 *
 * Ported from M5CoreP4X-UserDemo @ cd1e1bd0
 *   components/m5_corep4_component/m5_corep4_component.cpp:3732-3838 (base init)
 *   :3895-3989 (module init), :4017-4091 (scan), :4093-4174 (connect)
 *   :6151-6197 (C6 manual reset)
 *
 * The event handler follows :3803-3831, including the "connect on STA_START
 * only when an SSID is configured" guard (:3584-3587). Dropping that guard
 * made a scan-only project connect with an empty SSID mid-scan and the scan
 * returned zero APs.
 */
#include <cstring>

#include "corep4x_board.hpp"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_wifi_remote.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "m5_corep4_pinmap.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

/* esp_hosted_transport_config.h has no __cplusplus guards of its own, so it is
 * pulled in with C linkage explicitly. */
extern "C" {
#include "esp_hosted.h"
#include "esp_hosted_transport_config.h"
}

static const char *TAG = "corep4x_wifi";

namespace {

constexpr EventBits_t kWifiConnectedBit = BIT0;
constexpr EventBits_t kWifiFailBit      = BIT1;

EventGroupHandle_t s_wifi_events = nullptr;
bool s_wifi_base_ready           = false;
bool s_wifi_driver_ready         = false;
/* Reference :3584-3587 connects on WIFI_EVENT_STA_START only when an SSID is
 * configured. Scanning runs with no SSID at all, so an unconditional
 * esp_wifi_connect() there starts an empty-SSID connect attempt in the middle
 * of the scan and the scan comes back with zero APs. */
bool s_sta_ssid_configured = false;
esp_netif_t *s_wifi_netif  = nullptr;

/* :6151-6197 esp_hosted_manual_reset */
esp_err_t hosted_manual_reset()
{
    gpio_pin_t reset_pin           = {};
    reset_pin.port                 = nullptr;
    reset_pin.pin                  = 0;
    esp_hosted_transport_err_t ret = esp_hosted_transport_get_reset_config(&reset_pin);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to read the hosted reset pin: %d", ret);
        return ESP_FAIL;
    }
    if (reset_pin.pin == -1 || reset_pin.pin == 0) {
        ESP_LOGE(TAG, "Invalid hosted reset pin: %d", reset_pin.pin);
        return ESP_FAIL;
    }
    gpio_reset_pin(static_cast<gpio_num_t>(reset_pin.pin));
    gpio_set_direction(static_cast<gpio_num_t>(reset_pin.pin), GPIO_MODE_OUTPUT);

    gpio_set_level(static_cast<gpio_num_t>(reset_pin.pin), 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(static_cast<gpio_num_t>(reset_pin.pin), 1);
    vTaskDelay(pdMS_TO_TICKS(1200));
    ESP_LOGI(TAG, "hosted module reset done (pin %d)", reset_pin.pin);
    return ESP_OK;
}

/* :3803-3831 event handler body (the reference dispatches into a member
 * function; the behaviour is identical). */
void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        /* 参照 UserDemo wifi_event_handler（m5_corep4_component.cpp:3584-3587）：
         * 只有配置过 SSID 才自动连接；扫描态没有 SSID，连接会打断扫描。 */
        if (s_sta_ssid_configured) {
            esp_wifi_connect();
        }
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_wifi_events != nullptr) {
            xEventGroupSetBits(s_wifi_events, kWifiFailBit);
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        (void)event_data;
        ESP_LOGI(TAG, "STA got IP");
        if (s_wifi_events != nullptr) {
            xEventGroupSetBits(s_wifi_events, kWifiConnectedBit);
        }
    } else if (event_base == WIFI_REMOTE_EVENT) {
        ESP_LOGD(TAG, "remote event %ld", static_cast<long>(event_id));
    }
}

}  // namespace

esp_err_t corep4x_wifi_begin()
{
    if (s_wifi_base_ready) {
        return ESP_OK;
    }

    /* main.cpp:108 resets the C6 before any Wi-Fi traffic */
    esp_err_t ret = hosted_manual_reset();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "hosted module reset failed: %s", esp_err_to_name(ret));
    }

    /* :3741-3757 network stack */
    ret = esp_netif_init();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "esp_netif_init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_event_loop_create_default();
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "event loop create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :3759-3774 event group and default STA netif */
    if (s_wifi_events == nullptr) {
        s_wifi_events = xEventGroupCreate();
        if (s_wifi_events == nullptr) {
            return ESP_ERR_NO_MEM;
        }
    }
    if (s_wifi_netif == nullptr) {
        s_wifi_netif = esp_netif_create_default_wifi_sta();
        if (s_wifi_netif == nullptr) {
            ESP_LOGE(TAG, "Failed to create the default STA netif");
            return ESP_FAIL;
        }
    }

    /* :3776-3786 esp-hosted transport */
    ret = esp_hosted_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_hosted_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :3788-3800 Wi-Fi driver with the reference buffer sizes */
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.dynamic_rx_buf_num = 48;
    cfg.dynamic_tx_buf_num = 48;
    cfg.static_rx_buf_num  = 16;
    ret                    = esp_wifi_init(&cfg);
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_INIT_STATE) {
        ESP_LOGE(TAG, "esp_wifi_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :3802-3831 handlers */
    esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, nullptr);
    esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, nullptr);
    esp_event_handler_register(WIFI_REMOTE_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, nullptr);

    s_wifi_base_ready   = true;
    s_wifi_driver_ready = true;
    ESP_LOGI(TAG, "Wi-Fi base ready");
    return ESP_OK;
}

esp_err_t corep4x_wifi_connect(const char *ssid, const char *pass, uint32_t timeout_ms)
{
    /* An empty argument falls back to the Kconfig credentials so the firmware
     * can be built once and configured per project. */
    const char *use_ssid = (ssid != nullptr && ssid[0] != '\0') ? ssid : CONFIG_PDEMO_WIFI_SSID;
    const char *use_pass = (pass != nullptr && pass[0] != '\0') ? pass : CONFIG_PDEMO_WIFI_PASSWORD;
    if (use_ssid == nullptr || use_ssid[0] == '\0') {
        ESP_LOGE(TAG, "No Wi-Fi SSID configured (CONFIG_PDEMO_WIFI_SSID is empty)");
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t ret = corep4x_wifi_begin();
    if (ret != ESP_OK) {
        return ret;
    }

    /* :4117-4135 STA configuration */
    wifi_config_t wifi_config = {};
    strncpy(reinterpret_cast<char *>(wifi_config.sta.ssid), use_ssid, sizeof(wifi_config.sta.ssid) - 1);
    strncpy(reinterpret_cast<char *>(wifi_config.sta.password), use_pass, sizeof(wifi_config.sta.password) - 1);

    ret = esp_wifi_set_mode(WIFI_MODE_STA);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_config failed: %s", esp_err_to_name(ret));
        return ret;
    }
    xEventGroupClearBits(s_wifi_events, kWifiConnectedBit | kWifiFailBit);
    /* 从这里开始 STA_START 才允许自动连接（同上 :3584-3587 的口径）。 */
    s_sta_ssid_configured = true;

    /* :4137-4150 start and connect */
    ret = esp_wifi_start();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_CONN) {
        ESP_LOGE(TAG, "esp_wifi_start failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "STA starting, ssid=%s", use_ssid);
    if (ret == ESP_ERR_WIFI_CONN) {
        ret = esp_wifi_connect();
        if (ret != ESP_OK && ret != ESP_ERR_WIFI_CONN) {
            ESP_LOGE(TAG, "esp_wifi_connect failed: %s", esp_err_to_name(ret));
            return ret;
        }
    }

    /* :4156-4171 wait for GOT_IP or the fail bit */
    TickType_t ticks = (timeout_ms == 0) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    EventBits_t bits = xEventGroupWaitBits(s_wifi_events, kWifiConnectedBit | kWifiFailBit, pdFALSE, pdFALSE, ticks);
    if (bits & kWifiConnectedBit) {
        ESP_LOGI(TAG, "connected to %s", use_ssid);
        return ESP_OK;
    }
    if (bits & kWifiFailBit) {
        ESP_LOGW(TAG, "failed to connect to %s", use_ssid);
        return ESP_FAIL;
    }
    ESP_LOGW(TAG, "connect to %s timed out after %u ms", use_ssid, static_cast<unsigned>(timeout_ms));
    return ESP_ERR_TIMEOUT;
}

esp_err_t corep4x_wifi_scan_once(uint16_t *ap_count)
{
    if (ap_count == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    *ap_count = 0;

    esp_err_t ret = corep4x_wifi_begin();
    if (ret != ESP_OK) {
        return ret;
    }

    /* :4038-4046 STA mode, driver started */
    ret = esp_wifi_set_mode(WIFI_MODE_STA);
    if (ret != ESP_OK) {
        return ret;
    }
    ret = esp_wifi_start();
    if (ret != ESP_OK && ret != ESP_ERR_WIFI_CONN) {
        return ret;
    }

    /* :4048-4062 country and active scan settings */
    wifi_country_t country = {};
    memcpy(country.cc, "CN", 2);
    country.schan        = 1;
    country.nchan        = 13;
    country.max_tx_power = 20;
    country.policy       = WIFI_COUNTRY_POLICY_AUTO;
    esp_wifi_set_country(&country);

    wifi_scan_config_t scan_config   = {};
    scan_config.channel              = 0;
    scan_config.show_hidden          = true;
    scan_config.scan_type            = WIFI_SCAN_TYPE_ACTIVE;
    scan_config.scan_time.active.min = 120;
    scan_config.scan_time.active.max = 350;
    scan_config.scan_time.passive    = 600;

    ret = esp_wifi_scan_start(&scan_config, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_scan_start failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :4069-4088 collect the count and drain the result list */
    uint16_t total = 0;
    ret            = esp_wifi_scan_get_ap_num(&total);
    if (ret != ESP_OK) {
        return ret;
    }
    wifi_ap_record_t records[8] = {};
    uint16_t wanted             = (total > 8) ? 8 : total;
    if (wanted > 0) {
        ret = esp_wifi_scan_get_ap_records(&wanted, records);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_scan_get_ap_records failed: %s", esp_err_to_name(ret));
            return ret;
        }
        /* Show the first few scan results (SSID/RSSI/channel) while preparing the
         * state, so the console reports what the radio actually saw. */
        for (uint16_t i = 0; i < wanted && i < 3; i++) {
            ESP_LOGI(TAG, "ap[%u] ssid=%.32s rssi=%d ch=%u", static_cast<unsigned>(i),
                     reinterpret_cast<const char *>(records[i].ssid), records[i].rssi,
                     static_cast<unsigned>(records[i].primary));
        }
    }
    *ap_count = total;
    ESP_LOGI(TAG, "scan found %u access points", total);
    return ESP_OK;
}
