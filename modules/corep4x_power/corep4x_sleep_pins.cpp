/*
 * Deep-sleep pin state table for the CoreP4X board.
 *
 * Purpose: while the board sits in L2 deep sleep no pin may be left floating.
 * Every pad of the three always-powered chips (ESP32-P4, M5IOE1, M5PM1) gets a
 * defined level, and the direction of the drive has to match the downstream
 * device plus the board bias - driving against a board pull-up/pull-down costs
 * current, driving with it costs nothing.
 *
 * Reference implementation and the rules this table follows:
 *   P481-BasicS31 (ESP32-S31 + M5PM1 + M5IOE1)
 *     components/board/board.cpp:872-1026     board_l2_drive_pin / pull / bias
 *     components/board/board.cpp:660-739      board_ioe1_drive_rail_off
 *     components/test_modules/mod_lowpower.cpp:329-464  park_unpowered_io
 *     components/test_modules/mod_lowpower.cpp:1149-1203 pm1_l2_tighten
 *   Board network and bias: taken from the board schematic ([SCH] CoreP4 V0.7).
 *   (extracted from [SCH]_CoreP4V0.7_2026_04_09_09_31_41.pdf).
 *
 * Rules applied here, in order of precedence:
 *   1. Drive by default; the level follows the board bias so the current is 0.
 *   2. No board bias: follow the downstream device's off/reset level.
 *   3. Downstream device unpowered: drive low (0 V cannot back-feed through the
 *      device's ESD diodes; driving high can).
 *   4. Wake inputs stay inputs and rest on their non-triggering level:
 *      P4 GPIO0 (PM1 IRQ, EXT1), P4 GPIO1 (touch INT, EXT1 when armed),
 *      PM1 GPIO0 (IMU INT), PM1 GPIO4 (RTC INT).
 *   5. A node whose level is already fixed by a resistor on the board is not
 *      driven against that resistor: input plus a pull in the same direction.
 *   6. A line that only ever pulls down (open-drain interrupt output) is held
 *      high by a push-pull driver so it cannot float, but the downstream part
 *      has to be in open-drain mode first, otherwise its push-pull low would
 *      fight that driver.
 *   7. An unconnected pad, or one whose board bias is already fixed, is left
 *      as a high-impedance input with no internal pull.
 *
 * The USJ console pins (P4 GPIO24/25) are deliberately absent: the console
 * release path owns them, and the PC side terminates them with 15 kOhm to GND,
 * so driving them high would inject ~220 uA. Their conclusion is recorded in
 * the pin table only.
 */
#include "corep4x_power.hpp"

#include <cstdint>

#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "m5_corep4_pinmap.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"

static const char *TAG = "corep4x_sleep_pins";

