/*
 * wifi_light_sleep - station connected, WIFI_PS_MAX_MODEM, listen interval 3,
 * automatic light sleep enabled through esp_pm_configure().
 *
 * Contract order is fixed and must not be reordered:
 *   TEST_START -> BOARD_OK -> TEST_READY -> STATE_ENTERED mode=wifi_light_sleep
 * The AP details and the power-save parameters are printed before TEST_READY;
 * nothing is printed after the contract.
 *
 * CONFIG_PDEMO_WIFI_LS_SKIP_WIFI (off by default) runs the same state without
 * the connection: the ESP32-C6 is held in reset, the hosted transport is never
 * initialised and nothing is associated. Use it to measure the P4 side of this
 * state on its own; the connected state stays the default behaviour.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0 has no equivalent state. The
 * peripheral shutdown is the subset of corep4x_prepare_sleep() that does not
 * disturb the hosted Wi-Fi link (see the comments in power_down_non_wifi()).
 * esp_pm_configure()/WIFI_PS_MAX_MODEM follow
 * components/esp-hosted-mcu/README_light_sleep.md:38-39,56-59 and the
 * host_network_split__power_save example.
 */

#include <cstdio>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_pm.h"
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
#define CONFIG_PDEMO_TEST_ID "wifi_light_sleep"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

/* DFS between 40 MHz and the build maximum, automatic light sleep on. */
#define PDEMO_PM_MIN_FREQ_MHZ 40

#if CONFIG_PDEMO_WIFI_LS_SKIP_WIFI
/* Keeps the chip out of light sleep until the state has been entered, so the
 * contract and the PM readback are still printable. */
static esp_pm_lock_handle_t s_contract_lock = nullptr;
#endif

/* Subset of corep4x_prepare_sleep() that leaves the hosted link alone:
 *   R :1310-1311  backlight 0
 *   R :1359-1412  display off, LCD rail off, MIPI PHY LDO released
 *   R :1280-1298  audio deinit (for_deep_sleep=false: no deep-sleep pin hold)
 *   R :1414-1418  audio PA and audio chip rails off
 *   R :1420-1427  Grove, P4USBC and USBA rails off
 *   R :1483-1487  L3B and M5BUS rails off (PYB-side peripherals only; the
 *                 on-board C6 is not fed from L3B)
 * R :1262-1278 (C6 reset + SDIO high-Z) is deliberately skipped: the Wi-Fi
 * link has to stay up for this state. */
static void power_down_non_wifi(void)
{
    corep4x_display_set_brightness(0);
    corep4x_display_end();
    corep4x_audio_end(false);
    corep4x_set_audio_pa(false);
    corep4x_set_audio_chip_power(false);
    corep4x_set_grove(false);
    corep4x_set_p4usbc(false);
    corep4x_set_usba(false);
    corep4x_set_l3b(false);
    corep4x_set_m5bus(false);
}

/* Channel / RSSI / BSSID before the state contract. The DTIM period is not
 * exposed by esp_wifi; read it from the AP side. */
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

/* Automatic light sleep gates the USB-Serial-JTAG clock, so the console dies the
 * moment esp_pm_configure() enables it. The contract therefore has to be printed
 * (and, when the console is handed back, released) first; this is the actual
 * entry into the measured state. */
static void start_light_sleep(void)
{
    esp_pm_config_t pm_config    = {};
    pm_config.max_freq_mhz       = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
    pm_config.min_freq_mhz       = PDEMO_PM_MIN_FREQ_MHZ;
    pm_config.light_sleep_enable = true;
    esp_err_t ret                = esp_pm_configure(&pm_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_pm_configure failed: %s", esp_err_to_name(ret));
        test_support_fail("pm_configure");
    }
}

/* Read the power-management configuration back. Only useful while the console
 * is still alive, so callers print it before automatic light sleep can start. */
static void log_pm_config(void)
{
    esp_pm_config_t pm_config = {};
    esp_err_t ret             = esp_pm_get_configuration(&pm_config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "PM_CONFIG readback failed: %s", esp_err_to_name(ret));
        return;
    }
    ESP_LOGI(TAG, "PM_CONFIG min=%d max=%d light_sleep=%d", static_cast<int>(pm_config.min_freq_mhz),
             static_cast<int>(pm_config.max_freq_mhz), static_cast<int>(pm_config.light_sleep_enable));
}

#if CONFIG_PDEMO_WIFI_LS_SKIP_WIFI

/* No link, so the companion is held in reset: left alone it keeps running its
 * retained configuration and becomes an uncontrolled load in the window. */
