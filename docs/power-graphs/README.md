# Power Measurement Graphs

[English](README.md) | [简体中文](README_CN.md)

Each image is one recorded whole-board input current capture at the battery connector. For low-power
states the image shows the stable segment of the capture; for load states it shows the whole capture.
The value next to each image is the value published in the top-level [result matrix](../../README.md).
All 46 curves — 23 states at both 3.7 V and 4.2 V — are published below.

All captures are taken with the battery removed and the board fed at 3.7 V or 4.2 V; charging is
disabled in firmware.


## Low-power states

### L0 shutdown

M5PM1 shutdown with the LDO hold released; only the always-on 3V3_L0 domain stays powered.

3.7 V — 8.8 µA

<img src="l0_shutdown/3.7v.png" alt="L0 shutdown at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="l0_shutdown/4.2v.png" alt="L0 shutdown at 4.2 V" width="100%">

### L1 standby

M5PM1 shutdown with the LDO hold kept; the L1 domain keeps the parked IMU powered.

3.7 V — 13.0 µA

<img src="l1_standby/3.7v.png" alt="L1 standby at 3.7 V" width="100%">

4.2 V — 17.2 µA

<img src="l1_standby/4.2v.png" alt="L1 standby at 4.2 V" width="100%">

### L2 deep sleep

ESP32-P4 deep sleep with PSRAM retained; no wake source armed.

3.7 V — 492.0 µA

<img src="l2_deep_sleep/3.7v.png" alt="L2 deep sleep at 3.7 V" width="100%">

4.2 V — 466.7 µA

<img src="l2_deep_sleep/4.2v.png" alt="L2 deep sleep at 4.2 V" width="100%">

## Wake sources

### RTC alarm wake from deep sleep

Deep sleep with the RX8130CE alarm woken periodically by the RTC.

3.7 V — 500.4 µA

<img src="rtc_alarm_wake_l2/3.7v.png" alt="RTC alarm wake from deep sleep at 3.7 V" width="100%">

4.2 V — 466.2 µA

<img src="rtc_alarm_wake_l2/4.2v.png" alt="RTC alarm wake from deep sleep at 4.2 V" width="100%">

### RTC timer wake from deep sleep

Deep sleep with the RX8130CE 16-bit timer woken periodically.

3.7 V — 501.1 µA

<img src="rtc_timer_wake_l2/3.7v.png" alt="RTC timer wake from deep sleep at 3.7 V" width="100%">

4.2 V — 465.4 µA

<img src="rtc_timer_wake_l2/4.2v.png" alt="RTC timer wake from deep sleep at 4.2 V" width="100%">

### Shutdown with RTC alarm wake

L0 shutdown; the RX8130CE alarm periodically powers the whole board up. The published value is the
pure shutdown segment, without the periodic wake pulse.

3.7 V — 8.7 µA

<img src="rtc_alarm_wake_shutdown/3.7v.png" alt="Shutdown with RTC alarm wake at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="rtc_alarm_wake_shutdown/4.2v.png" alt="Shutdown with RTC alarm wake at 4.2 V" width="100%">

### Shutdown with RTC timer wake

L0 shutdown; the RX8130CE 16-bit timer periodically powers the whole board up. The published value is
the pure shutdown segment, without the periodic wake pulse.

3.7 V — 8.8 µA

<img src="rtc_timer_wake_shutdown/3.7v.png" alt="Shutdown with RTC timer wake at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="rtc_timer_wake_shutdown/4.2v.png" alt="Shutdown with RTC timer wake at 4.2 V" width="100%">

### IMU motion wake from deep sleep, 52 Hz

Deep sleep with the LSM6DS3TR-C any-motion interrupt armed at 52 Hz.

3.7 V — 527.6 µA

<img src="imu_wake_l2_odr52/3.7v.png" alt="IMU motion wake from deep sleep, 52 Hz at 3.7 V" width="100%">

4.2 V — 490.9 µA

<img src="imu_wake_l2_odr52/4.2v.png" alt="IMU motion wake from deep sleep, 52 Hz at 4.2 V" width="100%">

### IMU motion wake from deep sleep, 12.5 Hz

Deep sleep with the LSM6DS3TR-C any-motion interrupt armed at 12.5 Hz.

3.7 V — 508.2 µA

<img src="imu_wake_l2_odr12/3.7v.png" alt="IMU motion wake from deep sleep, 12.5 Hz at 3.7 V" width="100%">

4.2 V — 474.3 µA

<img src="imu_wake_l2_odr12/4.2v.png" alt="IMU motion wake from deep sleep, 12.5 Hz at 4.2 V" width="100%">

### IMU motion wake from L1 standby, 52 Hz

L1 standby with the any-motion interrupt armed at 52 Hz; the M5PM1 performs the wake.

3.7 V — 38.8 µA

<img src="imu_wake_l1_odr52/3.7v.png" alt="IMU motion wake from L1 standby, 52 Hz at 3.7 V" width="100%">

4.2 V — 39.4 µA

<img src="imu_wake_l1_odr52/4.2v.png" alt="IMU motion wake from L1 standby, 52 Hz at 4.2 V" width="100%">

### IMU motion wake from L1 standby, 12.5 Hz

L1 standby with the any-motion interrupt armed at 12.5 Hz.

3.7 V — 22.0 µA

<img src="imu_wake_l1_odr12/3.7v.png" alt="IMU motion wake from L1 standby, 12.5 Hz at 3.7 V" width="100%">

