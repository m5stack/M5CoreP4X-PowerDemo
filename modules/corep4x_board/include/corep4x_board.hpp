/*
 * Board-level hardware services for the CoreP4X power project.
 *
 * The interface below is frozen for the test projects. Functions may be added,
 * existing signatures must not change. Every function documents the reference
 * implementation it was ported from with `file:line` ranges taken from
 * M5CoreP4X-UserDemo @ cd1e1bd0.
 */
#pragma once

#include <ctime>
#include <cstdint>

#include "esp_err.h"
#include "driver/i2c_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_lcd_types.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_touch.h"
#include "esp_ldo_regulator.h"
#include "i2c_bus.h"

#include "M5PM1.h"
#include "M5IOE1.h"
#include "ic_rx8130.h"

/* ------------------------------------------------------------------------- */
/* Lifecycle                                                                  */
/* ------------------------------------------------------------------------- */

/** Bring up I2C, M5IOE1 (PYB) and M5PM1 and release the sleep-held reset
 *  pins. Ported from m5_corep4_component.cpp:677-739 (init) without NVS, netif
 *  and UI, plus the unhold part of gpio_init :1080-1085 (:210-231). */
esp_err_t corep4x_board_begin();

/** M5PM1 driver instance. */
M5PM1& corep4x_pm1();

/** M5IOE1 (PYB) driver instance. */
M5IOE1& corep4x_ioe();

/** Internal I2C bus handle used by every on-board device. */
i2c_bus_handle_t corep4x_i2c_bus();

/* ------------------------------------------------------------------------- */
/* Power rails (m5_corep4_component.cpp:864-1078)                             */
/* ------------------------------------------------------------------------- */

esp_err_t corep4x_set_l3b(bool on);              /* :967  set_pyb_l3b_power */
esp_err_t corep4x_set_lcd_power(bool on);        /* :864  set_lcd_power */
esp_err_t corep4x_set_audio_chip_power(bool on); /* :930 set_audio_chip_power */
esp_err_t corep4x_set_audio_pa(bool on);         /* :938  set_audio_pa_power */
esp_err_t corep4x_set_grove(bool on);            /* :984  set_grove_power */
esp_err_t corep4x_set_p4usbc(bool on);           /* :1061 set_p4usbc_power */
esp_err_t corep4x_set_usba(bool on);             /* :976  set_pyb_usba_power */
esp_err_t corep4x_set_m5bus(bool on);            /* :1069 set_m5bus_power */
esp_err_t corep4x_set_charge_enable(bool on);    /* :992  set_charge_current */

/** Print one "what mode is every always-powered chip actually in" line for the
 *  M5PM1 supply configuration and the M5IOE1 pin state. Callers must invoke it
 *  before test_support_state_entered(), which is where the console is released
 *  and the sleep sequence starts; it reads registers only and changes nothing. */
esp_err_t corep4x_log_power_registers();

/* ------------------------------------------------------------------------- */
/* Display (MIPI-DSI ST7102)                                                  */
/* ------------------------------------------------------------------------- */

/** Reset pulse, LDO, DSI bus, DBI IO and panel bring-up in the order used by
 *  main.cpp:236-243: reset_lcd :873, reset_touch :887, lcd_init :1596. */
esp_err_t corep4x_display_begin();

/** Fill the whole panel with one RGB565 colour (lcd_clear :1698-1780). */
esp_err_t corep4x_display_fill(uint16_t rgb565);

/** Backlight duty in percent (set_lcd_brightness :946). */
esp_err_t corep4x_display_set_brightness(uint8_t pct);

/** Display off, delete panel/DBI/DSI, drop LCD power and the MIPI PHY LDO
 *  (m5_corep4_component.cpp:1359-1412). */
esp_err_t corep4x_display_end();

/* ------------------------------------------------------------------------- */
/* Touch (CST3XX)                                                             */
/* ------------------------------------------------------------------------- */

/** Create the I2C touch IO and driver (touch_init :2434). */
esp_err_t corep4x_touch_begin();

/** Read one point. `pressed` is false when no point is reported. */
esp_err_t corep4x_touch_read(uint16_t* x, uint16_t* y, bool* pressed);

/** Put the touch controller into its deep-sleep mode (touch_enter_sleep :898). */
esp_err_t corep4x_touch_sleep();

/** Pulse TP_RST (100 ms low, open drain) without any I2C traffic. Leaves the
 *  controller in its power-on default state, which is what the reset-released
 *  measurement baseline needs: the controller is fed from 3V3_L2 and therefore
 *  keeps whatever state the previous firmware left it in unless it is reset. */
esp_err_t corep4x_touch_reset();

/** Keep the controller touch-detectable but on the low-power scan
 *  (CST3XX_MODE_LP, register 0x0004 = 0xAB). This is the mode the vendor
 *  driver exposes instead of the normal report mode; it lowers the scan duty
 *  cycle without issuing the DEEPSLEEP command. */
