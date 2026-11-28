/*
 * Single-state project skeleton.
 *
 * Every project in this repository follows the same console contract:
 *   1. TEST_START test_id=<id> reset_reason=<n>
 *   2. BOARD_OK            after the board layer came up
 *   3. TEST_READY          after the state is prepared
 *   4. STATE_ENTERED mode=<id>   must match the tests/<dir> directory name
 *
 * Only three things change from project to project: TEST_ID, the state
 * preparation and the state behaviour.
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

static const char *TAG = "pdemo";

/* Kept in sync with tests/<dir> and CONFIG_PDEMO_TEST_ID. */
#ifndef CONFIG_PDEMO_TEST_ID
#define CONFIG_PDEMO_TEST_ID "template"
#endif
#define TEST_ID CONFIG_PDEMO_TEST_ID

/* State preparation: rails, peripherals and wake sources for this state. */
static void enter_state(void)
{
    /* Example:
     *   corep4x_set_l3b(true);
     *   corep4x_display_begin();
     *   corep4x_display_fill(0xFFFF);
     *   corep4x_display_set_brightness(100);
     */
}

/* State behaviour: keep running, or enter the low-power state. */
static void run_state(void)
{
    /* Low-power states call corep4x_prepare_sleep() and then either
     * corep4x_enter_deep_sleep() or corep4x_shutdown(). */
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

    test_support_state_entered(TEST_ID);

    run_state();
}
