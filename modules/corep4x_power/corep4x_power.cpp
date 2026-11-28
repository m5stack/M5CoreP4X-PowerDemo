/*
 * Power-state transitions for the CoreP4X power project.
 *
 * Every step is a port of M5CoreP4X-UserDemo @ cd1e1bd0
 * components/m5_corep4_component/m5_corep4_component.cpp; the `:line` markers
 * give the reference block. Nothing is invented except where a comment says so
 * explicitly.
 */
#include "corep4x_power.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/pmu_ll.h"
#include "m5_corep4_pinmap.h"
#include "soc/soc_caps.h"

static const char *TAG = "corep4x_power";

/* Last PM1 wake source read at boot, printed by corep4x_log_wake_cause(). */
static uint8_t s_pm1_wake_src = 0;

namespace {

/* :77-87 corep4_gpio_set_high_z */
void gpio_high_z(gpio_num_t pin)
{
    if (pin == GPIO_NUM_NC || !GPIO_IS_VALID_GPIO(pin)) {
        return;
    }
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_pullup_dis(pin);
    gpio_pulldown_dis(pin);
}

/* :89-94 corep4_gpio_set_high_z_list */
void gpio_high_z_list(const gpio_num_t *pins, size_t pin_count)
{
    for (size_t i = 0; i < pin_count; ++i) {
        gpio_high_z(pins[i]);
    }
}

/* :163-174 corep4_gpio_output_low */
void gpio_output_low(gpio_num_t pin)
{
    if (pin == GPIO_NUM_NC || !GPIO_IS_VALID_OUTPUT_GPIO(pin)) {
        return;
    }
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
    gpio_pullup_dis(pin);
    gpio_pulldown_dis(pin);
    gpio_set_level(pin, 0);
}

/* :176-184 corep4_set_deep_sleep_hp_pad_hold_all.
 *
 * Only needed on ESP32-P4 rev < 3.0: on those chips a single HP GPIO cannot be
 * held while the digital domain is powered off (DIG-399), so the reference
 * freezes the whole HP pad ring instead. From rev >= 3.0 on, gpio_hold_en()
 * keeps one pad held on its own (soc_caps.h: SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP),
 * and holding every pad costs extra current, so this is compiled out there.
 * This project builds with CONFIG_ESP32P4_REV_MIN_300=y. */
void set_hp_pad_hold_all(bool enable)
{
#if CONFIG_IDF_TARGET_ESP32P4 && !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
    pmu_ll_hp_set_hold_all_hp_pad(&PMU, PMU_MODE_HP_SLEEP, enable);
#else
    (void)enable;
#endif
}

/* :186-208 corep4_hold_sleep_reset_pins */
void hold_sleep_reset_pins()
{
    static const gpio_num_t kSleepResetPins[] = {
        Pin_P4_RMII_RST,
        Pin_P4_WIFI_RESET,
    };

    for (gpio_num_t pin : kSleepResetPins) {
        gpio_output_low(pin);
        esp_err_t ret = gpio_hold_en(pin);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to hold GPIO%d before sleep: %s", static_cast<int>(pin), esp_err_to_name(ret));
        }
    }

#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
    gpio_deep_sleep_hold_en();
#endif

    /* ESP32-P4 rev < 3.0 cannot keep a single HP GPIO held on the low-power
     * path, so the reference uses the PMU HP_SLEEP hold-all to freeze the HP
     * pads there. rev >= 3.0 holds each pad on its own (same soc_caps flag),
     * so the pad-ring hold-all is skipped - see set_hp_pad_hold_all(). */
    if (!SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP) {
        set_hp_pad_hold_all(true);
    }
}

