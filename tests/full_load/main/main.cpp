/*
 * full_load - Wi-Fi scanning, display at 100 % brightness and the speaker
 * looping at 100 % volume.
 *
 * Contract order is fixed and must not be reordered:
 *   TEST_START -> BOARD_OK -> TEST_READY -> STATE_ENTERED mode=full_load
 * Everything is prepared before TEST_READY; the load loop never prints.
 *
 * Reference: M5CoreP4X-UserDemo @ cd1e1bd0
 *   main.cpp:88-91, 160-192   audio rails and codec bring-up
 *   main.cpp:170              volume 80 (this item uses 100)
 *   main.cpp:257-278          looping playback example
 *   main.cpp:242              POWER_LCD_BRIGHTNESS = 100
 *   m5_corep4_component.cpp:4059/4064  active scan
 * The full-load item is guarded by CONFIG_PDEMO_FULL_LOAD_ENABLE (default n).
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
#define CONFIG_PDEMO_TEST_ID "full_load"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

/* One blocking active scan with the reference parameters (:4048-4088). */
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
#if !CONFIG_PDEMO_FULL_LOAD_ENABLE
    test_support_fail("safety_gate_disabled");
#endif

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

    /* m5_corep4_component.cpp:4059/4064 active scan. The Wi-Fi link is brought
     * up before the audio path for two reasons:
     *   1. R brings the hosted module up at main.cpp:108, i.e. before the codec
     *      init at :161-165, so this matches the reference order.
     *   2. The C6 SDIO initialisation transient (H_SDIO_DRV card init) lands
     *      ~3 s after the module reset. With the loop already playing at 100 %
     *      volume the amplifier's chime attack overlaps that transient and the
     *      DUT browns out at 3.7 V with the 800 mA supply limit (2026-11-27).
     * Sequenced this way the measured state is unchanged: by TEST_READY both
     * the link and the speaker are up. */
    uint16_t ap_count = 0;
    ret               = corep4x_wifi_scan_once(&ap_count);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "initial scan failed: %s", esp_err_to_name(ret));
        test_support_fail("wifi_scan");
    }

    /* main.cpp:88-91 rails, :160-192 codec, :170 volume (100 here). The
     * loudspeaker load is a continuous 0 dBFS 1 kHz sine generated at run time
     * by modules/corep4x_board (16 kHz / stereo / 32-bit slots = the codec
     * format, 1 s buffer = 1000 whole periods, no seam, PA stays on), not the
     * 4 s decaying startup prompt: that one loops with a fade and ~220 ms of
     * silence per period (audio_playback.cpp:2078-2083) and cannot load the
     * amplifier. */
    ret = corep4x_audio_begin();
    if (ret != ESP_OK) {
        test_support_fail("audio_begin");
    }
    ret = corep4x_audio_set_volume(100.0f);
    if (ret != ESP_OK) {
        test_support_fail("audio_volume");
    }
    ret = corep4x_audio_play_loop();
    if (ret != ESP_OK) {
        test_support_fail("audio_play");
    }
    /* audio_tools enables the PA from a 500 ms delayed task (main.cpp:173). Wait
     * it out before the contract so the "PA power on, SPK_PWR_EN readback=1"
     * line lands in the console log instead of being cut by the console release
     * that follows STATE_ENTERED. The measured state is identical; the extra
     * delay only shifts the contract by 600 ms. */
    vTaskDelay(pdMS_TO_TICKS(600));

    ESP_LOGI(TAG, "FULL_LOAD_READY aps=%u brightness=100 volume=100", static_cast<unsigned>(ap_count));
}

/* State behaviour: back-to-back active scans; audio runs in its own task and
 * the display stays at 100 % with a static white frame. */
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
