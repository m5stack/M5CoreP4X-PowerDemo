/*
 * Board support for the CoreP4X power project.
 *
 * Everything here is ported from M5CoreP4X-UserDemo @ cd1e1bd0
 * (components/m5_corep4_component/m5_corep4_component.cpp) plus the call order
 * of that repository's main/main.cpp. The `:line` comments point at the
 * reference implementation of each block.
 */
#include "corep4x_board.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7102.h"
#include "esp_lcd_touch_cst3xx.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hal/pmu_ll.h"
#include "lsm6ds3trc_tools.h"
#include "m5_corep4_pinmap.h"
#include "otool_toolbox.h"

static const char *TAG = "corep4x_board";

/* MIPI-DSI / ST7102 panel timing, copied from m5_corep4_component.h. */
#define LCD_PHY_LDO_CHAN 3
#define LCD_PHY_LDO_MV   2500
#define LCD_LANE_NUM     2
#define LCD_H_RES        480
#define LCD_V_RES        480
#define LCD_HSYNC        2
#define LCD_HBP          40
#define LCD_HFP          40
#define LCD_VSYNC        4
#define LCD_VBP          8
#define LCD_VFP          200
#define LCD_DPI_CLK_MHZ  24
#define LCD_LANE_MBPS    700

namespace {

otool_toolbox s_toolbox;
M5PM1 s_pm1;
M5IOE1 s_pyb;
lsm6ds3trc_tools s_imu;

corep4x_board_handles_t s_handles = {};
bool s_board_ready                = false;
bool s_touch_reset_done           = false;
bool s_display_ready              = false;
bool s_audio_ready                = false;
/* Set once corep4x_rtc_begin() succeeded, so modules/corep4x_power can tell an
 * armed RX8130 from an empty I2C handle (rx8130_tools has no such query). */
bool s_rtc_ready = false;

/* m5_corep4_component.cpp:163-174 corep4_gpio_output_low */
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

/* m5_corep4_component.cpp:176-184 corep4_set_deep_sleep_hp_pad_hold_all */
void set_hp_pad_hold_all(bool enable)
{
#if CONFIG_IDF_TARGET_ESP32P4
    pmu_ll_hp_set_hold_all_hp_pad(&PMU, PMU_MODE_HP_SLEEP, enable);
#else
    (void)enable;
#endif
}

/* m5_corep4_component.cpp:210-231 corep4_unhold_sleep_reset_pins */
void unhold_sleep_reset_pins()
{
    static const gpio_num_t kSleepResetPins[] = {
        Pin_P4_RMII_RST,
        Pin_P4_WIFI_RESET,
    };

#if !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
    gpio_deep_sleep_hold_dis();
#endif
    set_hp_pad_hold_all(false);

    for (gpio_num_t pin : kSleepResetPins) {
        /* Write a defined LOW first, then drop the hold, so the reset line is
         * never released by the external pull-up. */
        gpio_output_low(pin);
        esp_err_t ret = gpio_hold_dis(pin);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Failed to unhold GPIO%d after wake: %s", static_cast<int>(pin), esp_err_to_name(ret));
        }
    }
}

/* M5IOE1 wrappers: every PYB pin is configured as an output before writing. */
esp_err_t pyb_write(int pin, bool level)
{
    s_pyb.pinMode(pin, OUTPUT);
    s_pyb.digitalWrite(pin, level ? HIGH : LOW);
    return ESP_OK;
}

/* m5_corep4_component.cpp:3253-3378 p4_pm1_irq_init, hardware setup only.
 * The GPIO ISR service and the PM1 button task of the reference are not
 * created here: the power project only needs the electrical configuration. */
esp_err_t pm1_irq_hw_init()
{
    gpio_reset_pin(static_cast<gpio_num_t>(Pin_P4_PMIC_IRQ));
    gpio_set_direction(static_cast<gpio_num_t>(Pin_P4_PMIC_IRQ), GPIO_MODE_INPUT);
    gpio_set_intr_type(static_cast<gpio_num_t>(Pin_P4_PMIC_IRQ), GPIO_INTR_NEGEDGE);

    /* :3281-3293 IRQ routing and masks */
    s_pm1.setSingleResetDisable(true);
    s_pm1.irqSetGpioMaskAll(M5PM1_IRQ_MASK_ENABLE);
    s_pm1.irqSetGpioMask(M5PM1_IRQ_GPIO0, M5PM1_IRQ_MASK_DISABLE);
    s_pm1.irqSetSysMaskAll(M5PM1_IRQ_MASK_ENABLE);
    s_pm1.irqClearGpioAll();
    s_pm1.irqClearSysAll();

    /* :3294-3300 PM1 GPIO2 = interrupt output, PM1 GPIO0 = IMU interrupt input */
    s_pm1.gpioSetFunc(PYG2_IRQ, M5PM1_GPIO_FUNC_IRQ);
    s_pm1.gpioSetPull(PYG2_IRQ, M5PM1_GPIO_PULL_UP);
    s_pm1.gpioSetDrive(PYG2_IRQ, M5PM1_GPIO_DRIVE_PUSHPULL);
    s_pm1.gpioSetFunc(PYG0_IMU_INT, M5PM1_GPIO_FUNC_GPIO);
    s_pm1.gpioSetMode(PYG0_IMU_INT, M5PM1_GPIO_MODE_INPUT);
    return ESP_OK;
}

}  // namespace

M5PM1 &corep4x_pm1()
{
    return s_pm1;
}

M5IOE1 &corep4x_ioe()
{
    return s_pyb;
}

i2c_bus_handle_t corep4x_i2c_bus()
{
    return s_toolbox.i2c_tools.get_i2c_bus_handle();
}

const corep4x_board_handles_t &corep4x_board_handles()
{
    return s_handles;
}

esp_err_t corep4x_board_begin()
{
    if (s_board_ready) {
        return ESP_OK;
    }

    /* :1080-1085 gpio_init - release reset lines that the previous deep sleep held */
    unhold_sleep_reset_pins();

    /* :690-693 internal I2C bus */
    s_toolbox.i2c_tools.set_i2c_config(Pin_COREP4_INTERNAL_I2C_SDA, Pin_COREP4_INTERNAL_I2C_SCL,
                                       COREP4_INTERNAL_I2C_FREQ_HZ, COREP4_INTERNAL_I2C_PORT);
    esp_err_t ret = s_toolbox.i2c_tools.init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    s_toolbox.i2c_tools.scan_and_add_i2c_bus_devices();

    /* :696-699 M5IOE1 (PYB) */
    s_pyb.begin(s_toolbox.i2c_tools.get_i2c_bus_handle(), I2C_ADDR_PYB, M5IOE1_I2C_FREQ_400K, M5IOE1_INT_MODE_POLLING);

    /* :703-711 reset lines are open-drain and released high here. They are
     * pulled low again right before power is removed, otherwise the unpowered
     * peripherals would be back-fed through the reset line. */
    s_pyb.pinMode(Pin_PYB_TP_RST, OUTPUT);
    s_pyb.setDriveMode(Pin_PYB_TP_RST, M5IOE1_DRIVE_OPENDRAIN);
    s_pyb.digitalWrite(Pin_PYB_TP_RST, HIGH);
    s_pyb.pinMode(Pin_PYB_LCD_RST, OUTPUT);
    s_pyb.setDriveMode(Pin_PYB_LCD_RST, M5IOE1_DRIVE_OPENDRAIN);
    s_pyb.digitalWrite(Pin_PYB_LCD_RST, HIGH);

    /* :714-715 shared peripheral rail */
    ret = corep4x_set_l3b(true);
    vTaskDelay(pdMS_TO_TICKS(50));

    /* :724-729 M5PM1 */
    s_pm1.begin(s_toolbox.i2c_tools.get_i2c_bus_handle(), I2C_ADDR_PM1, 100000);
    s_pm1.wdtSet(0);
    s_pm1.setPowerConfig(M5PM1_PWR_CFG_LED_CTRL, 0x00);

    /* :731-732 rescan so the PM1 shows up as an I2C device as well */
    s_toolbox.i2c_tools.scan_and_add_i2c_bus_devices();

    /* :734-739 PM1 interrupt wiring */
    ret = pm1_irq_hw_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "PM1 IRQ setup failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Charging is disabled on the way into sleep (PM1 PWR_CFG bit0). That bit
     * survives the P4 reset, so every boot and every wake has to turn it back
     * on here, otherwise the board can never charge again. This also leaves
     * PYG1_CHG_PROG as the high-Z open-drain input that selects 180 mA. */
    ret = corep4x_set_charge_enable(true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "charge enable restore failed: %s", esp_err_to_name(ret));
        return ret;
    }

    s_board_ready = true;
    ESP_LOGI(TAG, "board ready");
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* Power rails (m5_corep4_component.cpp:864-1078)                            */
/* ------------------------------------------------------------------------- */