namespace {

/* RX8130 registers written below. Same map as the vendored driver copy
 * (components/otool_esp_component/otool_ic_rx8130) and the Linux driver
 * drivers/rtc/rtc-rx8130.c. */
constexpr uint8_t kRx8130AlarmMin  = 0x17;
constexpr uint8_t kRx8130AlarmHour = 0x18;
constexpr uint8_t kRx8130AlarmWday = 0x19;
constexpr uint8_t kRx8130Ctrl0     = 0x1E;
/* ALMIN/ALHOUR/ALWDAY bit 7 is the AE mask: AE = 1 removes that field from the
 * alarm comparison (Linux rx8130_set_alarm: "Bit 7 of each of the minute, hour,
 * week/day register can be set which will "disable" the register from
 * triggering an alarm"). AE = 0 means the field is compared. */
constexpr uint8_t kRx8130FieldMask = 0x80;
/* CONTROL0 bit 3: alarm interrupt enable (RX8130_BIT_CTRL_AIE). */
constexpr uint8_t kRx8130Ctrl0Aie = 1u << 3;
/* CONTROL0 bit 4: timer interrupt enable (RX8130_BIT_CTRL_TIE). */
constexpr uint8_t kRx8130Ctrl0Tie = 1u << 4;
/* Timer counter (16 bit, low byte first) and the extension/flag registers. */
constexpr uint8_t kRx8130Tcount0 = 0x1A;
constexpr uint8_t kRx8130Tcount1 = 0x1B;
constexpr uint8_t kRx8130Ext     = 0x1C;
constexpr uint8_t kRx8130Flag    = 0x1D;
constexpr uint8_t kRx8130FlagTf  = 1u << 4;
constexpr uint8_t kRx8130ExtTe   = 1u << 4;
/* EXTENSION bits 2:0: count source of the 16-bit timer. */
constexpr uint8_t kRx8130ExtTsel    = 0x07;
constexpr uint8_t kRx8130ExtTsel1Hz = 0x02;

uint8_t dec_to_bcd(uint8_t value)
{
    return static_cast<uint8_t>(((value / 10u) << 4) | (value % 10u));
}

/* Load the 16-bit down counter and start it (TE 0 -> load -> TE 1). */
esp_err_t program_timer(i2c_bus_device_handle_t dev, uint16_t counts)
{
    uint8_t ext   = 0;
    esp_err_t ret = i2c_bus_read_byte(dev, kRx8130Ext, &ext);
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(dev, kRx8130Ext, ext & ~kRx8130ExtTe);
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(dev, kRx8130Tcount0, counts & 0xFFu);
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(dev, kRx8130Tcount1, (counts >> 8) & 0xFFu);
    }
    if (ret != ESP_OK) {
        return ret;
    }
    ext = static_cast<uint8_t>((ext & ~kRx8130ExtTsel) | kRx8130ExtTsel1Hz);
    return i2c_bus_write_byte(dev, kRx8130Ext, ext | kRx8130ExtTe);
}

}  // namespace

/* :1432-1451 RX8130 arming. The reference only implements the timer IRQ; the
 * alarm mode is the one deliberate difference in this block.
 *
 * The alarm is programmed through the I2C device rather than with
 * rx8130_tools::setAlarmIrq(): that API ignores its `time` argument and writes
 * 0x80 (AE mask) into all three alarm registers, i.e. "compare no field". The
 * chip then raises the alarm interrupt on every minute update, so every
 * requested period degenerated into a 60 s minute-boundary wake (measured:
 * wake-to-wake 60 s with 120 s requested). The driver copy is read-only for
 * this project, hence the register writes here.
 *
 * "Already init" guard: every RX8130 call below writes through the I2C handle
 * captured by rx8130_tools::init(), so arming an RX8130 that was never brought
 * up writes into an empty handle. The reference never hits that case because
 * test_low_power_sleep() initialises the chip inline right before touching the
 * IRQ registers (:6491-6503) and only logs an error when that fails (:6501).
 * The same is done here: initialise on demand; a board without an answering
 * RTC only logs a WARN when no RTC wake is requested and returns an error when
 * one is. */