esp_err_t corep4x_touch_low_power_scan();

/* ------------------------------------------------------------------------- */
/* IMU (LSM6DS3TR-C)                                                          */
/* ------------------------------------------------------------------------- */

/** Init the accelerometer and gyroscope at `odr_hz` (imu_init :4309). When
 *  `motion_irq` is true the any-motion interrupt is armed on INT1
 *  (imu_configure_motion_interrupt :4401). Supported rates are the driver
 *  enum in otool_lsm6ds3trc/include/lsm6ds3trc_tools.h:49-59. */
esp_err_t corep4x_imu_begin(int odr_hz, bool motion_irq);

/** Read one sample; `acc` is in g and `gyr` in deg/s. */
esp_err_t corep4x_imu_read(float acc[3], float gyr[3]);

/** True once corep4x_imu_begin() initialised the sensor. Lets the power layer
 *  park the sensor at ODR = 0 before a rail is removed instead of relying on
 *  the lazy init inside corep4x_imu_prepare_sleep(). */
bool corep4x_imu_is_ready();

/* ------------------------------------------------------------------------- */
/* RTC (RX8130)                                                               */
/* ------------------------------------------------------------------------- */

/** Init the RX8130 (main.cpp:145-158). */
esp_err_t corep4x_rtc_begin();

/** Read the RTC calendar (main.cpp:143-157, rx8130_tools::getTime). */
esp_err_t corep4x_rtc_read_time(struct tm* out_time);

/** True once corep4x_rtc_begin() succeeded. rx8130_tools has no such query, so
 *  the board tracks it here; the power layer uses it as the "already init"
 *  guard before arming the RX8130 (reference :6491-6503 does the init inline). */
bool corep4x_rtc_is_ready();

/** RTC driver instance, used by modules/corep4x_power to arm the RX8130. */
rx8130_tools& corep4x_rtc();

/** I2C device handle of the RX8130 (bus, device address I2C_ADDR_RTC), for the
 *  register accesses the vendored driver has no public API for; the power layer
 *  programs the alarm minute with it. Null before corep4x_board_begin(). */
i2c_bus_device_handle_t corep4x_rtc_device();

/** Prepare the IMU for a low-power state (m5_corep4_component.cpp:4494-4568).
 *  When `keep_motion` is true the any-motion interrupt stays armed at `odr_hz`,
 *  otherwise the sensor is suspended (ODR = 0) and PM1 GPIO0 is released. */
esp_err_t corep4x_imu_prepare_sleep(bool keep_motion, int odr_hz);

/** Touch sleep plus reset-line handling used before the rails are removed
 *  (m5_corep4_component.cpp:1338-1357): TP_RST driven low open-drain, TP_INT
 *  left floating. */
esp_err_t corep4x_touch_power_down();

/* ------------------------------------------------------------------------- */
/* Wi-Fi (ESP32-C6 through esp-hosted)                                        */
/* The three functions below are implemented by modules/corep4x_wifi so that  */
/* projects that do not use Wi-Fi never link esp-hosted.                      */
/* ------------------------------------------------------------------------- */

esp_err_t corep4x_wifi_begin();
esp_err_t corep4x_wifi_connect(const char* ssid, const char* pass, uint32_t timeout_ms);
esp_err_t corep4x_wifi_scan_once(uint16_t* ap_count);

/* ------------------------------------------------------------------------- */
/* Audio (ES8311 + ES7210)                                                    */
/* ------------------------------------------------------------------------- */

/** Pins, codecs and volume setup from main.cpp:159-192. */
esp_err_t corep4x_audio_begin();
esp_err_t corep4x_audio_set_volume(float pct);

/** Start the loudspeaker load: a continuous 0 dBFS 1 kHz sine at the codec
 *  format (16 kHz, stereo, 32-bit slots), written to the codec in 50 ms chunks
 *  from a 1 s buffer that holds exactly 1000 whole periods, so the loop has no
 *  seam and the PA stays on. Used by the full-load item. */
esp_err_t corep4x_audio_play_loop();

/** Deinit the audio subsystem before sleep (m5_corep4_component.cpp:1280-1298). */
esp_err_t corep4x_audio_end(bool for_deep_sleep);

/* ------------------------------------------------------------------------- */
/* Handles owned by the board and consumed by modules/corep4x_power.          */
/* ------------------------------------------------------------------------- */

struct corep4x_board_handles_t {
    esp_lcd_panel_handle_t panel;
    esp_lcd_panel_io_handle_t dbi_io;
    esp_lcd_dsi_bus_handle_t dsi_bus;
    esp_ldo_channel_handle_t mipi_phy_ldo;
    esp_lcd_touch_handle_t touch;
    esp_lcd_panel_io_handle_t touch_io;
    SemaphoreHandle_t refresh_done;
};

const corep4x_board_handles_t& corep4x_board_handles();