esp_err_t corep4x_set_l3b(bool on)
{
    /* :967-974 set_pyb_l3b_power */
    return pyb_write(Pin_PYB_L3B_EN, on);
}

esp_err_t corep4x_set_lcd_power(bool on)
{
    /* :864-871 set_lcd_power */
    return pyb_write(Pin_PYB_LCD_PWR_EN, on);
}

esp_err_t corep4x_set_audio_chip_power(bool on)
{
    /* :930-936 set_audio_chip_power */
    return pyb_write(Pin_PYB_AU_PWR_EN, on);
}

esp_err_t corep4x_set_audio_pa(bool on)
{
    /* :938-944 set_audio_pa_power */
    return pyb_write(Pin_PYB_SPK_PWR_EN, on);
}

esp_err_t corep4x_set_grove(bool on)
{
    /* :984-990 set_grove_power */
    return pyb_write(Pin_PYB_GROVE_PWR_EN, on);
}

esp_err_t corep4x_set_p4usbc(bool on)
{
    /* :1061-1067 set_p4usbc_power */
    return pyb_write(Pin_PYB_P4USBC_OUT_EN, on);
}

esp_err_t corep4x_set_usba(bool on)
{
    /* :976-982 set_pyb_usba_power */
    return pyb_write(Pin_PYB_USBA_OUT_EN, on);
}