namespace {

/* ------------------------------------------------------------------------- */
/* ESP32-P4 pins                                                             */
/* ------------------------------------------------------------------------- */

enum pin_action : uint8_t {
    PIN_DRIVE_LOW = 0,
    PIN_DRIVE_HIGH,
    PIN_INPUT_PULLUP,
    PIN_INPUT_PULLDOWN,
};

struct p4_sleep_pin {
    gpio_num_t pin;
    pin_action action;
    const char *net;
};

/* One row per P4 pad that has a downstream device on this board. Pads that are
 * only broken out on the M5_BUS header are not listed: nothing is attached to
 * them, the board puts no bias on them, and driving them would fight whatever
 * a carrier board connects there. */
const p4_sleep_pin kP4Pins[] = {
    /* Audio I2S to ES8311/ES7210. Both codecs sit on AU_VBUS_L3, which is off
     * (PYB_AU_PWR_EN low), so every line is driven low. No board pull. */
    {Pin_P4_I2S_MCLK_PIN, PIN_DRIVE_LOW, "LPG2_MCLK"},
    {Pin_P4_I2S_DATA_IN_PIN, PIN_DRIVE_LOW, "LPG3_DSIN"},
    {Pin_P4_I2S_DATA_WS_PIN, PIN_DRIVE_LOW, "LPG4_LRCK"},
    {Pin_P4_I2S_DATA_OUT_PIN, PIN_DRIVE_LOW, "LPG5_DOUT"},
    {Pin_P4_I2S_BCLK_PIN, PIN_DRIVE_LOW, "LPG6_SCK"},

    /* microSD in SPI mode. TF_PWR is P4_3V3_L3B through R71 0R, i.e. 0 V in L2,
     * and CS/CMD/DAT0-2 carry 4.7K pull-ups (R43/R44/R45/R47/R48) to that dead
     * rail. The bias is therefore low: driving low is free, driving high would
     * sink 3.3 V / 4.7K = ~700 uA per line. */
    {Pin_P4_SD_SPI_MOSI, PIN_DRIVE_LOW, "LPG7_MOSI/TF_CMD"},
    {Pin_P4_SD_SPI_MISO, PIN_DRIVE_LOW, "LPG8_MISO/TF_DAT0"},
    {Pin_P4_SD_SPI_CLK, PIN_DRIVE_LOW, "LPG10_SPI_CLK"},
    {Pin_P4_SD_SPI_CS, PIN_DRIVE_LOW, "G50_ADC2_TF_CS"},

    /* IR. IR_3V3 comes from P4_3V3_L3B through R74 0R, so the LED and the
     * receiver are unpowered; R9 100K pulls G13_IR_IN to that 0 V rail. */
    {Pin_P4_IR_RX, PIN_DRIVE_LOW, "G13_IR_IN"},
    {Pin_P4_IR_TX, PIN_DRIVE_LOW, "G49_ADC2_IR_OUT"},

    /* External (Grove) I2C. The Grove 5 V rail is off; only 51R series
     * resistors sit on these nets, so the bias is low. */
    {Pin_COREP4_EXTERNAL_I2C_SCL, PIN_DRIVE_LOW, "G16_Grove_SCL"},
    {Pin_COREP4_EXTERNAL_I2C_SDA, PIN_DRIVE_LOW, "G18_Grove_SDA"},

    /* RMII to the IP101GRI PHY. PHY_3V3 is P4_3V3_L3B through R104 0R, i.e.
     * off. The strapping resistors on that side (R15 1.5K on MDIO, R42 10K on
     * RESET) pull towards the dead PHY rail, so the bias is low - driving high
     * would sink 3.3 V / 1.5K = 2.2 mA on MDIO.
     *
     * TXD1 is the exception: it reaches the PHY through U21 (SN74LVC1T45) whose
     * A side is unpowered. Measured bias on this pad is a stable high
     * (111 over 6 ms, no C6 fitted), so driving it low sank current through
     * whatever holds the node high. Following the bias with an input pull-up
     * costs nothing and does not drive into the unpowered buffer. */
    {Pin_P4_RMII_RXDV, PIN_DRIVE_LOW, "G28_RMII_RXDV"},
    {Pin_P4_RMII_RXD0, PIN_DRIVE_LOW, "G29_RMII_RXD0"},
    {Pin_P4_RMII_RXD1, PIN_DRIVE_LOW, "G30_RMII_RXD1"},
    {Pin_P4_RMII_MDC, PIN_DRIVE_LOW, "G31_RMII_MDC"},
    {Pin_P4_RMII_CLK, PIN_DRIVE_LOW, "G32_RMII_CLK"},
    {Pin_P4_RMII_TXEN, PIN_DRIVE_LOW, "G33_RMII_TXEN"},
    {Pin_P4_RMII_TXD1, PIN_INPUT_PULLUP, "G35_BOOT_RMII_TXD1"},
    {Pin_P4_RMII_MDIO, PIN_DRIVE_LOW, "G36_RMII_MDIO"},
    {Pin_P4_RMII_TXD0, PIN_DRIVE_LOW, "G41_RMII_TXD0"},

    /* ESP32-C6 SDIO. The C6 is held in reset (GPIO42 low) so its pads are
     * high-Z; SDIO idles with CMD/DAT pulled up. CLK is driven by this side.
     *
     * Measured bias: CLK and CMD/D0-D3 read low with the module unplugged, i.e.
     * the nets no longer carry the module's pull-ups. Keeping the CMD/DAT rows
     * as input pull-ups is still correct (they define a high idle level and the
     * pads read 1 back, so nothing sinks current).
     *
     * WAKE is the exception: it reads a stable high even without the C6 fitted,
     * so the board itself pulls it up. Driving it low sank current; an input
     * pull-up follows the existing bias instead. */
    {Pin_P4_WIFI_SD2_CLK, PIN_DRIVE_LOW, "G43_SDIO_CLK"},
    {Pin_P4_WIFI_WAKE, PIN_INPUT_PULLUP, "G40_C6_WAKE"},
    {Pin_P4_WIFI_SD2_CMD, PIN_INPUT_PULLUP, "G44_SDIO_CMD"},
    {Pin_P4_WIFI_SD2_D0, PIN_INPUT_PULLUP, "G45_SDIO_D0"},
    {Pin_P4_WIFI_SD2_D1, PIN_INPUT_PULLUP, "G46_SDIO_D1"},
    {Pin_P4_WIFI_SD2_D2, PIN_INPUT_PULLUP, "G47_SDIO_D2"},
    {Pin_P4_WIFI_SD2_D3, PIN_INPUT_PULLUP, "G48_SDIO_D3"},

    /* Internal I2C (M5PM1, M5IOE1, RX8130, IMU, touch). R17/R77 2.2K pull the
     * bus up to 3V3_L2, which is alive in L2, so the idle level is high:
     * input plus a pull-up costs nothing and driving low would sink 1.5 mA. */
    {Pin_COREP4_INTERNAL_I2C_SCL, PIN_INPUT_PULLUP, "LPG9_SCL"},
    {Pin_COREP4_INTERNAL_I2C_SDA, PIN_INPUT_PULLUP, "LPG11_SDA"},

    /* Touch interrupt: R95 100K pulls it up to the touch supply. Only parked
     * when the touch controller is not a wake source; corep4x_enter_deep_sleep
     * owns this pad otherwise (LP pull-up frozen for EXT1). */
    {Pin_P4_TP_INT, PIN_INPUT_PULLUP, "LPG1_TP_INT"},
};

/* P4 GPIO0 (PM1 IRQ) and the PHY/C6 reset lines are handled elsewhere:
 * GPIO0 is the EXT1 wake source and must stay an unmodified input, the reset
 * lines are driven low and held by hold_sleep_reset_pins(). */
constexpr gpio_num_t kExt1WakePins[] = {
    static_cast<gpio_num_t>(Pin_P4_PMIC_IRQ),
    static_cast<gpio_num_t>(Pin_P4_TP_INT),
};

bool is_wake_pin(gpio_num_t pin)
{
    for (gpio_num_t candidate : kExt1WakePins) {
        if (candidate == pin) {
            return true;
        }
    }
    return false;
}

/* The four always-connected pads (IR in/out, Grove I2C) plus the internal I2C
 * pair form their own group: they must reach a defined level in every sleep
 * state, but enabling the whole P4 table was measured to cost +44.2 uA, so the
 * default only parks these six. The P4 group keeps the remaining rows; with
 * both groups at their repository defaults every row is applied exactly once. */
bool is_p4_misc_pin(gpio_num_t pin)
{
    switch (pin) {
        case Pin_P4_IR_RX:
        case Pin_P4_IR_TX:
        case Pin_COREP4_EXTERNAL_I2C_SCL:
        case Pin_COREP4_EXTERNAL_I2C_SDA:
        case Pin_COREP4_INTERNAL_I2C_SCL:
        case Pin_COREP4_INTERNAL_I2C_SDA:
            return true;
        default:
            return false;
    }
}

/* The LP/RTC domain covers part of the P4 GPIO range; those pads need the RTC
 * side latch as well, otherwise the level is lost when the digital domain
 * powers down (same two-step BasicS31 uses in board.cpp:888-906). */
void p4_hold_pin(gpio_num_t pin)
{
    esp_err_t ret = gpio_hold_en(pin);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "GPIO%d: gpio_hold_en failed: %s", static_cast<int>(pin), esp_err_to_name(ret));
        return;
    }
    if (rtc_gpio_is_valid_gpio(pin)) {
        ret = rtc_gpio_hold_en(pin);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "GPIO%d: rtc_gpio_hold_en failed: %s", static_cast<int>(pin), esp_err_to_name(ret));
        }
    }
}