esp_err_t rtc_arm(corep4x_rtc_mode mode, uint32_t seconds)
{
    if (!corep4x_rtc_is_ready()) {
        esp_err_t init_ret = corep4x_rtc_begin();
        if (init_ret != ESP_OK) {
            if (mode == COREP4X_RTC_NONE) {
                ESP_LOGW(TAG, "RX8130 init failed (%s); no RTC wake requested, continuing", esp_err_to_name(init_ret));
                return ESP_OK;
            }
            ESP_LOGE(TAG, "RX8130 init failed (%s); the %s wake source cannot be armed", esp_err_to_name(init_ret),
                     (mode == COREP4X_RTC_ALARM) ? "alarm" : "timer");
            return init_ret;
        }
    }

    /* Disarm both interrupt sources before arming the requested one. AIE/TIE
     * live in CONTROL0 and the RX8130 keeps them on the coin cell, so they
     * survive deep sleep, a full power cycle and a re-flash, while
     * clearIrqFlags() only clears FLAG. Without this, a minute alarm armed by
     * an earlier run keeps waking the chip even when this boot asks for the
     * 16-bit timer alone - that is why both RTC items showed a 60 s period
     * although the firmware had armed 120 s. */
    corep4x_rtc().disableIrq();
    corep4x_rtc().clearIrqFlags();

    if (mode == COREP4X_RTC_NONE) {
        ESP_LOGI(TAG, "RX8130 IRQ disabled and flags cleared");
        return ESP_OK;
    }

    uint32_t effective              = (seconds == 0) ? 10u : seconds;
    i2c_bus_device_handle_t rtc_dev = corep4x_rtc_device();
    if (rtc_dev == nullptr) {
        ESP_LOGE(TAG, "No I2C handle for the RX8130; the wake source cannot be armed");
        return ESP_FAIL;
    }

    if (mode == COREP4X_RTC_TIMER) {
        /* The 16-bit down counter runs on the EXTENSION(0x1C) TSEL source.
         * rx8130_tools::setTimerIrq() leaves it at 0b010 and the Linux driver
         * labels that 1 Hz, but a 120-count arm on this board produced no wake
         * within 210 s, so a 1-count self test decides which source is really
         * selected before the state relies on it: 1 Hz expires within a second,
         * the 1/60 Hz option needs 60 s and is indistinguishable from "not
         * running" here. The test runs before the measurement window starts and
         * picks the count unit. */
        esp_err_t ret = program_timer(rtc_dev, 1);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "RX8130 timer self test failed (%s)", esp_err_to_name(ret));
            return ret;
        }
        bool fast_source = false;
        for (int i = 0; i < 70 && !fast_source; ++i) {
            vTaskDelay(pdMS_TO_TICKS(50));
            uint8_t flag = 0;
            if (i2c_bus_read_byte(rtc_dev, kRx8130Flag, &flag) == ESP_OK && (flag & kRx8130FlagTf) != 0) {
                fast_source = true;
            }
        }
        corep4x_rtc().clearIrqFlags();
        const uint32_t unit_s = fast_source ? 1u : 60u;
        uint32_t counts       = (effective + unit_s - 1u) / unit_s;
        if (counts > 0xFFFFu) {
            counts = 0xFFFFu;
        }
        ret           = program_timer(rtc_dev, static_cast<uint16_t>(counts));
        uint8_t ctrl0 = 0;
        if (ret == ESP_OK) {
            ret = i2c_bus_read_byte(rtc_dev, kRx8130Ctrl0, &ctrl0);
        }
        if (ret == ESP_OK) {
            ret = i2c_bus_write_byte(rtc_dev, kRx8130Ctrl0, ctrl0 | kRx8130Ctrl0Tie);
        }
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "RX8130 timer IRQ arm failed (%s)", esp_err_to_name(ret));
            return ret;
        }
        ESP_LOGI(TAG, "RX8130 timer IRQ armed: %u counts x %u s = %u s", static_cast<unsigned>(counts),
                 static_cast<unsigned>(unit_s), static_cast<unsigned>(counts * unit_s));
        return ESP_OK;
    }

    /* Alarm: the chip compares MIN/HOUR/week-day only - there is no seconds
     * field ("Hardware alarm precision is 1 minute", Linux rx8130_read_alarm),
     * so a wake can only land on a whole minute. The requested period is
     * therefore rounded up to whole minutes and armed as "current minute + N".
     * Each wake lands on a minute boundary, so the wake-to-wake period stays
     * 60*N s instead of drifting with the boot phase; it assumes the awake
     * phase (boot delay + observation hold) is shorter than one minute. */
    const uint32_t minutes_ahead = (effective + 59u) / 60u;
    struct tm now                = {};
    corep4x_rtc().getTime(&now);
    const uint8_t target_minute = static_cast<uint8_t>((now.tm_min + minutes_ahead) % 60u);

    uint8_t ctrl0 = 0;
    esp_err_t ret = i2c_bus_read_byte(rtc_dev, kRx8130Ctrl0, &ctrl0);
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(rtc_dev, kRx8130Ctrl0, ctrl0 & ~kRx8130Ctrl0Aie);
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(rtc_dev, kRx8130AlarmMin, dec_to_bcd(target_minute));
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(rtc_dev, kRx8130AlarmHour, kRx8130FieldMask);
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(rtc_dev, kRx8130AlarmWday, kRx8130FieldMask);
    }
    if (ret == ESP_OK) {
        ret = i2c_bus_write_byte(rtc_dev, kRx8130Ctrl0, ctrl0 | kRx8130Ctrl0Aie);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "RX8130 alarm register write failed (%s)", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "RX8130 alarm IRQ armed for minute %02u (+%u min, minute aligned)", target_minute, minutes_ahead);
    return ESP_OK;
}

