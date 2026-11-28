# M5Stack CoreP4X Power Demo

[English](README.md) | [简体中文](README_CN.md)

## Overview

This repository contains independent ESP-IDF firmware projects for measuring the power consumption of
the M5Stack CoreP4X (SKU C157, hardware v0.7), a device built around the ESP32-P4. Each test is built
and flashed separately, starts automatically after boot, and then holds exactly one operating state,
so the whole-device current can be measured at the battery connector.

The collection covers 23 states in 19 projects: the L0/L1/L2 low-power levels and their wake sources,
display and backlight loads, IMU sampling, the Wi-Fi station modes and the combined full-load case.
Every state is characterised at two supply points, 3.7 V and 4.2 V.

The board is built around an ESP32-P4 with 16 MB flash and PSRAM, a 2.0-inch 480x480 MIPI-DSI panel, a
CST3XX touch controller, an LSM6DS3TR-C IMU, an RX8130CE RTC, an M5PM1 power-management IC and an
M5IOE1 I/O expander. The P4 itself has no radio: every Wi-Fi state uses the **Stamp-AddOn C6 For P4**
expansion module (ESP32-C6 over ESP-Hosted on SDIO), and each Wi-Fi entry below names that module as a
measurement condition.

The projects are based on ESP-IDF 6.1. Generated `build/` and `sdkconfig` are local artifacts and are
not versioned.

> **Full-load note:** `tests/full_load` runs continuous Wi-Fi scanning, the display at 100 %
> brightness and audio at 100 % volume at the same time. Keep the supply within its rated current,
> keep the board within its thermal limit (60 °C) and be ready to remove the load at any moment; once
> started, the load runs until the board is powered down.

## Hardware

| Component | Detail |
|---|---|
| SoC | ESP32-P4 at up to 400 MHz, with PSRAM clocked at 250 MHz |
| Flash / memory | 16 MB flash; PSRAM retained in deep sleep |
| Display | 2.0-inch MIPI-DSI 480x480 panel (ST7102) with an AW9967 backlight driver; the `LCD_3V3_L3` rail is switched by an MT9700 through `PYB_LCD_PWR_EN` |
| Touch | CST3XX at I2C address 0x58, interrupt on GPIO1 (LP GPIO); powered from the always-on `3V3_L2` rail, so it keeps running while the LCD rail is off |
| IMU | LSM6DS3TR-C at I2C 0x6A/0x6B, interrupt routed to M5PM1 GPIO0; powered from `3V3_OUT_LDO`, i.e. the L1 domain |
| RTC | RX8130CE at I2C 0x32, powered from `3V3_L0`; interrupt to M5PM1 GPIO4, which reaches the P4 on GPIO0 |
| Audio | ES8311 DAC (0x18), AW8737A speaker amplifier, ES7210 ADC (0x40) and two microphones; the `AU_VBUS_L3` rail is switched by an MT9700 through `PYB_AU_PWR_EN`, the speaker rail by `PYB_SPK_PWR_EN` |
| Wi-Fi | **Stamp-AddOn C6 For P4** expansion module: ESP32-C6 over ESP-Hosted on SDIO (CLK 43, CMD 44, D0-D3 45-48, RESET 42, WAKE 40). The ESP32-P4 itself has no radio |
| PMIC | M5PM1 at I2C 0x6E: gates every peripheral rail, implements the L0/L1 shutdown levels and the LDO hold, and takes the RTC and IMU interrupt lines as wake inputs |
| IO expander | M5IOE1 ("PYB") drives the rail enables (`PYB_L3B_EN`, LCD, audio, speaker, USB outputs, Grove) and the microSD detect input |
| Console and flashing | USB-Serial-JTAG on D+ GPIO25 / D- GPIO24, brought out on the Type-C flashing port J1 |
| Supply input | J9 battery connector (VBAT) with an LGS4056 charger; charging is disabled in firmware for every measurement |
| Other peripherals | microSD in SPI mode (CS 50, MOSI 7, MISO 8, CLK 10), IR TX GPIO49 / RX GPIO13, and an IP101GRI 100 Mbit RMII PHY on the `P4_3V3_L3B` rail; no measured state drives them |