esp_err_t corep4x_set_m5bus(bool on)
{
    /* :1069-1078 set_m5bus_power - the M5BUS rail is the PM1 boost converter */
    m5pm1_err_t ret = s_pm1.setBoostEnable(on);
    if (ret != M5PM1_OK) {
        ESP_LOGE(TAG, "M5BUS power control failed: %d", ret);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t corep4x_set_charge_enable(bool on)
{
    /* :992-1059 set_charge_current. The board default is the 180 mA setting:
     * CHG_PROG is a high-Z open-drain input. */
    m5pm1_err_t ret = s_pm1.setChargeEnable(on);
    if (ret != M5PM1_OK) {
        ESP_LOGE(TAG, "Failed to %s charge: %d", on ? "enable" : "disable", ret);
        return ESP_FAIL;
    }
    ret = s_pm1.gpioSetMode(PYG1_CHG_PROG, M5PM1_GPIO_MODE_INPUT);
    if (ret != M5PM1_OK) {
        ESP_LOGE(TAG, "Failed to set PM1 GPIO1 mode: %d", ret);
        return ESP_FAIL;
    }
    ret = s_pm1.gpioSetDrive(PYG1_CHG_PROG, M5PM1_GPIO_DRIVE_OPENDRAIN);
    if (ret != M5PM1_OK) {
        ESP_LOGE(TAG, "Failed to set PM1 GPIO1 drive: %d", ret);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Charging %s (CHG_PROG high-Z, 180 mA setting)", on ? "enabled" : "disabled");
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* Power register snapshot                                                    */
/* ------------------------------------------------------------------------- */

/* One line per chip for the devices that stay powered from 3V3_L2/3V3_L0
 * while the P4 sleeps: the M5PM1 supply/shape registers and the M5IOE1
 * output-pull-drive state. Printing happens before the console is released, so
 * it does not touch the measurement window; it exists so a report can state
 * "this is the mode the chip was actually left in" instead of assuming it. */
esp_err_t corep4x_log_power_registers()
{
    /* Raw reads of the M5PM1 registers through the shared bus device handle
     * failed on this build (the snapshot came back "incomplete"), so the
     * supply shape is read through the driver accessors instead; the driver
     * verifies its own writes, so these values are the ones the chip holds. */
    uint8_t pwr_cfg    = 0;
    uint8_t i2c_slp    = 0;
    bool ldo_hold      = false;
    const bool pwr_ok  = s_pm1.getPowerConfig(&pwr_cfg) == M5PM1_OK;
    const bool slp_ok  = s_pm1.getI2cSleepTime(&i2c_slp) == M5PM1_OK;
    const bool hold_ok = s_pm1.ldoGetPowerHold(&ldo_hold) == M5PM1_OK;
    if (pwr_ok) {
        ESP_LOGI(TAG,
                 "PM1 PWR_CFG=0x%02x [CHG_EN=%d DCDC_EN=%d LDO_EN=%d BOOST_EN=%d LED_EN=%d] "
                 "HOLD(ldo)=%d I2C_SLP=%d s",
                 static_cast<unsigned>(pwr_cfg), (pwr_cfg & M5PM1_PWR_CFG_CHG_EN) ? 1 : 0,
                 (pwr_cfg & M5PM1_PWR_CFG_DCDC_EN) ? 1 : 0, (pwr_cfg & M5PM1_PWR_CFG_LDO_EN) ? 1 : 0,
                 (pwr_cfg & M5PM1_PWR_CFG_BOOST_EN) ? 1 : 0, (pwr_cfg & M5PM1_PWR_CFG_LED_CTRL) ? 1 : 0,
                 hold_ok ? (ldo_hold ? 1 : 0) : -1, slp_ok ? static_cast<int>(i2c_slp) : -1);
    } else {
        ESP_LOGW(TAG, "PM1 power configuration read failed");
    }

    uint16_t ioe_mode = 0, ioe_out = 0, ioe_pu = 0, ioe_pd = 0, ioe_drv = 0;
    uint8_t ioe_sleep   = 0;
    uint16_t ioe_pwm_hz = 0;
    uint16_t duty12     = 0;
    bool pol = false, en = false;
    /* Which pin-parking groups this image was built with. The snapshot is
     * printed before the rails go down and before the console is released, so
     * this is the only place where the compiled configuration stays greppable.
     * A bool Kconfig that is off is not defined at all, hence the ±1 mapping. */
#if defined(CONFIG_COREP4X_SLEEP_PINS_P4)
    constexpr int kParkP4 = 1;
#else
    constexpr int kParkP4 = 0;
#endif
#if defined(CONFIG_COREP4X_SLEEP_PINS_IOE)
    constexpr int kParkIoe = 1;
#else
    constexpr int kParkIoe = 0;
#endif
#if defined(CONFIG_COREP4X_SLEEP_PINS_PM1)
    constexpr int kParkPm1 = 1;
#else
    constexpr int kParkPm1 = 0;
#endif
    ESP_LOGI(TAG, "SLEEP_PINS P4=%d IOE=%d PM1=%d", kParkP4, kParkIoe, kParkPm1);
    const bool ioe_ok = s_pyb.getModeReg(&ioe_mode) == M5IOE1_OK && s_pyb.getOutputReg(&ioe_out) == M5IOE1_OK &&
                        s_pyb.getPullUpReg(&ioe_pu) == M5IOE1_OK && s_pyb.getPullDownReg(&ioe_pd) == M5IOE1_OK &&
                        s_pyb.getDriveReg(&ioe_drv) == M5IOE1_OK && s_pyb.getI2cSleepTime(&ioe_sleep) == M5IOE1_OK;
    if (ioe_ok) {
        const bool pwm_ok = s_pyb.getPwmFrequency(&ioe_pwm_hz) == M5IOE1_OK &&
                            s_pyb.getPwmDuty12bit(0, &duty12, &pol, &en) == M5IOE1_OK;
        ESP_LOGI(TAG,
                 "IOE regs: MODE=0x%04x OUT=0x%04x PU=0x%04x PD=0x%04x DRV=0x%04x "
                 "I2C_SLP=%u s PWM=%s",
                 ioe_mode, ioe_out, ioe_pu, ioe_pd, ioe_drv, static_cast<unsigned>(ioe_sleep),
                 pwm_ok ? (en ? "enabled" : "disabled") : "unreadable");
        if (pwm_ok) {
            ESP_LOGI(TAG, "IOE pwm0: %u Hz duty12=%u pol=%d en=%d", ioe_pwm_hz, duty12, pol ? 1 : 0, en ? 1 : 0);
        }
    } else {
        ESP_LOGW(TAG, "M5IOE1 register snapshot incomplete");
    }
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* Display (MIPI-DSI ST7102)                                                  */
/* ------------------------------------------------------------------------- */

namespace {

/* :873-885 reset_lcd */
esp_err_t reset_lcd()
{
    s_pyb.pinMode(Pin_PYB_LCD_RST, OUTPUT);
    s_pyb.setDriveMode(Pin_PYB_LCD_RST, M5IOE1_DRIVE_OPENDRAIN);
    s_pyb.digitalWrite(Pin_PYB_LCD_RST, LOW);
    vTaskDelay(pdMS_TO_TICKS(100));
    s_pyb.digitalWrite(Pin_PYB_LCD_RST, HIGH);
    /* The panel needs >= 120 ms after RST goes high before it accepts commands. */
    vTaskDelay(pdMS_TO_TICKS(120));
    ESP_LOGI(TAG, "LCD reset pulse done (100 ms low, 120 ms settle)");
    return ESP_OK;
}

/* :887-896 reset_touch */
esp_err_t reset_touch()
{
    s_pyb.pinMode(Pin_PYB_TP_RST, OUTPUT);
    s_pyb.setDriveMode(Pin_PYB_TP_RST, M5IOE1_DRIVE_OPENDRAIN);
    s_pyb.digitalWrite(Pin_PYB_TP_RST, LOW);
    vTaskDelay(pdMS_TO_TICKS(100));
    s_pyb.digitalWrite(Pin_PYB_TP_RST, HIGH);
    s_touch_reset_done = true;
    ESP_LOGI(TAG, "Touch reset pulse done (100 ms low)");
    return ESP_OK;
}

}  // namespace

esp_err_t corep4x_display_begin()
{
    if (s_display_ready) {
        return ESP_OK;
    }

    /* main.cpp:236-243 order: LCD power, LCD reset, touch reset, panel init */
    corep4x_set_lcd_power(true);
    reset_lcd();
    reset_touch();

    /* :1601-1609 MIPI DSI PHY LDO (ESP_LDO3, 2500 mV) */
    if (s_handles.mipi_phy_ldo == nullptr) {
        esp_ldo_channel_config_t ldo_config;
        memset(&ldo_config, 0, sizeof(ldo_config));
        ldo_config.chan_id    = LCD_PHY_LDO_CHAN;
        ldo_config.voltage_mv = LCD_PHY_LDO_MV;
        esp_err_t ret         = esp_ldo_acquire_channel(&ldo_config, &s_handles.mipi_phy_ldo);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "MIPI DSI PHY LDO acquire failed: %s", esp_err_to_name(ret));
            return ret;
        }
    }

    /* :1611-1619 MIPI DSI bus */
    esp_lcd_dsi_bus_config_t bus_config = {};
    bus_config.bus_id                   = 0;
    bus_config.num_data_lanes           = LCD_LANE_NUM;
    bus_config.lane_bit_rate_mbps       = LCD_LANE_MBPS;
    esp_err_t ret                       = esp_lcd_new_dsi_bus(&bus_config, &s_handles.dsi_bus);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "DSI bus create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :1621-1627 MIPI DBI panel IO */
    esp_lcd_dbi_io_config_t dbi_config = {
        .virtual_channel = 0,
        .lcd_cmd_bits    = 8,
        .lcd_param_bits  = 8,
    };
    ret = esp_lcd_new_panel_io_dbi(s_handles.dsi_bus, &dbi_config, &s_handles.dbi_io);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "DBI IO create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :1629-1645 DPI video timing for the 480x480 ST7102 panel */
    esp_lcd_dpi_panel_config_t dpi_config;
    memset(&dpi_config, 0, sizeof(dpi_config));
    dpi_config.virtual_channel                = 0;
    dpi_config.dpi_clk_src                    = MIPI_DSI_DPI_CLK_SRC_DEFAULT;
    dpi_config.dpi_clock_freq_mhz             = LCD_DPI_CLK_MHZ;
    dpi_config.in_color_format                = LCD_COLOR_FMT_RGB565;
    dpi_config.out_color_format               = LCD_COLOR_FMT_RGB565;
    dpi_config.num_fbs                        = 2;
    dpi_config.video_timing.h_size            = LCD_H_RES;
    dpi_config.video_timing.v_size            = LCD_V_RES;
    dpi_config.video_timing.hsync_pulse_width = LCD_HSYNC;
    dpi_config.video_timing.hsync_back_porch  = LCD_HBP;
    dpi_config.video_timing.hsync_front_porch = LCD_HFP;
    dpi_config.video_timing.vsync_pulse_width = LCD_VSYNC;
    dpi_config.video_timing.vsync_back_porch  = LCD_VBP;
    dpi_config.video_timing.vsync_front_porch = LCD_VFP;

    st7102_vendor_config_t vendor_config;
    memset(&vendor_config, 0, sizeof(vendor_config));
    vendor_config.init_cmds              = st7102_init_cmds;
    vendor_config.init_cmds_size         = sizeof(st7102_init_cmds) / sizeof(st7102_init_cmds[0]);
    vendor_config.init_in_command_mode   = false;
    vendor_config.mipi_config.dsi_bus    = s_handles.dsi_bus;
    vendor_config.mipi_config.dpi_config = &dpi_config;

    esp_lcd_panel_dev_config_t dev_config;
    memset(&dev_config, 0, sizeof(dev_config));
    dev_config.reset_gpio_num = GPIO_NUM_NC; /* reset is driven through M5IOE1 */
    dev_config.rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_RGB;
    dev_config.bits_per_pixel = 16;
    dev_config.data_endian    = static_cast<decltype(dev_config.data_endian)>(0);
    dev_config.vendor_config  = &vendor_config;

    /* :1663-1666 panel create, reset, init, display on */
    ret = esp_lcd_new_panel_st7102(s_handles.dbi_io, &dev_config, &s_handles.panel);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ST7102 panel create failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_lcd_panel_reset(s_handles.panel);
    if (ret != ESP_OK) {
        return ret;
    }
    ret = esp_lcd_panel_init(s_handles.panel);
    if (ret != ESP_OK) {
        return ret;
    }
    ret = esp_lcd_panel_disp_on_off(s_handles.panel, true);
    if (ret != ESP_OK) {
        return ret;
    }

    /* :1668-1691 refresh-done semaphore and DPI event callback */
    s_handles.refresh_done = xSemaphoreCreateBinary();
    if (s_handles.refresh_done == nullptr) {
        ESP_LOGE(TAG, "Failed to create LCD refresh semaphore");
        return ESP_ERR_NO_MEM;
    }
    esp_lcd_dpi_panel_event_callbacks_t lcd_cbs = {
        .on_color_trans_done = [](esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t *edata,
                                  void *user_ctx) -> bool {
            (void)panel;
            (void)edata;
            BaseType_t high_task_wakeup = pdFALSE;
            xSemaphoreGiveFromISR(static_cast<SemaphoreHandle_t>(user_ctx), &high_task_wakeup);
            return high_task_wakeup == pdTRUE;
        },
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(6, 1, 0)
        .on_frame_buf_complete = nullptr,
        .on_vsync              = nullptr,
#else
        .on_refresh_done = nullptr,
#endif
    };
    ret = esp_lcd_dpi_panel_register_event_callbacks(s_handles.panel, &lcd_cbs, s_handles.refresh_done);
    if (ret != ESP_OK) {
        return ret;
    }

    /* main.cpp:241 waits 100 ms for the panel to settle before the backlight */
    vTaskDelay(pdMS_TO_TICKS(100));

    s_display_ready = true;
    ESP_LOGI(TAG, "display ready (%dx%d, RGB565)", LCD_H_RES, LCD_V_RES);
    return ESP_OK;
}

esp_err_t corep4x_display_fill(uint16_t rgb565)
{
    if (s_handles.panel == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    /* lcd_clear :1698-1780 fills the panel row by row through a 1-line PSRAM
     * buffer. A full-frame PSRAM buffer is used here instead: same resulting
     * image, but one transfer instead of 480 frame waits. */
    const size_t pixels = static_cast<size_t>(LCD_H_RES) * LCD_V_RES;
    uint16_t *frame     = static_cast<uint16_t *>(heap_caps_malloc(pixels * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
    if (frame == nullptr) {
        ESP_LOGE(TAG, "Out of memory for %u byte frame buffer", static_cast<unsigned>(pixels * sizeof(uint16_t)));
        return ESP_ERR_NO_MEM;
    }
    for (size_t i = 0; i < pixels; i++) {
        frame[i] = rgb565;
    }

    esp_err_t ret = esp_lcd_panel_draw_bitmap(s_handles.panel, 0, 0, LCD_H_RES, LCD_V_RES, frame);
    if (ret == ESP_OK && s_handles.refresh_done != nullptr) {
        /* The DPI panel copies the buffer asynchronously; wait for the frame so
         * the buffer can be released. */
        xSemaphoreTake(s_handles.refresh_done, pdMS_TO_TICKS(500));
    }
    heap_caps_free(frame);
    return ret;
}

esp_err_t corep4x_display_set_brightness(uint8_t pct)
{
    /* :946-965 set_lcd_brightness - PWM1 channel 0 drives the AW9967 backlight */
    if (pct > 100) {
        pct = 100;
    }
    if (s_pyb.setPwmFrequency(50000) != M5IOE1_OK) {
        ESP_LOGE(TAG, "Failed to set backlight PWM frequency");
        return ESP_FAIL;
    }
    m5ioe1_err_t pwm_ret = s_pyb.setPwmDuty(0, pct, false, pct > 0);
    if (pwm_ret != M5IOE1_OK) {
        ESP_LOGE(TAG, "Failed to set brightness %u%%", pct);
        return ESP_FAIL;
    }
    s_pyb.setDriveMode(Pin_PYB_LCD_BL_PWM, 0);
    ESP_LOGI(TAG, "backlight %u%%", pct);
    return ESP_OK;
}

esp_err_t corep4x_display_end()
{
    /* :1359-1412 display off, panel/DBI/DSI teardown, LCD power off, PHY LDO release */
    if (s_handles.panel != nullptr) {
        esp_lcd_panel_disp_on_off(s_handles.panel, false);
        esp_lcd_panel_del(s_handles.panel);
        s_handles.panel = nullptr;
    }
    if (s_handles.dbi_io != nullptr) {
        esp_lcd_panel_io_del(s_handles.dbi_io);
        s_handles.dbi_io = nullptr;
    }
    if (s_handles.dsi_bus != nullptr) {
        esp_lcd_del_dsi_bus(s_handles.dsi_bus);
        s_handles.dsi_bus = nullptr;
    }
    if (s_handles.refresh_done != nullptr) {
        vSemaphoreDelete(s_handles.refresh_done);
        s_handles.refresh_done = nullptr;
    }
    corep4x_set_lcd_power(false);

    if (s_handles.mipi_phy_ldo != nullptr) {
        esp_err_t ret = esp_ldo_release_channel(s_handles.mipi_phy_ldo);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "MIPI DSI PHY LDO release failed: %s", esp_err_to_name(ret));
        } else {
            s_handles.mipi_phy_ldo = nullptr;
        }
    }
    s_display_ready = false;
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* Touch (CST3XX)                                                             */
/* ------------------------------------------------------------------------- */

esp_err_t corep4x_touch_begin()
{
    if (s_handles.touch != nullptr) {
        return ESP_OK;
    }
    if (!s_touch_reset_done) {
        reset_touch();
    }

    /* :2434-2491 touch_init */
    esp_lcd_panel_io_i2c_config_t tp_io_config;
    memset(&tp_io_config, 0, sizeof(tp_io_config));
    tp_io_config.dev_addr                    = ESP_LCD_TOUCH_IO_I2C_CST3XX_ADDRESS;
    tp_io_config.control_phase_bytes         = 1;
    tp_io_config.dc_bit_offset               = 0;
    tp_io_config.lcd_cmd_bits                = 8;
    tp_io_config.lcd_param_bits              = 8;
    tp_io_config.flags.dc_low_on_data        = 0;
    tp_io_config.flags.disable_control_phase = 1;
    tp_io_config.on_color_trans_done         = nullptr;
    tp_io_config.user_ctx                    = nullptr;
    tp_io_config.scl_speed_hz                = 400000;

    esp_err_t ret =
        esp_lcd_new_panel_io_i2c(static_cast<i2c_master_bus_handle_t>(s_toolbox.i2c_tools.get_i2c_master_bus_handle()),
                                 &tp_io_config, &s_handles.touch_io);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Touch I2C IO create failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* Reset is driven through M5IOE1 (Pin_PYB_TP_RST), so the driver reset pin
     * is NC; GPIO1 is only the interrupt line. */
    const esp_lcd_touch_config_t tp_cfg = {
        .x_max        = LCD_H_RES,
        .y_max        = LCD_V_RES,
        .rst_gpio_num = GPIO_NUM_NC,
        .int_gpio_num = Pin_P4_TP_INT,
        .levels =
            {
                .reset     = 0,
                .interrupt = 0,
            },
        .flags =
            {
                .swap_xy  = 0,
                .mirror_x = 1,
                .mirror_y = 1,
            },
        .process_coordinates = nullptr,
        .interrupt_callback  = nullptr,
        .user_data           = nullptr,
        .driver_data         = nullptr,
    };
    ret = esp_lcd_touch_new_i2c_cst3xx(s_handles.touch_io, &tp_cfg, &s_handles.touch);
    if (ret != ESP_OK || s_handles.touch == nullptr) {
        ESP_LOGE(TAG, "Touch driver create failed: %s", esp_err_to_name(ret));
        esp_lcd_panel_io_del(s_handles.touch_io);
        s_handles.touch_io = nullptr;
        return (ret == ESP_OK) ? ESP_FAIL : ret;
    }
    ESP_LOGI(TAG, "touch ready");
    return ESP_OK;
}

esp_err_t corep4x_touch_read(uint16_t *x, uint16_t *y, bool *pressed)
{
    if (x == nullptr || y == nullptr || pressed == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    *pressed = false;
    *x       = 0;
    *y       = 0;
    if (s_handles.touch == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = esp_lcd_touch_read_data(s_handles.touch);
    if (ret != ESP_OK) {
        return ret;
    }
    uint16_t xs[1]       = {0};
    uint16_t ys[1]       = {0};
    uint16_t strength[1] = {0};
    uint8_t count        = 0;
    if (esp_lcd_touch_get_coordinates(s_handles.touch, xs, ys, strength, &count, 1) && count > 0) {
        *x       = xs[0];
        *y       = ys[0];
        *pressed = true;
    }
    return ESP_OK;
}

esp_err_t corep4x_touch_sleep()
{
    /* :898-912 touch_enter_sleep */
    if (s_handles.touch == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t ret = esp_lcd_touch_cst3xx_enter_sleep(s_handles.touch);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Touch enter sleep failed: %s", esp_err_to_name(ret));
    }
    return ret;
}

esp_err_t corep4x_touch_reset()
{
    /* The controller runs from 3V3_L2 and is not repowered by a P4 reset, so a
     * caller that wants the power-on default state has to pulse TP_RST itself.
     * No I2C traffic is generated here. */
    return reset_touch();
}

esp_err_t corep4x_touch_low_power_scan()
{
    if (s_handles.touch == nullptr) {
        return ESP_ERR_INVALID_STATE;
    }
    /* CST3XX work mode register 0x0004: the driver's normal bring-up writes
     * 0x00 ("disable lp scan") and CST3XX_MODE_LP writes 0xAB. Unlike
     * CST3XX_MODE_DEEPSLEEP this is a scan mode, so the open-drain INT output
     * stays functional; only the scan duty cycle changes. */
    esp_err_t ret = esp_lcd_touch_cst3xx_set_workmode(s_handles.touch, CST3XX_MODE_LP);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Touch low-power scan failed: %s", esp_err_to_name(ret));
    }
    return ret;
}

/* ------------------------------------------------------------------------- */
/* IMU (LSM6DS3TR-C)                                                          */
/* ------------------------------------------------------------------------- */

namespace {

/* lsm6ds3trc_tools.h:49-59 odr_t. The chip has no 50 Hz step; the supported
 * values are 12.5, 26, 52, 104, 208, 416, 833, 1660, 3330 and 6660 Hz. */
bool odr_from_hz(int hz, lsm6ds3trc_tools::odr_t *out)
{
    switch (hz) {
        case 12:
        case 13:
            *out = lsm6ds3trc_tools::ODR_12_5HZ;
            return true;
        case 26:
            *out = lsm6ds3trc_tools::ODR_26HZ;
            return true;
        case 52:
            *out = lsm6ds3trc_tools::ODR_52HZ;
            return true;
        case 104:
            *out = lsm6ds3trc_tools::ODR_104HZ;
            return true;
        case 208:
            *out = lsm6ds3trc_tools::ODR_208HZ;
            return true;
        case 416:
            *out = lsm6ds3trc_tools::ODR_416HZ;
            return true;
        case 833:
            *out = lsm6ds3trc_tools::ODR_833HZ;
            return true;
        case 1660:
            *out = lsm6ds3trc_tools::ODR_1660HZ;
            return true;
        case 3330:
            *out = lsm6ds3trc_tools::ODR_3330HZ;
            return true;
        case 6660:
            *out = lsm6ds3trc_tools::ODR_6660HZ;
            return true;
        default:
            return false;
    }
}

}  // namespace

esp_err_t corep4x_imu_begin(int odr_hz, bool motion_irq)
{
    lsm6ds3trc_tools::odr_t odr;
    if (!odr_from_hz(odr_hz, &odr)) {
        ESP_LOGE(TAG, "Unsupported IMU ODR %d Hz", odr_hz);
        return ESP_ERR_INVALID_ARG;
    }

    /* :4321-4328 the IMU sits on the L3B rail, make sure it is powered */
    corep4x_set_l3b(true);
    vTaskDelay(pdMS_TO_TICKS(50));

    /* :4330-4346 reuse a scanned handle, otherwise let the driver probe 0x6A/0x6B */
    i2c_bus_device_handle_t imu_handle = nullptr;
    uint8_t imu_address                = 0;
    const uint8_t candidates[]         = {I2C_ADDR_LSM6DS3TRC, I2C_ADDR_LSM6DS3TRC_ALT};
    for (const uint8_t candidate : candidates) {
        imu_handle = s_toolbox.i2c_tools.get_i2c_device_handle(candidate);
        if (imu_handle != nullptr) {
            imu_address = candidate;
            break;
        }
    }
    esp_err_t ret = s_imu.init(s_toolbox.i2c_tools.get_i2c_bus_handle(), imu_handle != nullptr ? &imu_handle : nullptr,
                               imu_address);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LSM6DS3TR-C init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* :4361-4369 accelerometer and gyroscope at the requested rate */
    lsm6ds3trc_tools::sensor_config_t sensor_cfg = {};
    sensor_cfg.acc_odr                           = odr;
    sensor_cfg.gyr_odr                           = odr;
    ret                                          = s_imu.configure_sensors(sensor_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LSM6DS3TR-C configure failed: %s", esp_err_to_name(ret));
        return ret;
    }
    lsm6ds3trc_tools::sensor_type_t sensors[] = {
        lsm6ds3trc_tools::SENSOR_ACCEL,
        lsm6ds3trc_tools::SENSOR_GYRO,
    };
    ret = s_imu.enable_sensors(sensors, 2);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LSM6DS3TR-C enable failed: %s", esp_err_to_name(ret));
        return ret;
    }
    vTaskDelay(pdMS_TO_TICKS(20));

    if (motion_irq) {
        /* :4401-4423 imu_configure_motion_interrupt: ~125 mg at +/-2 g, INT1,
         * active low, open drain, latched. */
        lsm6ds3trc_tools::motion_config_t motion_cfg = {};
        motion_cfg.threshold                         = 0x04;
        motion_cfg.duration                          = 0x01;
        ret = s_imu.configure_motion_interrupt(motion_cfg, lsm6ds3trc_tools::INT_PIN_1, true, true, true);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "LSM6DS3TR-C motion interrupt setup failed: %s", esp_err_to_name(ret));
            return ret;
        }
    }

    ESP_LOGI(TAG, "IMU ready (odr=%d Hz, motion_irq=%d)", odr_hz, motion_irq ? 1 : 0);
    return ESP_OK;
}

bool corep4x_imu_is_ready()
{
    return s_imu.is_initialized();
}

esp_err_t corep4x_imu_read(float acc[3], float gyr[3])
{
    if (acc == nullptr || gyr == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!s_imu.is_initialized()) {
        return ESP_ERR_INVALID_STATE;
    }
    lsm6ds3trc_tools::sensor_data_t data = {};
    esp_err_t ret                        = s_imu.get_sensor_data(data);
    if (ret != ESP_OK) {
        return ret;
    }
    acc[0] = data.acc_x;
    acc[1] = data.acc_y;
    acc[2] = data.acc_z;
    gyr[0] = data.gyr_x;
    gyr[1] = data.gyr_y;
    gyr[2] = data.gyr_z;
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* RTC (RX8130)                                                               */
/* ------------------------------------------------------------------------- */

/* Print the RX8130 register block 0x10..0x1F before any flag is cleared. The
 * chip is coin-cell backed, so the block also shows what the previous run left
 * behind; that makes the clock, alarm and timer setup visible on the console
 * without a debugger. Layout: calendar sec/min/hour/weekday/day/month/year,
 * alarm minute/hour/week-day, timer counter, extension, flag, control0,
 * control1. */
static void log_rtc_registers(i2c_bus_device_handle_t dev)
{
    uint8_t r[16] = {};
    if (dev == nullptr || i2c_bus_read_bytes(dev, 0x10, sizeof(r), r) != ESP_OK) {
        ESP_LOGW(TAG, "RX8130 register dump failed");
        return;
    }
    ESP_LOGI(TAG,
             "RX8130 regs: time %02x:%02x:%02x %02x-%02x-%02x wd=%02x "
             "alarm %02x/%02x/%02x tcount=%02x%02x ext=%02x flag=%02x ctrl0=%02x ctrl1=%02x",
             r[2], r[1], r[0], r[6], r[5], r[4], r[3], r[7], r[8], r[9], r[11], r[10], r[12], r[13], r[14], r[15]);
}

esp_err_t corep4x_rtc_begin()
{
    /* main.cpp:145-158 */
    s_rtc_ready                        = false;
    i2c_bus_device_handle_t rtc_device = s_toolbox.i2c_tools.get_i2c_device_handle(I2C_ADDR_RTC);
    log_rtc_registers(rtc_device);
    if (!s_toolbox.rtc_rx8130.init(s_toolbox.i2c_tools.get_i2c_bus_handle(), &rtc_device, GPIO_NUM_NC)) {
        ESP_LOGE(TAG, "RX8130 init failed");
        return ESP_FAIL;
    }
    s_toolbox.rtc_rx8130.initBat();
    s_toolbox.rtc_rx8130.clearIrqFlags();
    s_rtc_ready = true;
    ESP_LOGI(TAG, "RTC ready");
    return ESP_OK;
}

bool corep4x_rtc_is_ready()
{
    return s_rtc_ready;
}

esp_err_t corep4x_rtc_read_time(struct tm *out_time)
{
    if (out_time == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(out_time, 0, sizeof(*out_time));
    s_toolbox.rtc_rx8130.getTime(out_time);
    return ESP_OK;
}

rx8130_tools &corep4x_rtc()
{
    return s_toolbox.rtc_rx8130;
}

i2c_bus_device_handle_t corep4x_rtc_device()
{
    return s_toolbox.i2c_tools.get_i2c_device_handle(I2C_ADDR_RTC);
}

esp_err_t corep4x_imu_prepare_sleep(bool keep_motion, int odr_hz)
{
    /* :4494-4568 imu_prepare_for_sleep. The reference also stops its 50 ms
     * sampling task here; this project polls the sensor, so there is no task
     * to stop. */
    if (keep_motion) {
        if (!s_imu.is_initialized()) {
            ESP_LOGI(TAG, "motion wake requested, initialising the IMU path");
            esp_err_t ret = corep4x_imu_begin(odr_hz, true);
            if (ret != ESP_OK) {
                return ret;
            }
        } else {
            /* :4520-4526 re-arm WAKE_UP + INT1 on an already active sensor */
            lsm6ds3trc_tools::odr_t odr;
            if (odr_from_hz(odr_hz, &odr)) {
                lsm6ds3trc_tools::sensor_config_t sensor_cfg = {};
                sensor_cfg.acc_odr                           = odr;
                sensor_cfg.gyr_odr                           = odr;
                s_imu.configure_sensors(sensor_cfg);
            }
            lsm6ds3trc_tools::motion_config_t motion_cfg = {};
            motion_cfg.threshold                         = 0x04;
            motion_cfg.duration                          = 0x01;
            s_imu.configure_motion_interrupt(motion_cfg, lsm6ds3trc_tools::INT_PIN_1, true, true, true);
        }
    }

    /* :4533-4534 sensor side convergence (ODR = 0 when motion is not kept) */
    if (s_imu.is_initialized()) {
        esp_err_t ret = s_imu.prepare_for_sleep(keep_motion);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "LSM6DS3TR-C prepare_for_sleep reported %s", esp_err_to_name(ret));
        }
    }

    /* INT1 is push-pull by default, i.e. a deasserted interrupt would hold the
     * line low. When the IMU is not a wake source the PM1 parks PYG0 as a
     * push-pull output high (modules/corep4x_power/corep4x_sleep_pins.cpp), so
     * the pin has to be open drain first or the two drivers fight. PP_OD is
     * CTRL3_C (0x12) bit 4. The driver copy is read-only for this project, so
     * the register is written directly - same approach as the CTRL6_C write
     * below. When the IMU was not brought up in this boot the write goes
     * through the already-scanned bus handle, so the parked state does not
     * depend on an earlier corep4x_imu_begin(). */
    if (!keep_motion) {
        i2c_bus_device_handle_t imu_dev = s_imu.device();
        if (imu_dev == nullptr) {
            imu_dev = s_toolbox.i2c_tools.get_i2c_device_handle(I2C_ADDR_LSM6DS3TRC);
            if (imu_dev == nullptr) {
                imu_dev = s_toolbox.i2c_tools.get_i2c_device_handle(I2C_ADDR_LSM6DS3TRC_ALT);
            }
        }
        uint8_t ctrl3_c = 0;
        if (imu_dev == nullptr || i2c_bus_read_byte(imu_dev, 0x12, &ctrl3_c) != ESP_OK) {
            ESP_LOGW(TAG, "LSM6DS3TR-C CTRL3_C unreadable; INT1 stays push-pull");
        } else if ((ctrl3_c & 0x10u) == 0) {
            esp_err_t ret = i2c_bus_write_byte(imu_dev, 0x12, static_cast<uint8_t>(ctrl3_c | 0x10u));
            if (ret == ESP_OK) {
                ESP_LOGI(TAG, "LSM6DS3TR-C CTRL3_C 0x%02x -> 0x%02x (INT1 open drain)", static_cast<unsigned>(ctrl3_c),
                         static_cast<unsigned>(ctrl3_c | 0x10u));
            } else {
                ESP_LOGW(TAG, "LSM6DS3TR-C CTRL3_C write reported %s", esp_err_to_name(ret));
            }
        }
    }

    /* WAKE_UP_DUR (0x5C) carries WAKE_DUR in bits [6:5] (FF_DUR5 in [7],
     * SLEEP_DUR in [4:1]). The vendored driver writes motion_config_t.duration
     * into bits [1:0] instead (lsm6ds3trc_tools.cpp:371-376, documented as
     * wake_dur[1:0] in lsm6ds3trc_tools.h:88), so the any-motion duration was
     * never programmed - it landed in SLEEP_DUR and the sensor triggered on a
     * single sample. Re-write the field where the part expects it and clear the
     * two bits the driver filled in by mistake. The driver copy is read-only
     * for this project, so the module layer corrects the register afterwards,
     * exactly like the CTRL6_C write below. */
    if (keep_motion && s_imu.is_initialized()) {
        i2c_bus_device_handle_t imu_dev = s_imu.device();
        uint8_t wake_up_dur             = 0;
        if (imu_dev == nullptr || i2c_bus_read_byte(imu_dev, 0x5C, &wake_up_dur) != ESP_OK) {
            ESP_LOGW(TAG, "LSM6DS3TR-C WAKE_UP_DUR unreadable; motion duration left as is");
        } else {
            /* Same 0x01 the call sites pass as motion_config_t.duration. */
            const uint8_t corrected = static_cast<uint8_t>((wake_up_dur & ~(0x60u | 0x03u)) | (0x01u << 5));
            if (corrected != wake_up_dur) {
                esp_err_t ret = i2c_bus_write_byte(imu_dev, 0x5C, corrected);
                if (ret == ESP_OK) {
                    ESP_LOGI(TAG, "LSM6DS3TR-C WAKE_UP_DUR 0x%02x -> 0x%02x (WAKE_DUR[6:5]=1)",
                             static_cast<unsigned>(wake_up_dur), static_cast<unsigned>(corrected));
                } else {
                    ESP_LOGW(TAG, "LSM6DS3TR-C WAKE_UP_DUR write reported %s", esp_err_to_name(ret));
                }
            }
        }
    }

    /* CTRL6_C (0x15) bit 4 XL_HM_MODE selects low-power (1) instead of
     * high-performance (0) for the accelerometer. Its reset value is 0 and the
     * vendored driver never writes the register, so the sensor runs in
     * high-performance mode in every state, which costs ~150 µA almost
     * independently of the ODR - two otherwise identical motion-wake states
     * therefore read the same current at 12.5 Hz and 52 Hz. Motion detection
     * does not need that bandwidth, so the bit is set after
     * prepare_for_sleep() left the sensor running. The awake path is not
     * affected: corep4x_imu_begin() does not touch 0x15 either. The driver
     * copy is read-only for this project, hence the direct register access
     * through the public device handle - same approach as the RX8130 arming in
     * modules/corep4x_power. */
    if (keep_motion && s_imu.is_initialized()) {
        i2c_bus_device_handle_t imu_dev = s_imu.device();
        uint8_t ctrl6_c                 = 0;
        if (imu_dev == nullptr || i2c_bus_read_byte(imu_dev, 0x15, &ctrl6_c) != ESP_OK) {
            ESP_LOGW(TAG, "LSM6DS3TR-C CTRL6_C unreadable; accelerometer mode left as is");
        } else {
            if ((ctrl6_c & 0x10u) == 0) {
                esp_err_t ret = i2c_bus_write_byte(imu_dev, 0x15, static_cast<uint8_t>(ctrl6_c | 0x10u));
                if (ret != ESP_OK) {
                    ESP_LOGW(TAG, "LSM6DS3TR-C low-power mode write reported %s", esp_err_to_name(ret));
                }
            }
            uint8_t ctrl1_xl = 0, ctrl2_g = 0, ctrl6_c_rb = 0;
            uint8_t tap_cfg = 0, wake_ths = 0, wake_dur = 0, md1_cfg = 0;
            const bool snap_ok = i2c_bus_read_byte(imu_dev, 0x10, &ctrl1_xl) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x11, &ctrl2_g) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x15, &ctrl6_c_rb) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x58, &tap_cfg) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x5B, &wake_ths) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x5C, &wake_dur) == ESP_OK &&
                                 i2c_bus_read_byte(imu_dev, 0x5E, &md1_cfg) == ESP_OK;
            if (snap_ok) {
                ESP_LOGI(TAG,
                         "IMU regs: CTRL1_XL=0x%02x CTRL2_G=0x%02x CTRL6_C=0x%02x "
                         "TAP_CFG=0x%02x WAKE_UP_THS=0x%02x WAKE_UP_DUR=0x%02x "
                         "MD1_CFG=0x%02x",
                         static_cast<unsigned>(ctrl1_xl), static_cast<unsigned>(ctrl2_g),
                         static_cast<unsigned>(ctrl6_c_rb), static_cast<unsigned>(tap_cfg),
                         static_cast<unsigned>(wake_ths), static_cast<unsigned>(wake_dur),
                         static_cast<unsigned>(md1_cfg));
            } else {
                ESP_LOGW(TAG, "LSM6DS3TR-C register snapshot incomplete");
            }
        }
    }

    /* :4544-4564 PM1 GPIO0 routing for the IMU interrupt */
    if (keep_motion) {
        s_pm1.gpioSetFunc(PYG0_IMU_INT, M5PM1_GPIO_FUNC_GPIO);
        s_pm1.gpioSetMode(PYG0_IMU_INT, M5PM1_GPIO_MODE_INPUT);
        s_pm1.gpioSetPull(PYG0_IMU_INT, M5PM1_GPIO_PULL_UP);
        s_pm1.gpioSetWakeEnable(PYG0_IMU_INT, true);
        s_pm1.gpioSetWakeEdge(PYG0_IMU_INT, M5PM1_GPIO_WAKE_FALLING);
        s_pm1.irqSetGpioMask(M5PM1_IRQ_GPIO0, M5PM1_IRQ_MASK_DISABLE);
    } else {
        s_pm1.gpioSetWakeEnable(PYG0_IMU_INT, false);
        s_pm1.irqSetGpioMask(M5PM1_IRQ_GPIO0, M5PM1_IRQ_MASK_ENABLE);
        s_pm1.irqClearGpioAll();
        s_pm1.gpioSetFunc(PYG0_IMU_INT, M5PM1_GPIO_FUNC_GPIO);
        s_pm1.gpioSetMode(PYG0_IMU_INT, M5PM1_GPIO_MODE_INPUT);
        s_pm1.gpioSetPull(PYG0_IMU_INT, M5PM1_GPIO_PULL_NONE);
    }
    return ESP_OK;
}

