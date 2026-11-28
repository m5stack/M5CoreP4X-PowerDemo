# 功耗测量曲线

[English](README.md) | [简体中文](README_CN.md)

每张图是一次电池座处的整机输入电流采集。低功耗状态展示采集中的平稳段，负载状态展示整段采集。
图中标注的数值与上层[结果矩阵](../../README_CN.md)一致。全部 46 张曲线（23 个状态 × 3.7 V / 4.2 V 两个供电点）均已在下方发布。

所有采集都在取下电池、由 3.7 V 或 4.2 V 供电的条件下完成，固件关闭充电。


## 低功耗状态

### L0 关机

M5PM1 关机并释放 LDO 保持；仅 3V3_L0 常开域带电。

3.7 V — 8.8 µA

<img src="l0_shutdown/3.7v.png" alt="L0 关机 at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="l0_shutdown/4.2v.png" alt="L0 关机 at 4.2 V" width="100%">

### L1 待机

M5PM1 关机但保持 LDO；L1 域继续给待机的 IMU 供电。

3.7 V — 13.0 µA

<img src="l1_standby/3.7v.png" alt="L1 待机 at 3.7 V" width="100%">

4.2 V — 17.2 µA

<img src="l1_standby/4.2v.png" alt="L1 待机 at 4.2 V" width="100%">

### L2 深睡

ESP32-P4 深睡并保持 PSRAM；不布防任何唤醒源。

3.7 V — 492.0 µA

<img src="l2_deep_sleep/3.7v.png" alt="L2 深睡 at 3.7 V" width="100%">

4.2 V — 466.7 µA

<img src="l2_deep_sleep/4.2v.png" alt="L2 深睡 at 4.2 V" width="100%">

## 唤醒源

### 深睡态 RTC 闹钟唤醒

深睡，RX8130CE 闹钟按周期把整机唤醒。

3.7 V — 500.4 µA

<img src="rtc_alarm_wake_l2/3.7v.png" alt="深睡态 RTC 闹钟唤醒 at 3.7 V" width="100%">

4.2 V — 466.2 µA

<img src="rtc_alarm_wake_l2/4.2v.png" alt="深睡态 RTC 闹钟唤醒 at 4.2 V" width="100%">

### 深睡态 RTC 定时唤醒

深睡，RX8130CE 16 bit 定时器按周期把整机唤醒。

3.7 V — 501.1 µA

<img src="rtc_timer_wake_l2/3.7v.png" alt="深睡态 RTC 定时唤醒 at 3.7 V" width="100%">

4.2 V — 465.4 µA

<img src="rtc_timer_wake_l2/4.2v.png" alt="深睡态 RTC 定时唤醒 at 4.2 V" width="100%">

### 关机态 RTC 闹钟唤醒

L0 关机；RX8130CE 闹钟按周期把整机重新上电。发布值取纯关机段，不含周期唤醒脉冲。

3.7 V — 8.7 µA

<img src="rtc_alarm_wake_shutdown/3.7v.png" alt="关机态 RTC 闹钟唤醒 at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="rtc_alarm_wake_shutdown/4.2v.png" alt="关机态 RTC 闹钟唤醒 at 4.2 V" width="100%">

### 关机态 RTC 定时唤醒

L0 关机；RX8130CE 16 bit 定时器按周期把整机重新上电。发布值取纯关机段，不含周期唤醒脉冲。

3.7 V — 8.8 µA

<img src="rtc_timer_wake_shutdown/3.7v.png" alt="关机态 RTC 定时唤醒 at 3.7 V" width="100%">

4.2 V — 9.5 µA

<img src="rtc_timer_wake_shutdown/4.2v.png" alt="关机态 RTC 定时唤醒 at 4.2 V" width="100%">

### 深睡态 IMU 运动唤醒 52 Hz

深睡，LSM6DS3TR-C 任意运动中断按 52 Hz 布防。

3.7 V — 527.6 µA

<img src="imu_wake_l2_odr52/3.7v.png" alt="深睡态 IMU 运动唤醒 52 Hz at 3.7 V" width="100%">

4.2 V — 490.9 µA

<img src="imu_wake_l2_odr52/4.2v.png" alt="深睡态 IMU 运动唤醒 52 Hz at 4.2 V" width="100%">

### 深睡态 IMU 运动唤醒 12.5 Hz

深睡，LSM6DS3TR-C 任意运动中断按 12.5 Hz 布防。

3.7 V — 508.2 µA

<img src="imu_wake_l2_odr12/3.7v.png" alt="深睡态 IMU 运动唤醒 12.5 Hz at 3.7 V" width="100%">

4.2 V — 474.3 µA

<img src="imu_wake_l2_odr12/4.2v.png" alt="深睡态 IMU 运动唤醒 12.5 Hz at 4.2 V" width="100%">

### 待机态 IMU 运动唤醒 52 Hz

L1 待机，任意运动中断按 52 Hz 布防；由 M5PM1 执行唤醒。

3.7 V — 38.8 µA

<img src="imu_wake_l1_odr52/3.7v.png" alt="待机态 IMU 运动唤醒 52 Hz at 3.7 V" width="100%">

4.2 V — 39.4 µA

<img src="imu_wake_l1_odr52/4.2v.png" alt="待机态 IMU 运动唤醒 52 Hz at 4.2 V" width="100%">

### 待机态 IMU 运动唤醒 12.5 Hz

L1 待机，任意运动中断按 12.5 Hz 布防。