## Power Test Results

Power consumption is the average whole-board input current. Every value is measured at the battery
connector, with the battery removed and the board fed at 3.7 V or 4.2 V; charging is disabled in
firmware. For low-power states the value is the stable segment of the capture; for load states it is
the average over the whole capture.

Device states are abbreviated in this table; use the details link for the complete configuration.
Every state directory provides `README.md` and `README_CN.md`; the Chinese version keeps the same
sections and values.

| Test scenario | Device / operating state | Avg. current at 3.7 V | Avg. current at 4.2 V | Details |
|---|---|---:|---:|---|
| L0 shutdown | M5PM1: L0 shutdown with the LDO hold released; only the always-on `3V3_L0` domain (M5PM1, RX8130CE) stays powered<br>ESP32-P4, LCD, touch, audio, IMU, microSD, C6: unpowered | 8.8 µA | 9.5 µA | [Details](tests/l0_shutdown/README.md) |
| L1 standby | M5PM1: L1 standby with the LDO hold kept; the `3V3_OUT_LDO` domain stays powered<br>LSM6DS3TR-C: parked, ODR = 0<br>ESP32-P4, LCD, touch, audio, C6: unpowered | 13.0 µA | 17.2 µA | [Details](tests/l1_standby/README.md) |
| L2 deep sleep | ESP32-P4: deep sleep with PSRAM retained<br>M5PM1: every controlled rail off; C6 held in reset<br>Wake sources: none | 492.0 µA | 466.7 µA | [Details](tests/l2_deep_sleep/README.md) |
| RTC alarm wake from deep sleep | ESP32-P4: deep sleep, woken by the RX8130CE alarm<br>RX8130CE: alarm armed on the always-on domain<br>M5PM1: GPIO4 wake enabled; other rails off | 500.4 µA | 466.2 µA | [Details](tests/rtc_alarm_wake_l2/README.md) |
| RTC timer wake from deep sleep | ESP32-P4: deep sleep, woken by the RX8130CE 16-bit timer (auto reload)<br>RX8130CE: timer armed on the always-on domain<br>M5PM1: GPIO4 wake enabled; other rails off | 501.1 µA | 465.4 µA | [Details](tests/rtc_timer_wake_l2/README.md) |
| Shutdown with RTC alarm wake | M5PM1: L0 shutdown with the LDO hold released<br>RX8130CE: alarm armed; the whole board is powered up periodically<br>ESP32-P4: unpowered between wakes | 8.7 µA | 9.5 µA | [Details](tests/rtc_alarm_wake_shutdown/README.md) |
| Shutdown with RTC timer wake | M5PM1: L0 shutdown with the LDO hold released<br>RX8130CE: 16-bit timer armed; the whole board is powered up periodically<br>ESP32-P4: unpowered between wakes | 8.8 µA | 9.5 µA | [Details](tests/rtc_timer_wake_shutdown/README.md) |
| IMU motion wake from deep sleep, 52 Hz | ESP32-P4: deep sleep<br>LSM6DS3TR-C: accelerometer at 52 Hz, any-motion to M5PM1 GPIO0<br>Board held still during the measurement | 527.6 µA | 490.9 µA | [Details](tests/imu_wake_l2/README.md) |
| IMU motion wake from deep sleep, 12.5 Hz | ESP32-P4: deep sleep<br>LSM6DS3TR-C: accelerometer at 12.5 Hz, any-motion to M5PM1 GPIO0<br>Board held still during the measurement | 508.2 µA | 474.3 µA | [Details](tests/imu_wake_l2/README.md) |
| IMU motion wake from L1 standby, 52 Hz | M5PM1: L1 standby with the LDO hold kept<br>LSM6DS3TR-C: accelerometer at 52 Hz, any-motion wake<br>ESP32-P4: unpowered | 38.8 µA | 39.4 µA | [Details](tests/imu_wake_l1/README.md) |
| IMU motion wake from L1 standby, 12.5 Hz | M5PM1: L1 standby with the LDO hold kept<br>LSM6DS3TR-C: accelerometer at 12.5 Hz, any-motion wake<br>ESP32-P4: unpowered | 22.0 µA | 22.3 µA | [Details](tests/imu_wake_l1/README.md) |
| Touch wake from deep sleep | ESP32-P4: deep sleep<br>CST3XX: powered from `3V3_L2`, touch interrupt armed<br>LCD rail and backlight: off | 1.02 mA | 0.94 mA | [Details](tests/touch_wake_l2/README.md) |
| Typical operation | ESP32-P4: active; LCD at 50 % brightness, 1 Hz refresh<br>Touch read every 20 ms, RTC read every 1 s<br>Wi-Fi, BLE, audio, microSD: off | 145.6 mA | 127.5 mA | [Details](tests/normal_active/README.md) |
| Static white frame | LCD: static white frame at 100 % brightness; CPU idle<br>Wi-Fi, BLE, audio, microSD: off | 217.8 mA | 188.1 mA | [Details](tests/display_only/README.md) |
| Backlight 0 % | Backlight PWM off; the frame buffer is kept and the panel still scans<br>Everything else as the static-frame state | 82.2 mA | 73.1 mA | [Details](tests/backlight_levels/README.md) |
| Backlight 50 % | Backlight 50 % on a static white frame<br>Everything else as the static-frame state | 145.3 mA | 127.3 mA | [Details](tests/backlight_levels/README.md) |
| Backlight 100 % | Backlight 100 %; the same state as the static-frame item | 218.0 mA | 188.1 mA | [Details](tests/backlight_levels/README.md) |
| IMU sampling | LSM6DS3TR-C: accelerometer and gyroscope at 104 Hz, read every 10 ms<br>LCD, audio, radios: off | 49.0 mA | 43.5 mA | [Details](tests/imu_sampling/README.md) |
| Wi-Fi connected | Wi-Fi: station connected through the **Stamp-AddOn C6 For P4** module, `WIFI_PS_NONE`, no constant traffic<br>LCD: off | 134.4 mA | 118.5 mA | [Details](tests/wifi_connected/README.md) |
| Wi-Fi with modem and host power save | Wi-Fi: station connected through the **Stamp-AddOn C6 For P4** module, `WIFI_PS_MAX_MODEM`, listen interval 3, automatic host light sleep<br>LCD: off | 46.3 mA | 39.4 mA | [Details](tests/wifi_light_sleep/README.md) |
| Wi-Fi periodic traffic | Wi-Fi: station connected through the **Stamp-AddOn C6 For P4** module, `WIFI_PS_NONE`, one 64-byte ICMP echo per second<br>LCD: off | 134.5 mA | 119.1 mA | [Details](tests/wifi_periodic_traffic/README.md) |
| Continuous Wi-Fi scan | Wi-Fi: continuous active scan through the **Stamp-AddOn C6 For P4** module, not associated<br>LCD: 100 % brightness | 308.2 mA | 268.7 mA | [Details](tests/wifi_scan/README.md) |
| Full load | Wi-Fi: continuous scan through the **Stamp-AddOn C6 For P4** module<br>LCD: 100 % brightness<br>Audio: 1 kHz sine at 100 % volume | 585 mA | 515.5 mA | [Details](tests/full_load/README.md) |