static void hold_companion_in_reset(void)
{
#ifdef CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE
    const gpio_num_t pin = static_cast<gpio_num_t>(CONFIG_ESP_HOSTED_SDIO_GPIO_RESET_SLAVE);
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_set_level(pin, 0);
    ESP_LOGI(TAG, "companion reset asserted (gpio %d)", static_cast<int>(pin));
#else
    ESP_LOGW(TAG, "no companion reset pin configured");
#endif
}

/* State without the connection: same peripheral shutdown and same PM
 * configuration as the connected state, minus the companion and the
 * association.
 *
 * PM is configured here, before the contract, because the readback has to be
 * printed while the console still exists. The NO_LIGHT_SLEEP lock holds the
 * chip awake across the contract and is dropped in run_state(), so what is
 * measured is still the light-sleep state. */
static void enter_state_without_wifi(void)
{
    hold_companion_in_reset();
    power_down_non_wifi();

    if (esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "contract", &s_contract_lock) != ESP_OK) {
        s_contract_lock = nullptr;
    }
    if (s_contract_lock != nullptr) {
        esp_pm_lock_acquire(s_contract_lock);
    }

    start_light_sleep();
    log_pm_config();
}

#endif /* CONFIG_PDEMO_WIFI_LS_SKIP_WIFI */

static void enter_state(void)
{
#if CONFIG_PDEMO_WIFI_LS_SKIP_WIFI
    enter_state_without_wifi();
#else
    if (CONFIG_PDEMO_WIFI_SSID[0] == '\0') {
        test_support_fail("wifi_credentials_missing");
    }

    power_down_non_wifi();

    esp_err_t ret = corep4x_wifi_connect(CONFIG_PDEMO_WIFI_SSID, CONFIG_PDEMO_WIFI_PASSWORD, 60000);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi connect failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_connect");
    }

    ret = esp_wifi_set_ps(WIFI_PS_MAX_MODEM);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_ps failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_set_ps");
    }
    /* The power-save mode is a companion-side setting on this board: the call is
     * forwarded over the hosted RPC. A readback of WIFI_PS_MAX_MODEM therefore
     * shows that the value arrived in the C6, not just in the host-side stub. */
    wifi_ps_type_t ps_readback = WIFI_PS_NONE;
    esp_err_t ps_ret           = esp_wifi_get_ps(&ps_readback);
    if (ps_ret == ESP_OK) {
        ESP_LOGI(TAG, "PS_READBACK type=%d expected=%d", static_cast<int>(ps_readback),
                 static_cast<int>(WIFI_PS_MAX_MODEM));
    } else {
        ESP_LOGW(TAG, "PS_READBACK failed: %s", esp_err_to_name(ps_ret));
    }

    /* Listen interval 3 (units of AP beacon intervals). 0 also resolves to 3
     * in the driver; it is written explicitly so the stored config shows it. */
    wifi_config_t wifi_config = {};
    ret                       = esp_wifi_get_config(WIFI_IF_STA, &wifi_config);
    if (ret == ESP_OK) {
        wifi_config.sta.listen_interval = 3;
        ret                             = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "listen_interval=3 failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_listen_interval");
    }
    /* Same reason as the PS mode: read the stored value back from the C6. */
    wifi_config_t wifi_readback = {};
    ret                         = esp_wifi_get_config(WIFI_IF_STA, &wifi_readback);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "LISTEN_INTERVAL_READBACK %u", static_cast<unsigned>(wifi_readback.sta.listen_interval));
    } else {
        ESP_LOGW(TAG, "LISTEN_INTERVAL_READBACK failed: %s", esp_err_to_name(ret));
    }

    log_ap_info();
    ESP_LOGI(TAG,
             "PS=MAX_MODEM listen_interval=3 cpu_min=40 cpu_max=%d (light sleep starts "
             "after the contract, see start_light_sleep)",
             CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
#endif /* CONFIG_PDEMO_WIFI_LS_SKIP_WIFI */
}

/* State behaviour: idle so the power management framework can sleep. */
static void run_state(void)
{
#if CONFIG_PDEMO_WIFI_LS_SKIP_WIFI
    /* Light sleep was configured before the contract; dropping the lock is what
     * actually lets the chip sleep. */
    if (s_contract_lock != nullptr) {
        esp_pm_lock_release(s_contract_lock);
        esp_pm_lock_delete(s_contract_lock);
        s_contract_lock = nullptr;
    }
#else
    start_light_sleep();
#endif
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