/* IMU convergence for the shutdown paths. R runs imu_prepare_for_sleep() as
 * step 1 of sleep_before_work (:1231 -> :4494-4568) and removes L3B only in
 * step 12 (:1483-1487). The order is load bearing here: the lazy init inside
 * corep4x_imu_prepare_sleep() calls corep4x_imu_begin(), which re-enables L3B
 * (corep4x_board.cpp:722), so the whole IMU step has to happen while the rail
 * is still up.
 *
 * cfg.imu == false is the "park at ODR = 0" case of :6477-6488
 * prepare_for_sleep(false). R can only park a sensor that another path already
 * initialised and just logs a WARN otherwise (:6486-6487); here the sensor is
 * brought up first so the write really happens. A sensor that does not answer
 * is a WARN, never a failure - the board still has to power down. */
esp_err_t imu_converge_for_shutdown(const corep4x_wake_cfg &cfg)
{
    if (cfg.imu) {
        /* :4520-4526 the any-motion interrupt stays armed at cfg.imu_odr_hz */
        return corep4x_imu_prepare_sleep(true, cfg.imu_odr_hz);
    }

    if (!corep4x_imu_is_ready()) {
        /* Any valid rate works because the sensor is suspended at ODR = 0
         * right after; 52 Hz is the rate every IMU item of this project uses. */
        esp_err_t begin_ret = corep4x_imu_begin(52, false);
        if (begin_ret != ESP_OK) {
            ESP_LOGW(TAG,
                     "IMU not reachable (%s); the ODR = 0 convergence is skipped, "
                     "PM1 GPIO0 is still released",
                     esp_err_to_name(begin_ret));
        }
    }
    /* Parks the sensor when it is up and always releases PM1 GPIO0 (:4552-4563). */
    return corep4x_imu_prepare_sleep(false, 0);
}

}  // namespace