## Measurement Graphs

All 46 published captures — 23 states at both 3.7 V and 4.2 V — are collected in the
[Power Measurement Graphs](docs/power-graphs/README.md) index: one directory per state and one image
per supply point. Every state has both curves, including the
[3.7 V full-load curve](docs/power-graphs/full_load/3.7v.png), the
[4.2 V L0 shutdown curve](docs/power-graphs/l0_shutdown/4.2v.png) and the
[4.2 V shutdown-with-RTC-wake curves](docs/power-graphs/rtc_alarm_wake_shutdown/4.2v.png). The values
in the result matrix above are the values printed on these curves.

## Repository Layout

```text
components/  Vendored third-party drivers (M5PM1, M5IOE1, esp_lcd_st7102, esp_lcd_touch_cst3xx, esp-hosted-mcu, esp_wifi_remote, otool_esp_component)
modules/     Shared board support: corep4x_board, corep4x_power, corep4x_wifi, test support
tests/       Independent ESP-IDF projects, one directory per state
docs/        Published measurement graphs (power-graphs/)
```

## Build and Flash

Install ESP-IDF 6.1 and activate its environment before running any `idf.py` command. Each test
directory is a complete project, so build and flash it from there:

```bash
cd tests/l2_deep_sleep
idf.py set-target esp32p4
idf.py build
idf.py -p <PORT> flash monitor
```