3.7 V — 22.0 µA

<img src="imu_wake_l1_odr12/3.7v.png" alt="待机态 IMU 运动唤醒 12.5 Hz at 3.7 V" width="100%">

4.2 V — 22.3 µA

<img src="imu_wake_l1_odr12/4.2v.png" alt="待机态 IMU 运动唤醒 12.5 Hz at 4.2 V" width="100%">

### 深睡态触摸唤醒

深睡，CST3XX 触摸中断布防；LCD 电源关闭。

3.7 V — 1.02 mA

<img src="touch_wake_l2/3.7v.png" alt="深睡态触摸唤醒 at 3.7 V" width="100%">

4.2 V — 0.94 mA

<img src="touch_wake_l2/4.2v.png" alt="深睡态触摸唤醒 at 4.2 V" width="100%">

## 显示与背光

### 典型工况

背光 50%、1 Hz 刷新、触摸与 RTC 运行；无线、音频与 microSD 关闭。

3.7 V — 145.6 mA

<img src="normal_active/3.7v.png" alt="典型工况 at 3.7 V" width="100%">

4.2 V — 127.5 mA

<img src="normal_active/4.2v.png" alt="典型工况 at 4.2 V" width="100%">

### 100% 亮度静态白屏

静态白屏、背光 100%、CPU 空闲；无线与音频关闭。

3.7 V — 217.8 mA

<img src="display_only/3.7v.png" alt="100% 亮度静态白屏 at 3.7 V" width="100%">

4.2 V — 188.1 mA

<img src="display_only/4.2v.png" alt="100% 亮度静态白屏 at 4.2 V" width="100%">

### 背光 0%

静态白屏且背光关闭；面板仍扫描帧缓存。

3.7 V — 82.2 mA

<img src="backlight_0/3.7v.png" alt="背光 0% at 3.7 V" width="100%">

4.2 V — 73.1 mA

<img src="backlight_0/4.2v.png" alt="背光 0% at 4.2 V" width="100%">

### 背光 50%

静态白屏、背光 50%。

3.7 V — 145.3 mA

<img src="backlight_50/3.7v.png" alt="背光 50% at 3.7 V" width="100%">

4.2 V — 127.3 mA

<img src="backlight_50/4.2v.png" alt="背光 50% at 4.2 V" width="100%">

### 背光 100%

静态白屏、背光 100%；与静态白屏项同状态。

3.7 V — 218.0 mA

<img src="backlight_100/3.7v.png" alt="背光 100% at 3.7 V" width="100%">

4.2 V — 188.1 mA

<img src="backlight_100/4.2v.png" alt="背光 100% at 4.2 V" width="100%">

## IMU

### IMU 104 Hz 持续采样

加速度与陀螺按 104 Hz 工作，每 10 ms 读取一次；屏与无线关闭。

3.7 V — 49.0 mA

<img src="imu_sampling/3.7v.png" alt="IMU 104 Hz 持续采样 at 3.7 V" width="100%">

4.2 V — 43.5 mA

<img src="imu_sampling/4.2v.png" alt="IMU 104 Hz 持续采样 at 4.2 V" width="100%">

## Wi-Fi

### Wi-Fi 已连接

STA 已连 AP、`WIFI_PS_NONE`、无流量；屏关。需 Stamp-AddOn C6 For P4。

3.7 V — 134.4 mA

<img src="wifi_connected/3.7v.png" alt="Wi-Fi 已连接 at 3.7 V" width="100%">

4.2 V — 118.5 mA

<img src="wifi_connected/4.2v.png" alt="Wi-Fi 已连接 at 4.2 V" width="100%">

### Wi-Fi 省电模式

`WIFI_PS_MAX_MODEM`、listen interval 3、主机自动 light sleep。需 Stamp-AddOn C6 For P4。

3.7 V — 46.3 mA

<img src="wifi_light_sleep/3.7v.png" alt="Wi-Fi 省电模式 at 3.7 V" width="100%">

4.2 V — 39.4 mA

<img src="wifi_light_sleep/4.2v.png" alt="Wi-Fi 省电模式 at 4.2 V" width="100%">

### Wi-Fi 周期流量

STA 已连 AP、`WIFI_PS_NONE`、每秒一个 64 B ICMP。需 Stamp-AddOn C6 For P4。

3.7 V — 134.5 mA

<img src="wifi_periodic_traffic/3.7v.png" alt="Wi-Fi 周期流量 at 3.7 V" width="100%">

4.2 V — 119.1 mA

<img src="wifi_periodic_traffic/4.2v.png" alt="Wi-Fi 周期流量 at 4.2 V" width="100%">

### Wi-Fi 连续扫描

不建连接的连续主动扫描，屏 100%。需 Stamp-AddOn C6 For P4。

3.7 V — 308.2 mA

<img src="wifi_scan/3.7v.png" alt="Wi-Fi 连续扫描 at 3.7 V" width="100%">

4.2 V — 268.7 mA

<img src="wifi_scan/4.2v.png" alt="Wi-Fi 连续扫描 at 4.2 V" width="100%">

## 组合负载

### 满载

Wi-Fi 连续扫描 + 屏 100% + 1 kHz 正弦 100% 音量。需 Stamp-AddOn C6 For P4。

3.7 V — 585 mA

<img src="full_load/3.7v.png" alt="满载 at 3.7 V" width="100%">

4.2 V — 515.5 mA

<img src="full_load/4.2v.png" alt="满载 at 4.2 V" width="100%">