esp_err_t corep4x_prepare_sleep(const corep4x_wake_cfg &cfg)
{
    ESP_LOGI(TAG, "=== sleep preparation start ===");

    /* 1. IMU (:1231 -> :4494-4568). The LVGL demo task stop (:1226-1229) is
     *    N/A: this layer has no LVGL. */
    esp_err_t imu_ret = corep4x_imu_prepare_sleep(cfg.imu, cfg.imu_odr_hz);
    if (imu_ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU sleep preparation reported %s", esp_err_to_name(imu_ret));
    }

    /* 2. Ethernet (:1237-1260). The reference deinits its PHY driver first;
     *    this project never initialises Ethernet, so only the pin convergence
     *    is ported. */
    gpio_output_low(static_cast<gpio_num_t>(Pin_P4_RMII_RST));
    static const gpio_num_t kEthernetSleepPins[] = {
        Pin_P4_RMII_CLK,  Pin_P4_RMII_MDC,  Pin_P4_RMII_MDIO, Pin_P4_RMII_TXEN, Pin_P4_RMII_TXD0,
        Pin_P4_RMII_TXD1, Pin_P4_RMII_RXDV, Pin_P4_RMII_RXD0, Pin_P4_RMII_RXD1,
    };
    gpio_high_z_list(kEthernetSleepPins, sizeof(kEthernetSleepPins) / sizeof(kEthernetSleepPins[0]));

    /* 3. ESP32-C6 (:1262-1278). RESET low first so the C6 stops driving the
     *    shared I2C lines, then WAKE and the SDIO lines float. */
    gpio_output_low(static_cast<gpio_num_t>(Pin_P4_WIFI_RESET));
    gpio_high_z(static_cast<gpio_num_t>(Pin_P4_WIFI_WAKE));
    static const gpio_num_t kWifiSleepPins[] = {
        Pin_P4_WIFI_SD2_CLK, Pin_P4_WIFI_SD2_CMD, Pin_P4_WIFI_SD2_D0,
        Pin_P4_WIFI_SD2_D1,  Pin_P4_WIFI_SD2_D2,  Pin_P4_WIFI_SD2_D3,
    };
    gpio_high_z_list(kWifiSleepPins, sizeof(kWifiSleepPins) / sizeof(kWifiSleepPins[0]));

    /* 4. Audio (:1280-1298): codecs down, then the I2S pins float. */
    corep4x_audio_end(true);
    static const gpio_num_t kAudioSleepPins[] = {
        Pin_P4_I2S_BCLK_PIN,     Pin_P4_I2S_MCLK_PIN,    Pin_P4_I2S_DATA_IN_PIN,
        Pin_P4_I2S_DATA_OUT_PIN, Pin_P4_I2S_DATA_WS_PIN,
    };
    gpio_high_z_list(kAudioSleepPins, sizeof(kAudioSleepPins) / sizeof(kAudioSleepPins[0]));

    /* 5. SD convergence (:1300-1307 and :106-161). This project does not mount
     *    an SD card, so the card driver step is N/A; the pin and card-detect
     *    handling is ported because it leaks current through the PYB pull-up. */
    static const gpio_num_t kSdSleepPins[] = {
        Pin_P4_SD_MMC_CMD,  Pin_P4_SD_MMC_CLK,  Pin_P4_SD_MMC_D0,  Pin_P4_SD_SPI_CS,
        Pin_P4_SD_SPI_MOSI, Pin_P4_SD_SPI_MISO, Pin_P4_SD_SPI_CLK,
    };
    gpio_high_z_list(kSdSleepPins, sizeof(kSdSleepPins) / sizeof(kSdSleepPins[0]));
    corep4x_ioe().detachInterrupt(Pin_PYB_SD_DECT);
    corep4x_ioe().clearInterrupt();
    corep4x_ioe().pinMode(Pin_PYB_SD_DECT, INPUT);
    corep4x_ioe().setPullMode(Pin_PYB_SD_DECT, M5IOE1_PULL_NONE);

    /* 6. Backlight to 0 before the panel is removed (:1310-1311). */
    corep4x_display_set_brightness(0);

    /* 7. Touch (:1338-1357): only when the touch line is not a wake source. */
    if (!cfg.touch) {
        corep4x_touch_power_down();
    }

    /* 8. LCD off, panel/DBI/DSI teardown, LCD power off, PHY LDO release
     *    (:1359-1412). */
    corep4x_display_end();

    /* 9. Rails that are not needed any more (:1414-1427). */
    corep4x_set_audio_pa(false);
    corep4x_set_audio_chip_power(false);
    corep4x_set_grove(false);
    corep4x_set_p4usbc(false);
    corep4x_set_usba(false);

    /* 9b. Charging off while the board sleeps: PM1 PWR_CFG bit0 (CHG_EN). The
     *     bit is kept in the PM1 and survives the P4 reset, so the wake/restart
     *     path has to turn it back on in corep4x_board_begin(). PYG1_CHG_PROG is
     *     left as a high-impedance input by the PM1 pin table below, i.e. the
     *     180 mA setting stays defined by R76 100K. */
    corep4x_set_charge_enable(false);

    /* 10. RX8130 timer or alarm arming (:1432-1451). Same "already init" guard
     *     as the shutdown path: rtc_arm() initialises the chip when needed
     *     (:6491-6503). A missing RTC is logged and the remaining steps still
     *     run, exactly like the reference which only reports the failure. */
    esp_err_t rtc_ret = rtc_arm(cfg.rtc, cfg.rtc_seconds);
    if (rtc_ret != ESP_OK) {
        ESP_LOGE(TAG, "RX8130 arming failed (%s); continuing the sleep preparation", esp_err_to_name(rtc_ret));
    }

    /* 11. Touch sleep (:1468-1477) already happened in step 7, which matches
     *     the reference bookkeeping through `touch_sleep_handled`. When touch
     *     wake is requested the controller stays awake. */

    /* 12. Finally the rails that carry the I2C peripherals (:1483-1487). */
    corep4x_set_l3b(false);
    corep4x_set_m5bus(false);

    /* 12b. Park the pads of the two chips that run from the always-on 3V3_L2
     *      rail (M5IOE1, M5PM1). Nothing more has to be switched off, and both
     *      are programmed over I2C, so this is the last I2C traffic of the
     *      sleep path before the I2C idle timer below. The P4 pads are parked
     *      later, in corep4x_enter_deep_sleep(), because that is where the I2C
     *      lines get released. */
    esp_err_t pins_ret = corep4x_sleep_pins_apply(cfg, COREP4X_SLEEP_PIN_GROUP_IOE | COREP4X_SLEEP_PIN_GROUP_PM1);
    if (pins_ret != ESP_OK) {
        ESP_LOGW(TAG, "sleep pin configuration reported %s", esp_err_to_name(pins_ret));
    }

    /* 13. Let the devices settle, then set the PM1/PYB I2C sleep timers
     *     (:1489-1497). */
    vTaskDelay(pdMS_TO_TICKS(100));
    corep4x_pm1().setI2cSleepTime(3);
    corep4x_ioe().setI2cSleepTime(3);

    ESP_LOGI(TAG, "=== sleep preparation done ===");
    return ESP_OK;
}