The same commands can be run from the repository root with `-C`:

```bash
idf.py -C tests/l2_deep_sleep set-target esp32p4 build
idf.py -C tests/l2_deep_sleep -p <PORT> flash monitor
```

Projects with more than one state ship one `sdkconfig.defaults` plus sparse variant files. Never
rename a variant file over the base one; list both through `SDKCONFIG_DEFAULTS`. For example:

```bash
cd tests/imu_wake_l1
idf.py -B build_odr12 -D SDKCONFIG=build_odr12/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr12.defaults" \
  set-target esp32p4 build
```

Remove the generated `sdkconfig` before the first configuration and whenever you switch variants,
otherwise the previous values stay cached.

The console is the on-chip USB-Serial-JTAG port (D+ GPIO25, D- GPIO24) on the Type-C flashing
connector, so `idf.py flash monitor` works without a UART adapter.

Several low-power states have no wake source. Once the board has powered down it only starts again
when the power button (PWR_BTN S1) is pressed once.

## Wi-Fi States

The ESP32-P4 has no radio. Fit the **Stamp-AddOn C6 For P4** expansion module (ESP32-C6, ESP-Hosted
over SDIO) before building or measuring any of the four Wi-Fi states; the values include the module's
own current.

Set the access point through `idf.py -C tests/<dir> menuconfig` (PDEMO board menu). The credentials
are not stored in the repository. The power-save state reports the beacon-period current, not a flat
DC level.

## Notes

- Every value is the whole-board current at the battery connector. It includes every powered rail,
  the always-on `3V3_L0` domain and, for the Wi-Fi states, the Stamp-AddOn C6 For P4 module.
- The µA-level states are close to the resolution of the setup; differences of a few µA between two
  states are indicative rather than exact.
- No battery runtime is quoted: it depends on the cell, its cut-off voltage and the duty cycle of the
  application, not only on the currents above.
- The board does not wake itself from the states without a wake source; press the power button once
  to start it again.

## Components and Third-Party Code

`components/` holds fixed snapshots of upstream drivers and libraries (`M5PM1`, `M5IOE1`,
`esp_lcd_st7102`, `esp_lcd_touch_cst3xx`, `esp-hosted-mcu`, `esp_wifi_remote`,
`otool_esp_component`). They are used unchanged; provenance, pinned revisions and licenses are listed
in [Third-Party Notices](THIRD_PARTY_NOTICES.md) (Chinese: [THIRD_PARTY_NOTICES_CN.md](THIRD_PARTY_NOTICES_CN.md)),
with the per-component notes in [components/README.md](components/README.md).

## License

Project-owned source code is released under the [MIT License](LICENSE). Third-party components keep
their own licenses, listed in [Third-Party Notices](THIRD_PARTY_NOTICES.md).

## Related Links

- [Power Measurement Graphs](docs/power-graphs/README.md) — published captures, one directory per state
- [Third-Party Notices](THIRD_PARTY_NOTICES.md) — component sources, revisions and licenses
- [components/README.md](components/README.md) — vendored driver inventory
- [LICENSE](LICENSE) — MIT license text
- [ESP-IDF documentation](https://docs.espressif.com/projects/esp-idf/en/stable/)