/* Write the output latch first, then switch the direction, then read the pad
 * back. INPUT_OUTPUT keeps the input buffer alive so the readback sees the real
 * pad level instead of the latch. */
esp_err_t p4_apply_one(const p4_sleep_pin &spec, int *warn_count)
{
    gpio_config_t cfg = {};
    cfg.pin_bit_mask  = 1ULL << static_cast<int>(spec.pin);
    cfg.intr_type     = GPIO_INTR_DISABLE;
    switch (spec.action) {
        case PIN_DRIVE_LOW:
        case PIN_DRIVE_HIGH:
            cfg.mode         = GPIO_MODE_INPUT_OUTPUT;
            cfg.pull_up_en   = GPIO_PULLUP_DISABLE;
            cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
            break;
        case PIN_INPUT_PULLUP:
            cfg.mode         = GPIO_MODE_INPUT;
            cfg.pull_up_en   = GPIO_PULLUP_ENABLE;
            cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
            break;
        case PIN_INPUT_PULLDOWN:
            cfg.mode         = GPIO_MODE_INPUT;
            cfg.pull_up_en   = GPIO_PULLUP_DISABLE;
            cfg.pull_down_en = GPIO_PULLDOWN_ENABLE;
            break;
    }

    const int want = (spec.action == PIN_DRIVE_HIGH || spec.action == PIN_INPUT_PULLUP) ? 1 : 0;
    gpio_set_level(spec.pin, want); /* latch before the direction changes */
    esp_err_t ret = gpio_config(&cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GPIO%d (%s): gpio_config failed: %s", static_cast<int>(spec.pin), spec.net,
                 esp_err_to_name(ret));
        return ret;
    }
    gpio_set_level(spec.pin, want);

    const int readback = gpio_get_level(spec.pin);
    if (readback != want) {
        /* A bias that disagrees with the target means an external resistor or
         * device is holding the node the other way; driving there would inject
         * current, so the row has to be reviewed. */
        ESP_LOGW(TAG, "GPIO%d (%s): pad reads %d, target %d - external bias disagrees", static_cast<int>(spec.pin),
                 spec.net, readback, want);
        ++(*warn_count);
    }

    p4_hold_pin(spec.pin);
    return ret;
}