esp_err_t corep4x_touch_power_down()
{
    /* :1338-1357.
     *
     * A controller that was never brought up in this boot would stay in its
     * power-on state, and TP_RST is no longer held low (schematic change note
     * 4: open drain plus R105 100K). That state was measured at ~2.6 mA on
     * this board, so the controller has to be put down with its own DEEPSLEEP
     * command. Bring the driver up on demand when the caller did not; the
     * normal application flow already has it up and this is then a no-op. */
    if (s_handles.touch == nullptr) {
        esp_err_t bringup = corep4x_touch_begin();
        if (bringup != ESP_OK) {
            ESP_LOGW(TAG, "Touch bring-up for the DEEPSLEEP command failed (%s)", esp_err_to_name(bringup));
        }
    }
    if (s_handles.touch != nullptr) {
        corep4x_touch_sleep();
        esp_lcd_touch_del(s_handles.touch);
        s_handles.touch = nullptr;
    } else {
        /* The controller cannot be reached, so hold it in reset: that is the
         * only defined low-current state left without a DEEPSLEEP command. */
        s_pyb.pinMode(Pin_PYB_TP_RST, OUTPUT);
        s_pyb.setDriveMode(Pin_PYB_TP_RST, M5IOE1_DRIVE_OPENDRAIN);
        s_pyb.digitalWrite(Pin_PYB_TP_RST, LOW);
    }
    if (s_handles.touch_io != nullptr) {
        esp_lcd_panel_io_del(s_handles.touch_io);
        s_handles.touch_io = nullptr;
    }
    /* TP_RST is deliberately not driven low on the normal path. Schematic
     * change note 4 keeps the line open drain with R105 100K to the touch
     * supply, and corep4x_board_begin() already released it; holding it high is
     * the level the 100K defines, while the DEEPSLEEP command above is what puts
     * the controller down. */

    /* TP_INT must not be driven by the P4 while the controller is asleep. */
    gpio_num_t tp_int = static_cast<gpio_num_t>(Pin_P4_TP_INT);
    gpio_reset_pin(tp_int);
    gpio_set_direction(tp_int, GPIO_MODE_INPUT);
    gpio_pullup_dis(tp_int);
    gpio_pulldown_dis(tp_int);
    return ESP_OK;
}