4.2 V — 22.3 µA

<img src="imu_wake_l1_odr12/4.2v.png" alt="IMU motion wake from L1 standby, 12.5 Hz at 4.2 V" width="100%">

### Touch wake from deep sleep

Deep sleep with the CST3XX touch interrupt armed; the LCD rail is off.

3.7 V — 1.02 mA

<img src="touch_wake_l2/3.7v.png" alt="Touch wake from deep sleep at 3.7 V" width="100%">

4.2 V — 0.94 mA

<img src="touch_wake_l2/4.2v.png" alt="Touch wake from deep sleep at 4.2 V" width="100%">

## Display and backlight

### Typical operation

50 % backlight, 1 Hz refresh, touch and RTC running; radios, audio and microSD off.

3.7 V — 145.6 mA

<img src="normal_active/3.7v.png" alt="Typical operation at 3.7 V" width="100%">

4.2 V — 127.5 mA

<img src="normal_active/4.2v.png" alt="Typical operation at 4.2 V" width="100%">

### Static white frame at full brightness

Static white frame, 100 % backlight, CPU idle; radios and audio off.

3.7 V — 217.8 mA

<img src="display_only/3.7v.png" alt="Static white frame at full brightness at 3.7 V" width="100%">

4.2 V — 188.1 mA

<img src="display_only/4.2v.png" alt="Static white frame at full brightness at 4.2 V" width="100%">

### Backlight 0 %

Static white frame with the backlight off; the panel keeps scanning its frame buffer.

3.7 V — 82.2 mA

<img src="backlight_0/3.7v.png" alt="Backlight 0 % at 3.7 V" width="100%">

4.2 V — 73.1 mA

<img src="backlight_0/4.2v.png" alt="Backlight 0 % at 4.2 V" width="100%">

### Backlight 50 %

Static white frame at 50 % backlight.

3.7 V — 145.3 mA

<img src="backlight_50/3.7v.png" alt="Backlight 50 % at 3.7 V" width="100%">

4.2 V — 127.3 mA

<img src="backlight_50/4.2v.png" alt="Backlight 50 % at 4.2 V" width="100%">

### Backlight 100 %

Static white frame at 100 % backlight; the same state as the static-frame item.

3.7 V — 218.0 mA

<img src="backlight_100/3.7v.png" alt="Backlight 100 % at 3.7 V" width="100%">

4.2 V — 188.1 mA

<img src="backlight_100/4.2v.png" alt="Backlight 100 % at 4.2 V" width="100%">

## IMU

### Continuous IMU sampling at 104 Hz

Accelerometer and gyroscope at 104 Hz read every 10 ms; display and radios off.

3.7 V — 49.0 mA

<img src="imu_sampling/3.7v.png" alt="Continuous IMU sampling at 104 Hz at 3.7 V" width="100%">

4.2 V — 43.5 mA

<img src="imu_sampling/4.2v.png" alt="Continuous IMU sampling at 104 Hz at 4.2 V" width="100%">

## Wi-Fi

### Wi-Fi station connected

Station connected with `WIFI_PS_NONE`, no traffic; display off. Requires the Stamp-AddOn C6 For P4.

3.7 V — 134.4 mA

<img src="wifi_connected/3.7v.png" alt="Wi-Fi station connected at 3.7 V" width="100%">

4.2 V — 118.5 mA

<img src="wifi_connected/4.2v.png" alt="Wi-Fi station connected at 4.2 V" width="100%">

### Wi-Fi with modem and host power save

`WIFI_PS_MAX_MODEM`, listen interval 3, automatic host light sleep. Requires the Stamp-AddOn C6 For P4.

3.7 V — 46.3 mA

<img src="wifi_light_sleep/3.7v.png" alt="Wi-Fi with modem and host power save at 3.7 V" width="100%">

4.2 V — 39.4 mA

<img src="wifi_light_sleep/4.2v.png" alt="Wi-Fi with modem and host power save at 4.2 V" width="100%">

### Wi-Fi periodic traffic

Station connected with `WIFI_PS_NONE` and one 64-byte ICMP echo per second. Requires the Stamp-AddOn C6 For P4.

3.7 V — 134.5 mA

<img src="wifi_periodic_traffic/3.7v.png" alt="Wi-Fi periodic traffic at 3.7 V" width="100%">

4.2 V — 119.1 mA

<img src="wifi_periodic_traffic/4.2v.png" alt="Wi-Fi periodic traffic at 4.2 V" width="100%">

### Continuous Wi-Fi scan

Continuous active scan without association, display at 100 %. Requires the Stamp-AddOn C6 For P4.

3.7 V — 308.2 mA

<img src="wifi_scan/3.7v.png" alt="Continuous Wi-Fi scan at 3.7 V" width="100%">

4.2 V — 268.7 mA

<img src="wifi_scan/4.2v.png" alt="Continuous Wi-Fi scan at 4.2 V" width="100%">

## Combined load

### Full load

Continuous Wi-Fi scan, display at 100 % and a 1 kHz sine at 100 % volume. Requires the Stamp-AddOn C6 For P4.

3.7 V — 585 mA

<img src="full_load/3.7v.png" alt="Full load at 3.7 V" width="100%">

4.2 V — 515.5 mA

<img src="full_load/4.2v.png" alt="Full load at 4.2 V" width="100%">