/* ------------------------------------------------------------------------- */
/* M5IOE1 pins                                                               */
/* ------------------------------------------------------------------------- */

/* Same layout as BasicS31 mod_lowpower.cpp:1012 plus the input rows: the IOE
 * has more IOs connected than the seven rail enables, and every one of them was
 * left as a no-pull input, which is exactly the floating CMOS input that can
 * draw shoot-through current inside the PY32. */
enum ioe_action : uint8_t {
    IOE_DRIVE_LOW = 0,
    IOE_DRIVE_HIGH,
    IOE_INPUT_PULLUP,
    IOE_INPUT_PULLDOWN,
    IOE_INPUT_NONE,
};

struct ioe_sleep_pin {
    uint8_t pin;
    ioe_action action;
    const char *net;
};

const ioe_sleep_pin kIoePins[] = {
    /* Rail enables (active high, R78/R89 etc. hold them off). All off. */
    {Pin_PYB_AU_PWR_EN, IOE_DRIVE_LOW, "IO1_AU_PWR_EN"},
    {Pin_PYB_USBA_OUT_EN, IOE_DRIVE_LOW, "IO2_USBA_OUT_EN"},
    {Pin_PYB_SPK_PWR_EN, IOE_DRIVE_LOW, "IO3_SPK_PWR_EN"},
    {Pin_PYB_P4USBC_OUT_EN, IOE_DRIVE_LOW, "IO4_P4USBC_OUT_EN"},
    {Pin_PYB_GROVE_PWR_EN, IOE_DRIVE_LOW, "IO5_GROVE_PWR_EN"},

    /* Charger status input (open-drain output of the LGS4056, no board
     * pull-up). High-impedance input: the IOE must not add a pull here. */
    {Pin_PY_CHG_STAT, IOE_INPUT_NONE, "IO6_CHG_STAT"},

    /* IO7 is not connected on this board. High-impedance input, no pull. */
    {M5IOE1_PIN_7, IOE_INPUT_NONE, "IO7_NC"},

    /* Backlight dim. LCD_3V3_L3 is off, so the boost has no supply. */
    {Pin_PYB_LCD_BL_PWM, IOE_DRIVE_LOW, "IO9_LCD_BL_PWM"},

    /* LCD power enable and the shared L3B switch, both off. */
    {Pin_PYB_LCD_PWR_EN, IOE_DRIVE_LOW, "IO10_LCD_PWR_EN"},
    {Pin_PYB_L3B_EN, IOE_DRIVE_LOW, "IO12_L3B_EN"},

    /* Card detect. The schematic removed the external pull-up and relies on the
     * PY32 internal one (change note 9), so a floating pad here is exactly what
     * makes the IOE read a phantom card. */
    {Pin_PYB_SD_DECT, IOE_INPUT_PULLUP, "IO13_SD_DEC"},

    /* IO14 is not connected on this board. */
    {M5IOE1_PIN_14, IOE_INPUT_PULLDOWN, "IO14_NC"},
};