void corep4x_enter_deep_sleep(const corep4x_wake_cfg &cfg)
{
    ESP_LOGI(TAG, "entering deep sleep (rtc=%d touch=%d imu=%d)", static_cast<int>(cfg.rtc), cfg.touch ? 1 : 0,
             cfg.imu ? 1 : 0);

    /* 1. EXT1 mask (:1106-1127): PM1 IRQ carries the button, RTC and IMU wake,
     *    the touch controller drives GPIO1 directly. */
    uint64_t wakeup_gpio_mask = 0;
    wakeup_gpio_mask |= (1ULL << Pin_P4_PMIC_IRQ);
    if (cfg.touch) {
        wakeup_gpio_mask |= (1ULL << Pin_P4_TP_INT);
    }
    esp_err_t ret = esp_sleep_enable_ext1_wakeup(wakeup_gpio_mask, ESP_EXT1_WAKEUP_ANY_LOW);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to enable EXT1 wakeup: %s", esp_err_to_name(ret));
    }

    /* 2. PM1 GPIO0 = IMU interrupt (:1131-1137) */
    if (cfg.imu) {
        corep4x_pm1().gpioSetWakeEnable(PYG0_IMU_INT, true);
        corep4x_pm1().gpioSetWakeEdge(PYG0_IMU_INT, M5PM1_GPIO_WAKE_FALLING);
    } else {
        corep4x_pm1().gpioSetWakeEnable(PYG0_IMU_INT, false);
    }

    /* 3. PM1 timer is cleared; RTC wake goes through RX8130 on PM1 GPIO4
     *    (:1139-1152). */
    corep4x_pm1().timerClear();
    corep4x_pm1().gpioSetMode(PYG4_RTC_INT, M5PM1_GPIO_MODE_INPUT);
    corep4x_pm1().gpioSetPull(PYG4_RTC_INT, M5PM1_GPIO_PULL_UP);
    if (cfg.rtc != COREP4X_RTC_NONE) {
        corep4x_pm1().gpioSetWakeEnable(PYG4_RTC_INT, true);
        corep4x_pm1().gpioSetWakeEdge(PYG4_RTC_INT, M5PM1_GPIO_WAKE_FALLING);
    } else {
        corep4x_pm1().gpioSetWakeEnable(PYG4_RTC_INT, false);
    }

    /* 4. PM1 IRQ mask convergence (:1162-1181) */
    corep4x_pm1().irqSetGpioMaskAll(M5PM1_IRQ_MASK_ENABLE);
    if (cfg.imu) {
        corep4x_pm1().irqSetGpioMask(M5PM1_IRQ_GPIO0, M5PM1_IRQ_MASK_DISABLE);
    }
    if (cfg.rtc != COREP4X_RTC_NONE) {
        corep4x_pm1().irqSetGpioMask(M5PM1_IRQ_GPIO4, M5PM1_IRQ_MASK_DISABLE);
    }
    corep4x_pm1().irqSetSysMaskAll(M5PM1_IRQ_MASK_ENABLE);
    corep4x_pm1().irqSetBtnMaskAll(M5PM1_IRQ_MASK_DISABLE);

    /* 5. Clear pending flags and let the open-drain IRQ line rise (:1183-1188) */
    corep4x_pm1().irqClearGpioAll();
    corep4x_pm1().irqClearSysAll();
    corep4x_pm1().irqClearBtnAll();
    vTaskDelay(pdMS_TO_TICKS(20));

    /* 6. Release I2C and the touch/rtc line (:1194-1205) */
    gpio_high_z(static_cast<gpio_num_t>(Pin_COREP4_INTERNAL_I2C_SCL));
    gpio_high_z(static_cast<gpio_num_t>(Pin_COREP4_INTERNAL_I2C_SDA));
    gpio_num_t tp_int = static_cast<gpio_num_t>(Pin_P4_TP_INT);
    if (!cfg.touch) {
        gpio_high_z(tp_int);
    } else {
        /* The CST3XX INT is an active-low open-drain output and needs a pull-up
         * that survives deep sleep, so the LP pull-up is frozen here. */
        rtc_gpio_pulldown_dis(tp_int);
        rtc_gpio_pullup_en(tp_int);
    }

    /* 7. Park the P4 pads, then hold the PHY/C6 reset lines (:1207-1208).
     *
     * The P4 table runs here and not in corep4x_prepare_sleep() because the I2C
     * release above already reset GPIO9/GPIO11; parking them afterwards is what
     * makes the internal-I2C pull-up stick. hold_sleep_reset_pins() runs last
     * because it also commits the pad holds on chips that need the global
     * deep-sleep hold.
     *
     * The P4_MISC group is a separate call: it owns the four always-connected
     * pads (IR RX/TX, Grove I2C) and the internal I2C pair, which the full P4
     * group deliberately excludes because enabling all rows measured +44.2 uA. */
    esp_err_t pins_ret = corep4x_sleep_pins_apply(cfg, COREP4X_SLEEP_PIN_GROUP_P4);
    if (pins_ret != ESP_OK) {
        ESP_LOGW(TAG, "P4 sleep pin configuration reported %s", esp_err_to_name(pins_ret));
    }
    pins_ret = corep4x_sleep_pins_apply(cfg, COREP4X_SLEEP_PIN_GROUP_P4_MISC);
    if (pins_ret != ESP_OK) {
        ESP_LOGW(TAG, "P4_MISC sleep pin configuration reported %s", esp_err_to_name(pins_ret));
    }
    hold_sleep_reset_pins();

    /* 8. :1209 */
    esp_deep_sleep_start();

    /* esp_deep_sleep_start() does not return. */
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void corep4x_shutdown(bool ldo_hold, const corep4x_wake_cfg &cfg)
{
    ESP_LOGI(TAG, "shutdown requested (ldo_hold=%d)", ldo_hold ? 1 : 0);

    /* Wake wiring first, same registers as the deep-sleep path:
     * PM1 GPIO0 for the IMU (:1131-1137), PM1 GPIO4 for the RX8130
     * (:1139-1152). */
    if (cfg.imu) {
        corep4x_pm1().gpioSetWakeEnable(PYG0_IMU_INT, true);
        corep4x_pm1().gpioSetWakeEdge(PYG0_IMU_INT, M5PM1_GPIO_WAKE_FALLING);
    } else {
        corep4x_pm1().gpioSetWakeEnable(PYG0_IMU_INT, false);
    }
    corep4x_pm1().timerClear();
    corep4x_pm1().gpioSetMode(PYG4_RTC_INT, M5PM1_GPIO_MODE_INPUT);
    corep4x_pm1().gpioSetPull(PYG4_RTC_INT, M5PM1_GPIO_PULL_UP);
    if (cfg.rtc != COREP4X_RTC_NONE) {
        corep4x_pm1().gpioSetWakeEnable(PYG4_RTC_INT, true);
        corep4x_pm1().gpioSetWakeEdge(PYG4_RTC_INT, M5PM1_GPIO_WAKE_FALLING);
    } else {
        corep4x_pm1().gpioSetWakeEnable(PYG4_RTC_INT, false);
    }

    /* Step 1 of sleep_before_work: IMU convergence (:1231 -> :4494-4568), which
     * also covers the ODR = 0 park of :6477-6488 when no motion wake is
     * configured. This has to stay before the L3B removal below, otherwise the
     * lazy init re-powers the rail (corep4x_board.cpp:722) in a state that is
     * supposed to have L3B off. */
    esp_err_t imu_ret = imu_converge_for_shutdown(cfg);
    if (imu_ret != ESP_OK) {
        ESP_LOGW(TAG, "IMU shutdown preparation reported %s", esp_err_to_name(imu_ret));
    }

    /* RTC arming is step 10 of sleep_before_work (:1432-1451), still before the
     * rails go away; rtc_arm() also brings the RX8130 up when the caller did not
     * (:6491-6503). A missing RTC only kills the RTC wake source: this function
     * is [[noreturn]] and the board still has to power down. */
    esp_err_t rtc_ret = rtc_arm(cfg.rtc, cfg.rtc_seconds);
    if (rtc_ret != ESP_OK) {
        ESP_LOGE(TAG, "RX8130 arming failed (%s); shutting down without an RTC wake source", esp_err_to_name(rtc_ret));
    }

    /* Charging is stopped and every L3B branch is removed before the board
     * loses power (workspace state project.json, items l0_shutdown/l1_standby;
     * step 12 of sleep_before_work :1483-1487). Nothing below this point may
     * call a function that re-enables L3B. */
    corep4x_set_charge_enable(false);
    corep4x_set_l3b(false);

    /* LDO handling (M5PM1.h:1852 setLdoEnable / :1472 ldoSetPowerHold /
     * :1482 ldoGetPowerHold). */
    if (ldo_hold) {
        corep4x_pm1().setLdoEnable(true);
        corep4x_pm1().ldoSetPowerHold(true);
        bool hold_readback = false;
        if (corep4x_pm1().ldoGetPowerHold(&hold_readback) == M5PM1_OK) {
            ESP_LOGI(TAG, "LDO power hold readback: %d", hold_readback ? 1 : 0);
        } else {
            ESP_LOGW(TAG, "Failed to read back the LDO power hold state");
        }
    } else {
        corep4x_pm1().ldoSetPowerHold(false);
    }
    corep4x_ldo_hold_report("shutdown");

    /* M5PM1.h:2356 shutdown() */
    m5pm1_err_t shutdown_ret = corep4x_pm1().shutdown();
    ESP_LOGE(TAG, "PM1 shutdown returned %d; the board did not power off", shutdown_ret);

    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void corep4x_ldo_hold_report(const char *when)
{
    uint8_t pwr_cfg            = 0;
    bool hold                  = false;
    const esp_err_t cfg_ret    = corep4x_pm1().getPowerConfig(&pwr_cfg);
    const m5pm1_err_t hold_ret = corep4x_pm1().ldoGetPowerHold(&hold);
    /* -1 marks a register that could not be read; the readable ones keep their
     * numeric meaning so the line stays greppable. */
    const int ldo_en     = (cfg_ret == M5PM1_OK) ? ((pwr_cfg & M5PM1_PWR_CFG_LDO_EN) ? 1 : 0) : -1;
    const int hold_state = (hold_ret == M5PM1_OK) ? (hold ? 1 : 0) : -1;
    ESP_LOGI(TAG, "LDO state (%s): PWR_CFG=0x%02x LDO_EN=%d HOLD=%d", when ? when : "?", static_cast<unsigned>(pwr_cfg),
             ldo_en, hold_state);
}

void corep4x_log_wake_cause()
{
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    const char *cause_name         = "power_on";
    switch (cause) {
        case ESP_SLEEP_WAKEUP_UNDEFINED:
            cause_name = "power_on";
            break;
        case ESP_SLEEP_WAKEUP_EXT1:
            cause_name = "ext1";
            break;
        case ESP_SLEEP_WAKEUP_GPIO:
            cause_name = "gpio";
            break;
        case ESP_SLEEP_WAKEUP_TIMER:
            cause_name = "timer";
            break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            cause_name = "touch";
            break;
        case ESP_SLEEP_WAKEUP_ULP:
            cause_name = "ulp";
            break;
        case ESP_SLEEP_WAKEUP_UART0:
        case ESP_SLEEP_WAKEUP_UART1:
        case ESP_SLEEP_WAKEUP_UART2:
            cause_name = "uart";
            break;
        default:
            cause_name = "other";
            break;
    }

    uint64_t ext1_mask = 0;
    if (cause == ESP_SLEEP_WAKEUP_EXT1) {
        ext1_mask = esp_sleep_get_ext1_wakeup_status();
    }
    ESP_LOGI(TAG, "WAKE_EVENT cause=%s ext1_mask=0x%llx", cause_name, static_cast<unsigned long long>(ext1_mask));

    /* PM1 keeps the wake source of the last power-down; reading it clears the
     * register (:3253-3336 does the same during board bring-up). */
    uint8_t wake_src = 0;
    if (corep4x_pm1().getWakeSource(&wake_src, M5PM1_CLEAN_ALL) == M5PM1_OK) {
        s_pm1_wake_src = wake_src;
        ESP_LOGI(TAG, "WAKE_EVENT pm1_source=0x%02x reset_reason=%d", s_pm1_wake_src,
                 static_cast<int>(esp_reset_reason()));
    }
}
