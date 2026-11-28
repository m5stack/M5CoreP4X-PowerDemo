/*
 * Test support implementation.
 *
 * The console hand-back below is only compiled when
 * CONFIG_TEST_SUPPORT_RELEASE_CONSOLE is enabled. The order matters:
 *
 *   fflush -> mute logging -> redirect stdout/stderr to /dev/null
 *   -> uninstall the console driver -> disable the USB PHY pad
 *   -> gate the USB-Serial-JTAG module clock -> park DM/DP as floating inputs
 *
 * stdout/stderr are redirected before the driver is removed because newlib
 * writes go through the VFS layer: with the module clock gated, a late printf
 * would otherwise poke registers of a peripheral that no longer has a clock.
 */
#include "test_support.h"

#include <stdarg.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#if CONFIG_TEST_SUPPORT_RELEASE_CONSOLE && CONFIG_TEST_SUPPORT_RELEASE_TARGET_USB
#include "driver/usb_serial_jtag.h"
#include "esp_private/periph_ctrl.h"
#include "esp_vfs_null.h"
#include "hal/usb_serial_jtag_ll.h"
#endif

static const char *TAG = "test_support";

void test_support_boot_delay(void)
{
#if CONFIG_TEST_SUPPORT_BOOT_DELAY_MS > 0
    vTaskDelay(pdMS_TO_TICKS(CONFIG_TEST_SUPPORT_BOOT_DELAY_MS));
#endif
}

void test_support_fail(const char *detail)
{
    printf("TEST_FAIL detail=%s\n", (detail != NULL) ? detail : "unspecified");
    fflush(stdout);
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

#if CONFIG_TEST_SUPPORT_RELEASE_CONSOLE

static int silent_vprintf(const char *fmt, va_list ap)
{
    (void)fmt;
    (void)ap;
    return 0;
}

/* Make sure /dev/null exists, then point both standard streams at it. */
static void redirect_stdio_to_null(void)
{
    static bool s_null_registered = false;

    if (!s_null_registered) {
        (void)esp_vfs_null_register();
        s_null_registered = true;
    }
    if (freopen("/dev/null", "w", stdout) == NULL) {
        FILE *sink = fopen("/dev/null", "w");
        if (sink != NULL) {
            stdout = sink;
            stderr = sink;
            return;
        }
    }
    (void)freopen("/dev/null", "w", stderr);
}

static void release_pin(int pin)
{
    if (pin < 0) {
        return;
    }
    /* gpio_reset_pin takes the IO_MUX back to plain GPIO; the direction and
     * pull settings below leave the pin free of external loads. */
    gpio_reset_pin((gpio_num_t)pin);
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode((gpio_num_t)pin, GPIO_FLOATING);
}

static void release_console(void)
{
    /* Flush the contract line first, then go quiet. */
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(100));

    esp_log_set_vprintf(silent_vprintf);
    esp_log_level_set("*", ESP_LOG_NONE);

#if CONFIG_TEST_SUPPORT_RELEASE_TARGET_USB
    /* USB-Serial-JTAG console.
     *
     * Static check of ESP-IDF 6.1: esp_deep_sleep_start() does not touch the
     * USB-Serial-JTAG registers, so gating the module clock is safe on the
     * deep-sleep path there. esp_light_sleep_start() does touch them through
     * esp_hw_support/sleep_console.c (pad backup/restore), but that code
     * re-enables the module clock itself before it runs, so the gate stays
     * consistent as well. */
    redirect_stdio_to_null();
    (void)usb_serial_jtag_driver_uninstall();
    usb_serial_jtag_ll_phy_enable_pad(false);
    PERIPH_RCC_ATOMIC()
    {
        usb_serial_jtag_ll_enable_bus_clock(false);
    }

#if CONFIG_TEST_SUPPORT_RELEASE_DM_GPIO >= 0
    release_pin(CONFIG_TEST_SUPPORT_RELEASE_DM_GPIO);
#endif
#if CONFIG_TEST_SUPPORT_RELEASE_DP_GPIO >= 0
    release_pin(CONFIG_TEST_SUPPORT_RELEASE_DP_GPIO);
#endif
#else
    /* UART console: dropping the driver releases the pins. No driver installed
     * returns an error, which is fine here. */
    (void)uart_driver_delete(UART_NUM_0);

#if CONFIG_TEST_SUPPORT_RELEASE_TX_GPIO >= 0
    release_pin(CONFIG_TEST_SUPPORT_RELEASE_TX_GPIO);
#endif
#if CONFIG_TEST_SUPPORT_RELEASE_RX_GPIO >= 0
    release_pin(CONFIG_TEST_SUPPORT_RELEASE_RX_GPIO);
#endif
#endif /* CONFIG_TEST_SUPPORT_RELEASE_TARGET_USB */
}

#endif /* CONFIG_TEST_SUPPORT_RELEASE_CONSOLE */

void test_support_state_entered(const char *test_id)
{
    ESP_LOGI(TAG, "STATE_ENTERED mode=%s", test_id);

#if CONFIG_TEST_SUPPORT_SLEEP_HOLD_MS > 0
    /* Optional observation window: the contract is already printed, so the
     * host can still attach before the console or the board disappears.
     * It runs before the console is released, otherwise the host would never
     * get the chance to connect. */
    ESP_LOGI(TAG, "SLEEP_HOLD_MS=%d", CONFIG_TEST_SUPPORT_SLEEP_HOLD_MS);
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(CONFIG_TEST_SUPPORT_SLEEP_HOLD_MS));
#endif

#if CONFIG_TEST_SUPPORT_RELEASE_CONSOLE
    release_console();
#else
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(200));
#endif
}