/* LCD_RST (IO11) is intentionally not in the table: R115 100K already defines
 * it against LCD_3V3_L3, and the board bring-up leaves the pin released (open
 * drain). Schematic change note 4 keeps this reset line open drain with the
 * 100K to reduce leakage instead of driving it push-pull, so the released state
 * is the intended one.
 *
 * TP_RST (IO8) was removed from the table for the same reason: schematic change
 * note 4 has it open drain with R105 100K to the touch supply. The touch
 * controller is put to sleep over I2C (corep4x_touch_power_down()), not held in
 * reset, so the line stays released and the 100K defines the high level. */

esp_err_t ioe_apply_one(const ioe_sleep_pin &spec, int *warn_count)
{
    /* Record the board bias first: input, no internal pull, two reads 2 ms
     * apart. This line is what makes a mis-polarised row visible. */
    (void)corep4x_ioe().setPullMode(spec.pin, M5IOE1_PULL_NONE);
    m5ioe1_err_t err = M5IOE1_OK;
    corep4x_ioe().pinModeWithRes(spec.pin, INPUT, &err);
    vTaskDelay(pdMS_TO_TICKS(2));
    uint8_t bias1         = 0xFF;
    const m5ioe1_err_t r1 = corep4x_ioe().getInputState(spec.pin, &bias1);
    vTaskDelay(pdMS_TO_TICKS(2));
    uint8_t bias2         = 0xFF;
    const m5ioe1_err_t r2 = corep4x_ioe().getInputState(spec.pin, &bias2);

    const bool has_target = (spec.action != IOE_INPUT_NONE);
    const int want        = (spec.action == IOE_DRIVE_HIGH || spec.action == IOE_INPUT_PULLUP) ? 1 : 0;
    const bool driven     = (spec.action == IOE_DRIVE_LOW || spec.action == IOE_DRIVE_HIGH);

    if (r1 == M5IOE1_OK && r2 == M5IOE1_OK) {
        if (bias1 != bias2) {
            ESP_LOGW(TAG, "IOE %s: board bias unstable (%u/%u)", spec.net, static_cast<unsigned>(bias1),
                     static_cast<unsigned>(bias2));
            ++(*warn_count);
        } else if (has_target && bias1 != static_cast<uint8_t>(want)) {
            ESP_LOGW(TAG, "IOE %s: board bias=%u != target=%d - drive direction disagrees", spec.net,
                     static_cast<unsigned>(bias1), want);
            ++(*warn_count);
        }
    } else {
        ESP_LOGW(TAG, "IOE %s: bias could not be read", spec.net);
        ++(*warn_count);
    }

    /* Then set the pull in the same direction as the target and drive it. A
     * high-impedance row keeps the pull off and only re-asserts the input. */
    uint8_t pull = M5IOE1_PULL_NONE;
    if (spec.action == IOE_INPUT_PULLUP) {
        pull = M5IOE1_PULL_UP;
    } else if (spec.action == IOE_INPUT_PULLDOWN) {
        pull = M5IOE1_PULL_DOWN;
    } else if (driven) {
        pull = want ? M5IOE1_PULL_UP : M5IOE1_PULL_DOWN;
    }
    m5ioe1_err_t pull_err = corep4x_ioe().setPullMode(spec.pin, pull);
    if (pull_err != M5IOE1_OK) {
        ESP_LOGW(TAG, "IOE %s: setPullMode failed (%d)", spec.net, static_cast<int>(pull_err));
        ++(*warn_count);
    }

    if (driven) {
        m5ioe1_err_t drv_err = corep4x_ioe().setDriveMode(spec.pin, M5IOE1_DRIVE_PUSHPULL);
        if (drv_err != M5IOE1_OK) {
            ESP_LOGW(TAG, "IOE %s: setDriveMode failed (%d)", spec.net, static_cast<int>(drv_err));
            ++(*warn_count);
        }
        corep4x_ioe().pinModeWithRes(spec.pin, OUTPUT, &err);
        corep4x_ioe().digitalWriteWithRes(spec.pin, static_cast<uint8_t>(want), &err);
    } else {
        corep4x_ioe().pinModeWithRes(spec.pin, INPUT, &err);
    }
    if (err != M5IOE1_OK) {
        ESP_LOGE(TAG, "IOE %s: configure failed (%d)", spec.net, static_cast<int>(err));
        return ESP_FAIL;
    }

    uint8_t readback = 0xFF;
    if (has_target && corep4x_ioe().getInputState(spec.pin, &readback) == M5IOE1_OK &&
        readback != static_cast<uint8_t>(want)) {
        ESP_LOGW(TAG, "IOE %s: pad reads %u, target %d", spec.net, static_cast<unsigned>(readback), want);
        ++(*warn_count);
    }
    ESP_LOGI(TAG, "IOE %s -> %s %d (bias %u)", spec.net, driven ? "drive" : (has_target ? "input pull" : "input none"),
             want, static_cast<unsigned>(bias2));
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* M5PM1 GPIOs                                                               */
/* ------------------------------------------------------------------------- */

enum pm1_action : uint8_t {
    PM1_INPUT_PULLUP = 0,
    PM1_INPUT_PULLDOWN,
    PM1_INPUT_NONE,
    PM1_OUTPUT_HIGH,
};

struct pm1_sleep_pin {
    m5pm1_gpio_num_t pin;
    pm1_action action;
    const char *net;
};

const pm1_sleep_pin kPm1Pins[] = {
    /* IMU interrupt. With cfg.imu=false this is not a wake input: the IMU INT1
     * is put into open-drain mode by corep4x_imu_prepare_sleep(false, ...), so
     * the PM1 can drive the line high push-pull without fighting it, and
     * R96 1M keeps pulling it to 3V3_L1, which stays alive in L2. cfg.imu=true
     * keeps the input plus pull-up and the wake configuration untouched. */
    {PYG0_IMU_INT, PM1_OUTPUT_HIGH, "PYG0_IMU_INT"},

    /* Charge current select. R76 100K pulls it up to 3V3_L2, and the schematic
     * note gives CHG_PROG=1: 180 mA, CHG_PROG=0: 650 mA. High-impedance input
     * with no internal pull, so the 100K defines the level; the old internal
     * pull-down forced the 650 mA setting and is removed. */
    {PYG1_CHG_PROG, PM1_INPUT_NONE, "PYG1_CHG_PROG"},

    /* Not connected on this board: high-impedance input, no pull. */
    {M5PM1_GPIO_NUM_3, PM1_INPUT_NONE, "PYG3_NC"},

    /* RTC interrupt from the RX8130. Its /IRQ is open drain and R87 1M pulls the
     * line to 3V3_L0. cfg.rtc != NONE keeps the input plus pull-up and the wake
     * configuration; otherwise the PM1 drives it high push-pull, which gives a
     * defined level without a conflict because the source only pulls down. */
    {PYG4_RTC_INT, PM1_OUTPUT_HIGH, "PYG4_RTC_INT"},
};

/* PYG2_IRQ is the PM1 interrupt output towards P4 GPIO0 and keeps its IRQ
 * function; it is not a GPIO to park. The PM1 supply shape (CHG/DCDC/LDO/BOOST/
 * LED) is left untouched: turning the LDO off was measured to cost +4 mA. */

esp_err_t pm1_apply_one(const pm1_sleep_pin &spec, const corep4x_wake_cfg &cfg, int *warn_count)
{
    /* Wake inputs must not be reconfigured. */
    if (spec.pin == PYG0_IMU_INT && cfg.imu) {
        ESP_LOGI(TAG, "PM1 %s: wake source, left as is", spec.net);
        return ESP_OK;
    }
    if (spec.pin == PYG4_RTC_INT && cfg.rtc != COREP4X_RTC_NONE) {
        ESP_LOGI(TAG, "PM1 %s: wake source, left as is", spec.net);
        return ESP_OK;
    }

    const bool is_output   = (spec.action == PM1_OUTPUT_HIGH);
    const bool has_target  = (spec.action != PM1_INPUT_NONE);
    const int want         = (spec.action == PM1_INPUT_PULLUP || spec.action == PM1_OUTPUT_HIGH) ? 1 : 0;
    m5pm1_gpio_pull_t pull = M5PM1_GPIO_PULL_NONE;
    if (spec.action == PM1_INPUT_PULLUP) {
        pull = M5PM1_GPIO_PULL_UP;
    } else if (spec.action == PM1_INPUT_PULLDOWN) {
        pull = M5PM1_GPIO_PULL_DOWN;
    }
    m5pm1_err_t ret = corep4x_pm1().gpioSetFunc(spec.pin, M5PM1_GPIO_FUNC_GPIO);
    if (ret == M5PM1_OK) {
        ret = corep4x_pm1().gpioSet(spec.pin, is_output ? M5PM1_GPIO_MODE_OUTPUT : M5PM1_GPIO_MODE_INPUT,
                                    is_output ? 1 : 0, pull, M5PM1_GPIO_DRIVE_PUSHPULL);
    }
    if (ret != M5PM1_OK) {
        ESP_LOGE(TAG, "PM1 %s: configure failed (%d)", spec.net, static_cast<int>(ret));
        return ESP_FAIL;
    }

    uint8_t level = 0xFF;
    if (corep4x_pm1().gpioGetInput(spec.pin, &level) == M5PM1_OK) {
        if (has_target && level != static_cast<uint8_t>(want)) {
            ESP_LOGW(TAG, "PM1 %s: pad reads %u, target %d - external bias disagrees", spec.net,
                     static_cast<unsigned>(level), want);
            ++(*warn_count);
        } else {
            ESP_LOGI(TAG, "PM1 %s: %s %d (pad %u)", spec.net,
                     is_output ? "output" : (has_target ? "input pull" : "input none"), want,
                     static_cast<unsigned>(level));
        }
    } else {
        ESP_LOGW(TAG, "PM1 %s: pad could not be read back", spec.net);
        ++(*warn_count);
    }
    return ESP_OK;
}

}  // namespace