/* ------------------------------------------------------------------------- */
/* Audio (ES8311 DAC + ES7210 ADC)                                            */
/* ------------------------------------------------------------------------- */

namespace {

/* PA rail control for audio_tools. The reference registers this once during
 * board init (m5_corep4_component.cpp:701) with a callback that ends in
 * set_audio_pa_power() (:938-944 = PYB_SPK_PWR_EN high/low). audio_tools is
 * board-agnostic and rejects set_pa_power()/enable_pa_after_delay() with
 * "Audio PA power callback is not registered" until the callback exists, which
 * left the amplifier powered down while playback kept running. The IOE input
 * register is read back so the log carries the actual pin level. */
esp_err_t audio_pa_power_control(void *, bool on)
{
    esp_err_t ret = corep4x_set_audio_pa(on);
    ESP_LOGI(TAG, "PA power %s, SPK_PWR_EN readback=%d", on ? "on" : "off", s_pyb.digitalRead(Pin_PYB_SPK_PWR_EN));
    return ret;
}

/* Full-scale 1 kHz sine loudspeaker load.
 *
 * The reference repo plays PCM files (main.cpp:257-278 is the loop-forever
 * example; :270-272 plays a 10 s 440 Hz asset). That path cannot drive a
 * full-load item: every play_audio_file()/play_audio_buffer() call ends with
 * volume -> 10 %, 20 ms settle, 200 ms of silence and volume restore
 * (audio_playback.cpp:2078-2083 and :2233-2238), so a 4 s prompt loop carries
 * ~220 ms of gap plus a fade per period, and the 4 s startup prompt is a
 * decaying chime at about -23 dBFS RMS. Both keep the speaker at a small
 * fraction of its rated output.
 *
 * The tone is therefore generated here and written straight to the codec:
 *   - format follows the codec bring-up at main.cpp:160-192, i.e.
 *     AUDIO_SAMPLE_RATE_16K with I2S_DATA_BIT_WIDTH_32BIT in stereo (the
 *     ES8311 is opened for 2 channels in corep4x_audio_begin());
 *   - 1 kHz at 16 kHz is exactly 16 frames per period, so 1 s = 16000 frames
 *     = 1000 whole periods: repeating the buffer has no phase jump at all;
 *   - each sample is left justified into the 32-bit slot the same way
 *     audio_playback.cpp:552 converts int16 -> int32 (sample * 65536);
 *   - peak 32767 = 0 dBFS with 1 LSB of headroom, so the DAC cannot clip.
 * Writing in 50 ms chunks keeps the I2S DMA fed continuously, so the PA stays
 * on and the tone runs without a seam for the whole measurement window.
 *
 * Envelope: the amplifier must not be handed a full-scale signal at the moment
 * its PA pin goes high (2026-11-28: the first boot with this tone tripped the
 * brownout detector right after "PA power on"). The task therefore waits for
 * the PA readback first and then rises 0 -> 50 % -> 100 % over 2 s, which is
 * outside the measurement window (settle is 8-10 s). */
constexpr uint32_t kLoadToneHz        = 1000;
constexpr size_t kLoadChannels        = AUDIO_CHANNELS_STEREO;
constexpr size_t kLoadBytesPerFrame   = kLoadChannels * sizeof(int32_t);
constexpr size_t kLoadFramesPerPeriod = AUDIO_SAMPLE_RATE_16K / kLoadToneHz; /* 16 */
constexpr size_t kLoadBufferFrames    = AUDIO_SAMPLE_RATE_16K;               /* 1 s */
constexpr size_t kLoadBufferBytes     = kLoadBufferFrames * kLoadBytesPerFrame;
constexpr size_t kLoadChunkFrames     = 800; /* 50 ms of audio per codec write */
constexpr int32_t kLoadPeak           = 32767;
constexpr size_t kLoadRampBuffers     = 2; /* 0->50 %, 50->100 % */

int32_t *s_load_tone_buffer   = nullptr;
TaskHandle_t s_load_tone_task = nullptr;

/* One second of 1 kHz tone whose envelope goes from `gain_start` to `gain_end`. */
void fill_load_tone(int32_t *buffer, double gain_start, double gain_end)
{
    for (size_t frame = 0; frame < kLoadBufferFrames; ++frame) {
        const double angle = 2.0 * 3.14159265358979323846 * static_cast<double>(frame % kLoadFramesPerPeriod) /
                             static_cast<double>(kLoadFramesPerPeriod);
        const double gain =
            gain_start + (gain_end - gain_start) * static_cast<double>(frame) / static_cast<double>(kLoadBufferFrames);
        const int32_t sample = static_cast<int32_t>(std::lrint(std::sin(angle) * kLoadPeak * gain));
        const int32_t slot   = sample * 65536;
        for (size_t ch = 0; ch < kLoadChannels; ++ch) {
            buffer[frame * kLoadChannels + ch] = slot;
        }
    }
}

/* True once the PA rail reads back high (the callback in
 * corep4x_audio_begin() pulls it up 500 ms after the codec is up). */
bool wait_for_pa_on(uint32_t timeout_ms)
{
    for (uint32_t waited = 0; waited <= timeout_ms; waited += 20) {
        if (s_pyb.digitalRead(Pin_PYB_SPK_PWR_EN) != 0) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    return false;
}

void audio_load_task(void *)
{
    esp_codec_dev_handle_t device = s_toolbox.audio.get_play_device_handle();
    if (device == nullptr) {
        ESP_LOGE(TAG, "tone load: codec device not ready");
        s_load_tone_task = nullptr;
        vTaskDelete(nullptr);
        return;
    }
    if (s_toolbox.audio.get_bits_per_sample() != I2S_DATA_BIT_WIDTH_32BIT ||
        s_toolbox.audio.get_tx_channels() != AUDIO_CHANNELS_STEREO) {
        ESP_LOGE(TAG, "tone load: unexpected codec format (bits=%d channels=%d)",
                 static_cast<int>(s_toolbox.audio.get_bits_per_sample()),
                 static_cast<int>(s_toolbox.audio.get_tx_channels()));
    }

    if (!wait_for_pa_on(3000)) {
        ESP_LOGW(TAG, "tone load: PA readback still low, starting the envelope anyway");
    } else {
        ESP_LOGI(TAG, "tone load: PA on, raising envelope 0->50->100 %% over %u s",
                 static_cast<unsigned>(kLoadRampBuffers));
    }

    fill_load_tone(s_load_tone_buffer, 0.0, 0.5);
    size_t ramp_left = kLoadRampBuffers;

    const size_t chunk_bytes = kLoadChunkFrames * kLoadBytesPerFrame;
    size_t offset            = 0;
    for (;;) {
        const uint8_t *chunk = reinterpret_cast<const uint8_t *>(s_load_tone_buffer) + offset;
        int ret              = esp_codec_dev_write(device, const_cast<uint8_t *>(chunk), static_cast<int>(chunk_bytes));
        if (ret != ESP_CODEC_DEV_OK) {
            /* Keep the stream moving: the DMA keeps the last chunk playing, so
             * retrying the same chunk would repeat it and break the phase. */
            ESP_LOGW(TAG, "tone load: codec write failed (%d)", ret);
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        offset += chunk_bytes;
        if (offset >= kLoadBufferBytes) {
            offset = 0;
            if (ramp_left > 0) {
                --ramp_left;
                if (ramp_left > 0) {
                    fill_load_tone(s_load_tone_buffer, 0.5, 1.0);
                } else {
                    fill_load_tone(s_load_tone_buffer, 1.0, 1.0);
                    ESP_LOGI(TAG, "tone load: envelope at 100 %%, tone is full scale");
                }
            }
        }
    }
}

}  // namespace

esp_err_t corep4x_audio_begin()
{
    if (s_audio_ready) {
        return ESP_OK;
    }

    /* main.cpp:87-91 rail on, PA kept off until the DAC is stable */
    corep4x_set_audio_chip_power(true);
    /* m5_corep4_component.cpp:701 registers the PA callback during board init;
     * audio_tools has no board knowledge of its own, so without this line every
     * set_pa_power() call fails and the speaker stays mute. */
    s_toolbox.audio.set_pa_power_callback(audio_pa_power_control, nullptr);
    s_toolbox.audio.set_pa_power(false);

    /* main.cpp:161-165 pin map and I2S/codec bring-up */
    s_toolbox.audio.set_i2s_pin_config(Pin_P4_I2S_BCLK_PIN, Pin_P4_I2S_MCLK_PIN, Pin_P4_I2S_DATA_IN_PIN,
                                       Pin_P4_I2S_DATA_OUT_PIN, Pin_P4_I2S_DATA_WS_PIN, Pin_P4_I2S_PWR_EN);
    esp_err_t ret = s_toolbox.audio.audio_system_init(s_toolbox.i2c_tools.get_i2c_master_bus_handle(), I2S_NUM_0,
                                                      AUDIO_SAMPLE_RATE_16K, I2S_DATA_BIT_WIDTH_32BIT);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "audio_system_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* main.cpp:167-169 ES7210 must run in TDM mode for the four microphones */
    ret = s_toolbox.audio.es8311_init(AUDIO_CHANNELS_STEREO, ES8311_MODE_DAC);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "es8311_init failed: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = s_toolbox.audio.es7210_init(AUDIO_CHANNELS_STEREO, AUDIO_MIC_CHANNEL_ALL, ES7210_TDM_ENABLED);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "es7210_init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    /* main.cpp:170-184 levels, PA delay, microphone gains */
    s_toolbox.audio.set_volume(80.0f);
    s_toolbox.audio.set_record_gain(30.0f);
    s_toolbox.audio.enable_pa_after_delay(500);
    s_toolbox.audio.es7210_set_mic_channel_gain(AUDIO_MIC_CHANNEL_1, ES7210_MIC_GAIN_27DB);
    s_toolbox.audio.es7210_set_mic_channel_gain(AUDIO_MIC_CHANNEL_2, ES7210_MIC_GAIN_27DB);
    s_toolbox.audio.es7210_set_mic_channel_gain(AUDIO_MIC_CHANNEL_3, ES7210_MIC_GAIN_33DB);
    s_toolbox.audio.es7210_set_mic_channel_gain(AUDIO_MIC_CHANNEL_4, ES7210_MIC_GAIN_27DB);
    s_toolbox.audio.es7210_set_mic_channel_mute(AUDIO_MIC_CHANNEL_1, false);
    s_toolbox.audio.es7210_set_mic_channel_mute(AUDIO_MIC_CHANNEL_2, false);
    s_toolbox.audio.es7210_set_mic_channel_mute(AUDIO_MIC_CHANNEL_3, false);
    s_toolbox.audio.es7210_set_mic_channel_mute(AUDIO_MIC_CHANNEL_4, false);

    s_audio_ready = true;
    ESP_LOGI(TAG, "audio ready");
    return ESP_OK;
}

esp_err_t corep4x_audio_set_volume(float pct)
{
    if (pct < 0.0f) {
        pct = 0.0f;
    } else if (pct > 100.0f) {
        pct = 100.0f;
    }
    esp_err_t ret = s_toolbox.audio.set_volume(pct);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "set_volume(%.0f) failed: %s", pct, esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "volume %.0f%%", pct);
    return ESP_OK;
}

esp_err_t corep4x_audio_play_loop()
{
    if (!s_audio_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    if (s_load_tone_task != nullptr) {
        return ESP_OK;
    }
    if (s_load_tone_buffer == nullptr) {
        /* Prefer PSRAM (1 s of stereo 32-bit slots = 128000 bytes); the audio
         * component's own streaming chunks are allocated the same way
         * (audio_playback.cpp:363-375), so the i2s write path is known to accept
         * it. Fall back to internal RAM if PSRAM is not mapped. */
        s_load_tone_buffer =
            static_cast<int32_t *>(heap_caps_malloc(kLoadBufferBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (s_load_tone_buffer == nullptr) {
            s_load_tone_buffer =
                static_cast<int32_t *>(heap_caps_malloc(kLoadBufferBytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        }
        if (s_load_tone_buffer == nullptr) {
            ESP_LOGE(TAG, "tone load: cannot allocate %u bytes", static_cast<unsigned>(kLoadBufferBytes));
            return ESP_ERR_NO_MEM;
        }
        /* The buffer content is filled by audio_load_task(): it waits for the PA
         * and starts with the rising envelope. */
    }
    /* main.cpp:257-278 loops the playback; here the tone runs in its own task so
     * the caller stays free to keep the state running. */
    if (xTaskCreate(audio_load_task, "audio_load", 4096, nullptr, 5, &s_load_tone_task) != pdPASS) {
        s_load_tone_task = nullptr;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "tone load: %u Hz sine at 0 dBFS, %u ch, %u Hz, looping 1 s (%u whole periods)",
             static_cast<unsigned>(kLoadToneHz), static_cast<unsigned>(kLoadChannels),
             static_cast<unsigned>(AUDIO_SAMPLE_RATE_16K),
             static_cast<unsigned>(kLoadBufferFrames / kLoadFramesPerPeriod));
    return ESP_OK;
}

esp_err_t corep4x_audio_end(bool for_deep_sleep)
{
    if (!s_audio_ready) {
        return ESP_OK;
    }
    /* Stop the tone writer before the codec data interface goes away. */
    if (s_load_tone_task != nullptr) {
        vTaskDelete(s_load_tone_task);
        s_load_tone_task = nullptr;
    }
    if (s_load_tone_buffer != nullptr) {
        heap_caps_free(s_load_tone_buffer);
        s_load_tone_buffer = nullptr;
    }
    s_toolbox.audio.cancel_pending_pa_enable();
    /* m5_corep4_component.cpp:1414-1418 turns the PA rail off before the audio
     * chip rail; audio_system_deinit() does not touch the PA itself. */
    esp_err_t pa_ret = s_toolbox.audio.set_pa_power(false);
    if (pa_ret != ESP_OK) {
        ESP_LOGW(TAG, "PA off failed: %s", esp_err_to_name(pa_ret));
    }
    esp_err_t ret = s_toolbox.audio.audio_system_deinit(for_deep_sleep);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "audio_system_deinit failed: %s", esp_err_to_name(ret));
    }
    s_audio_ready = false;
    return ret;
}