esp_err_t corep4x_sleep_pins_apply(const corep4x_wake_cfg &cfg, uint32_t groups)
{
    esp_err_t result = ESP_OK;
    int warns        = 0;

#if CONFIG_COREP4X_SLEEP_PINS_P4 || CONFIG_COREP4X_SLEEP_PINS_P4_MISC
    /* Two groups share the same table. P4 owns the rows that used to cost
     * +44.2 uA when the whole table was enabled; P4_MISC owns the six
     * always-connected pads. The row selection below makes sure each call parks
     * only the rows of the group it was asked for. */
    {
        uint32_t supported = 0;
#if CONFIG_COREP4X_SLEEP_PINS_P4
        supported |= COREP4X_SLEEP_PIN_GROUP_P4;
#endif
#if CONFIG_COREP4X_SLEEP_PINS_P4_MISC
        supported |= COREP4X_SLEEP_PIN_GROUP_P4_MISC;
#endif
        const uint32_t requested = groups & supported;
        if (requested != 0) {
            int p4_applied = 0;
            for (const p4_sleep_pin &spec : kP4Pins) {
                const bool misc_row     = is_p4_misc_pin(spec.pin);
                const bool row_selected = (misc_row && (requested & COREP4X_SLEEP_PIN_GROUP_P4_MISC) != 0) ||
                                          (!misc_row && (requested & COREP4X_SLEEP_PIN_GROUP_P4) != 0);
                if (!row_selected) {
                    continue;
                }
                if (spec.pin == static_cast<gpio_num_t>(Pin_P4_TP_INT) && cfg.touch) {
                    /* EXT1 wake input: corep4x_enter_deep_sleep freezes the LP
                     * pull-up for it, so it must not be parked here. */
                    continue;
                }
                if (is_wake_pin(spec.pin)) {
                    continue;
                }
                if (p4_apply_one(spec, &warns) != ESP_OK) {
                    result = ESP_FAIL;
                }
                ++p4_applied;
            }
#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
            /* Rev < 3.0 chips need the global deep-sleep hold for the latches to
             * survive; rev >= 3.0 holds single pads and this API is not built. */
            gpio_deep_sleep_hold_en();
#endif
            ESP_LOGI(TAG, "P4 pins parked: %d (groups 0x%x), warnings %d", p4_applied, static_cast<unsigned>(requested),
                     warns);
        }
    }
#endif

#if CONFIG_COREP4X_SLEEP_PINS_IOE
    if ((groups & COREP4X_SLEEP_PIN_GROUP_IOE) != 0) {
        int ioe_applied = 0;
        for (const ioe_sleep_pin &spec : kIoePins) {
            if (ioe_apply_one(spec, &warns) == ESP_OK) {
                ++ioe_applied;
            } else {
                result = ESP_FAIL;
            }
        }
        ESP_LOGI(TAG, "IOE pins parked: %d/%d, warnings %d", ioe_applied,
                 static_cast<int>(sizeof(kIoePins) / sizeof(kIoePins[0])), warns);
    }
#endif

#if CONFIG_COREP4X_SLEEP_PINS_PM1
    if ((groups & COREP4X_SLEEP_PIN_GROUP_PM1) != 0) {
        int pm1_applied = 0;
        for (const pm1_sleep_pin &spec : kPm1Pins) {
            if (pm1_apply_one(spec, cfg, &warns) == ESP_OK) {
                ++pm1_applied;
            } else {
                result = ESP_FAIL;
            }
        }
        ESP_LOGI(TAG, "PM1 pins parked: %d/%d, warnings %d", pm1_applied,
                 static_cast<int>(sizeof(kPm1Pins) / sizeof(kPm1Pins[0])), warns);
    }
#endif

    (void)cfg;
    (void)groups;
    return result;
}
