# M5Stack CoreP4X 功耗演示

[English](README.md) | [简体中文](README_CN.md)

## 概述

本仓库包含一组相互独立的 ESP-IDF 固件工程，用于测量 M5Stack CoreP4X（SKU C157，硬件 v0.7）的功耗。每个测试单独构建、单独烧录，上电后自动运行，然后保持唯一一个工作状态，因此可以在电池座处测量整机电流。

集合共 23 个状态、19 个工程，覆盖 L0/L1/L2 低功耗档位及其唤醒源、显示与背光负载、IMU 采样、Wi-Fi STA 各种模式，以及合并满载工况。每个状态都在 3.7 V 与 4.2 V 两个供电点下描述。

本板以 ESP32-P4 为核心，配 16 MB Flash 与 PSRAM、2.0 寸 480x480 MIPI-DSI 面板、CST3XX 触摸控制器、LSM6DS3TR-C IMU、RX8130CE 实时时钟、M5PM1 电源管理芯片与 M5IOE1 IO 扩展器。P4 本体没有射频：所有 Wi-Fi 状态都使用 **Stamp-AddOn C6 For P4** 扩展模块（ESP32-C6，走 ESP-Hosted / SDIO），下表中每个 Wi-Fi 条目都注明该模块为测量条件。

工程基于 ESP-IDF 6.1。生成的 `build/` 与 `sdkconfig` 属于本地产物，不纳入版本管理。

> **满载说明：** `tests/full_load` 同时运行 Wi-Fi 连续扫描、100% 亮度显示与 100% 音量播放。请把供电限制在额定电流以内、整机控制在热限（60 °C）以内，并随时可以卸掉负载；负载一旦开始运行，直到整机断电才会停止。

## 硬件

| 器件 / 接口 | 说明 |
|---|---|
| 主控 | ESP32-P4，最高 400 MHz，PSRAM 工作于 250 MHz |
| Flash / 内存 | 16 MB Flash；深睡时 PSRAM 保持供电 |
| 显示屏 | 2.0 寸 MIPI-DSI 480x480 面板（ST7102），背光驱动 AW9967；`LCD_3V3_L3` 经 MT9700 由 `PYB_LCD_PWR_EN` 控制 |
| 触摸 | CST3XX，I2C 地址 0x58，中断接 GPIO1（LP GPIO）；由 `3V3_L2` 常电供电，因此 LCD 电源关闭时仍可工作 |
| IMU | LSM6DS3TR-C，I2C 0x6A/0x6B，中断接 M5PM1 GPIO0；供电取自 `3V3_OUT_LDO`，即 L1 域 |
| RTC | RX8130CE，I2C 0x32，由 `3V3_L0` 供电；中断接 M5PM1 GPIO4，再连到 P4 的 GPIO0 |
| 音频 | ES8311 DAC（0x18）+ AW8737A 功放 + ES7210 ADC（0x40）+ 双 MIC；`AU_VBUS_L3` 经 MT9700 由 `PYB_AU_PWR_EN` 控制，功放电源由 `PYB_SPK_PWR_EN` 控制 |
| Wi-Fi | **Stamp-AddOn C6 For P4** 扩展模块：ESP32-C6，走 ESP-Hosted / SDIO（CLK 43、CMD 44、D0-D3 45-48、RESET 42、WAKE 40）。ESP32-P4 本体没有射频 |
| PMIC | M5PM1，I2C 0x6E：门控每一路外设电源，实现 L0/L1 关机档位与 LDO 保持，并把 RTC、IMU 中断作为唤醒输入 |
| IO 扩展 | M5IOE1（"PYB"）驱动各路电源使能（`PYB_L3B_EN`、LCD、音频、功放、USB 输出、Grove），并读取 microSD 检测脚 |
| 控制台与烧录 | USB-Serial-JTAG，D+ GPIO25 / D- GPIO24，从 Type-C 烧录口 J1 引出 |
| 供电路径 | J9 电池座（VBAT）与 LGS4056 充电电路；每个测量状态都在固件中关闭充电 |
| 其他外设 | microSD（SPI 模式，CS 50 / MOSI 7 / MISO 8 / CLK 10）、IR 发送 GPIO49 / 接收 GPIO13、IP101GRI 百兆 RMII PHY（取自 `P4_3V3_L3B`）；没有测量状态驱动它们 |

## 功耗测试结果

功耗以整机平均输入电流表示。所有数值都在电池座处测得：取下电池，由 3.7 V 或 4.2 V 给板卡供电，固件关闭充电。低功耗状态取采集中的平稳段，负载状态取整段采集的平均值。

表中只写简要状态，完整配置见详情链接。每个状态目录同时提供 `README.md` 与 `README_CN.md`，两者章节与数值一一对应。

| 测试场景 | 设备 / 工作状态 | 3.7 V 平均电流 | 4.2 V 平均电流 | 详情 |
|---|---|---:|---:|---|
| L0 关机 | M5PM1：L0 关机并释放 LDO 保持；仅 `3V3_L0` 常开域（M5PM1、RX8130CE）带电<br>ESP32-P4、LCD、触摸、音频、IMU、microSD、C6：断电 | 8.8 µA | 9.5 µA | [详情](tests/l0_shutdown/README_CN.md) |
| L1 待机 | M5PM1：L1 待机并保持 LDO；`3V3_OUT_LDO` 域继续带电<br>LSM6DS3TR-C：待机，ODR = 0<br>ESP32-P4、LCD、触摸、音频、C6：断电 | 13.0 µA | 17.2 µA | [详情](tests/l1_standby/README_CN.md) |
| L2 深睡 | ESP32-P4：深睡并保持 PSRAM<br>M5PM1：受控电源轨全部关断；C6 保持在复位<br>唤醒源：无 | 492.0 µA | 466.7 µA | [详情](tests/l2_deep_sleep/README_CN.md) |
| 深睡态 RTC 闹钟唤醒 | ESP32-P4：深睡，由 RX8130CE 闹钟唤醒<br>RX8130CE：闹钟在常开域上布防<br>M5PM1：打开 GPIO4 唤醒；其余电源轨关断 | 500.4 µA | 466.2 µA | [详情](tests/rtc_alarm_wake_l2/README_CN.md) |
| 深睡态 RTC 定时唤醒 | ESP32-P4：深睡，由 RX8130CE 16 bit 定时器（自动重装）唤醒<br>RX8130CE：定时器在常开域上布防<br>M5PM1：打开 GPIO4 唤醒；其余电源轨关断 | 501.1 µA | 465.4 µA | [详情](tests/rtc_timer_wake_l2/README_CN.md) |
| 关机态 RTC 闹钟唤醒 | M5PM1：L0 关机并释放 LDO 保持<br>RX8130CE：闹钟布防，按周期把整机重新上电<br>ESP32-P4：唤醒之间断电 | 8.7 µA | 9.5 µA | [详情](tests/rtc_alarm_wake_shutdown/README_CN.md) |
| 关机态 RTC 定时唤醒 | M5PM1：L0 关机并释放 LDO 保持<br>RX8130CE：16 bit 定时器布防，按周期把整机重新上电<br>ESP32-P4：唤醒之间断电 | 8.8 µA | 9.5 µA | [详情](tests/rtc_timer_wake_shutdown/README_CN.md) |
| 深睡态 IMU 运动唤醒 52 Hz | ESP32-P4：深睡<br>LSM6DS3TR-C：加速度按 52 Hz 采样，任意运动中断接到 M5PM1 GPIO0<br>测量时板卡静置 | 527.6 µA | 490.9 µA | [详情](tests/imu_wake_l2/README_CN.md) |
| 深睡态 IMU 运动唤醒 12.5 Hz | ESP32-P4：深睡<br>LSM6DS3TR-C：加速度按 12.5 Hz 采样，任意运动中断接到 M5PM1 GPIO0<br>测量时板卡静置 | 508.2 µA | 474.3 µA | [详情](tests/imu_wake_l2/README_CN.md) |
| L1 待机态 IMU 运动唤醒 52 Hz | M5PM1：L1 待机并保持 LDO<br>LSM6DS3TR-C：加速度按 52 Hz 采样，任意运动唤醒<br>ESP32-P4：断电 | 38.8 µA | 39.4 µA | [详情](tests/imu_wake_l1/README_CN.md) |
| L1 待机态 IMU 运动唤醒 12.5 Hz | M5PM1：L1 待机并保持 LDO<br>LSM6DS3TR-C：加速度按 12.5 Hz 采样，任意运动唤醒<br>ESP32-P4：断电 | 22.0 µA | 22.3 µA | [详情](tests/imu_wake_l1/README_CN.md) |
| 深睡态触摸唤醒 | ESP32-P4：深睡<br>CST3XX：由 `3V3_L2` 供电，触摸中断布防<br>LCD 电源与背光：关闭 | 1.02 mA | 0.94 mA | [详情](tests/touch_wake_l2/README_CN.md) |
| 典型工况 | ESP32-P4：运行；LCD 50% 亮度、1 Hz 刷新<br>触摸每 20 ms 读取一次，RTC 每 1 s 读取一次<br>Wi-Fi、BLE、音频、microSD：关闭 | 145.6 mA | 127.5 mA | [详情](tests/normal_active/README_CN.md) |
| 静态白屏 | LCD：100% 亮度静态白屏；CPU 空闲<br>Wi-Fi、BLE、音频、microSD：关闭 | 217.8 mA | 188.1 mA | [详情](tests/display_only/README_CN.md) |
| 背光 0% | 背光 PWM 关闭；帧缓存保留，面板仍持续扫描<br>其余同静态白屏 | 82.2 mA | 73.1 mA | [详情](tests/backlight_levels/README_CN.md) |
| 背光 50% | 静态白屏、背光 50%<br>其余同静态白屏 | 145.3 mA | 127.3 mA | [详情](tests/backlight_levels/README_CN.md) |
| 背光 100% | 背光 100%；与静态白屏项同状态 | 218.0 mA | 188.1 mA | [详情](tests/backlight_levels/README_CN.md) |
| IMU 采样 | LSM6DS3TR-C：加速度与陀螺均按 104 Hz，每 10 ms 读取一次<br>LCD、音频、无线：关闭 | 49.0 mA | 43.5 mA | [详情](tests/imu_sampling/README_CN.md) |
| Wi-Fi 已连接 | Wi-Fi：STA 经 **Stamp-AddOn C6 For P4** 模块连接，`WIFI_PS_NONE`，无常驻流量<br>LCD：关闭 | 134.4 mA | 118.5 mA | [详情](tests/wifi_connected/README_CN.md) |
| Wi-Fi 省电模式 | Wi-Fi：STA 经 **Stamp-AddOn C6 For P4** 模块连接，`WIFI_PS_MAX_MODEM`、listen interval 3，主机自动 light sleep<br>LCD：关闭 | 46.3 mA | 39.4 mA | [详情](tests/wifi_light_sleep/README_CN.md) |
| Wi-Fi 周期流量 | Wi-Fi：STA 经 **Stamp-AddOn C6 For P4** 模块连接，`WIFI_PS_NONE`，每秒一个 64 B ICMP<br>LCD：关闭 | 134.5 mA | 119.1 mA | [详情](tests/wifi_periodic_traffic/README_CN.md) |
| Wi-Fi 连续扫描 | Wi-Fi：经 **Stamp-AddOn C6 For P4** 模块连续主动扫描，不建连接<br>LCD：100% 亮度 | 308.2 mA | 268.7 mA | [详情](tests/wifi_scan/README_CN.md) |
| 满载 | Wi-Fi：经 **Stamp-AddOn C6 For P4** 模块连续扫描<br>LCD：100% 亮度<br>音频：1 kHz 正弦、100% 音量 | 585 mA | 515.5 mA | [详情](tests/full_load/README_CN.md) |

## 测量曲线

全部 46 张已发布曲线（23 个状态 × 3.7 V / 4.2 V 两个供电点）收录在[功耗测量曲线](docs/power-graphs/README_CN.md)索引中：每个状态一个目录，每个供电点一张图。所有状态的两个供电点均已出图，包括 [3.7 V 满载曲线](docs/power-graphs/full_load/3.7v.png)、[4.2 V L0 关机曲线](docs/power-graphs/l0_shutdown/4.2v.png) 与 [4.2 V 关机态 RTC 唤醒曲线](docs/power-graphs/rtc_alarm_wake_shutdown/4.2v.png)。上表中的数值就是这些曲线上标注的值。

## 仓库结构

```text
components/  第三方驱动（vendored：M5PM1、M5IOE1、esp_lcd_st7102、esp_lcd_touch_cst3xx、esp-hosted-mcu、esp_wifi_remote、otool_esp_component）
modules/     共享板级支撑：corep4x_board、corep4x_power、corep4x_wifi、test support
tests/       独立 ESP-IDF 工程，一个目录一个状态
docs/        已发布的测量曲线（power-graphs/）
```

## 构建与烧录

先安装 ESP-IDF 6.1 并激活其环境，再执行任何 `idf.py` 命令。每个测试目录都是完整工程，进入后直接构建并烧录：

```bash
cd tests/l2_deep_sleep
idf.py set-target esp32p4
idf.py build
idf.py -p <PORT> flash monitor
```

也可以在仓库根目录用 `-C` 指定工程目录：

```bash
idf.py -C tests/l2_deep_sleep set-target esp32p4 build
idf.py -C tests/l2_deep_sleep -p <PORT> flash monitor
```

含多个状态的工程自带一份 `sdkconfig.defaults` 与若干稀疏的变体文件。不要把变体文件改名替换基础文件，而是通过 `SDKCONFIG_DEFAULTS` 并列引用，例如：

```bash
cd tests/imu_wake_l1
idf.py -B build_odr12 -D SDKCONFIG=build_odr12/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr12.defaults" \
  set-target esp32p4 build
```

首次配置前以及每次切换变体前，先删除生成的 `sdkconfig`，否则上一次的取值会留在缓存里。

控制台走芯片内置的 USB-Serial-JTAG（D+ GPIO25、D- GPIO24），从 Type-C 烧录口引出，因此 `idf.py flash monitor` 不需要额外的串口转换器。

部分低功耗状态没有唤醒源。整机断电后，需要按一次电源键（PWR_BTN S1）才能重新启动。

## Wi-Fi 状态

ESP32-P4 没有射频。构建或测量四个 Wi-Fi 状态前，请先装上 **Stamp-AddOn C6 For P4** 扩展模块（ESP32-C6，走 ESP-Hosted / SDIO）；表中数值已包含该模块自身的电流。

接入点通过 `idf.py -C tests/<dir> menuconfig`（PDEMO board 菜单）设置，凭据不写入仓库。省电状态给出的是信标周期内的平均电流，不是平直的直流电平。

## 注意事项

- 所有数值都是电池座处的整机电流，包含每一路带电的电源轨、`3V3_L0` 常开域；Wi-Fi 状态还包含 Stamp-AddOn C6 For P4 模块。
- µA 级状态已经接近测量条件的分辨率，两个状态之间几 µA 的差异只能作为参考，不是精确差值。
- 这里不给出电池续航：续航取决于电芯、截止电压与应用占空比，而不只取决于上表中的电流。
- 没有唤醒源的状态不会自行启动，需要按一次电源键才能重新开机。

## 组件与第三方代码

`components/` 存放上游驱动与库的固定快照（`M5PM1`、`M5IOE1`、`esp_lcd_st7102`、
`esp_lcd_touch_cst3xx`、`esp-hosted-mcu`、`esp_wifi_remote`、`otool_esp_component`），均按原样使用。
来源、锁定版本与许可证见[第三方组件声明](THIRD_PARTY_NOTICES_CN.md)（英文版
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)），逐组件的说明见
[components/README.md](components/README.md)。

## 许可证

本仓库自有源码采用 [MIT License](LICENSE) 发布。第三方组件沿用各自的许可证，见[第三方组件声明](THIRD_PARTY_NOTICES_CN.md)。

## 相关链接

- [功耗测量曲线](docs/power-graphs/README_CN.md) —— 已发布的采集图，每个状态一个目录
- [第三方组件声明](THIRD_PARTY_NOTICES_CN.md) —— 组件来源、版本与许可证
- [components/README.md](components/README.md) —— 内置驱动清单
- [LICENSE](LICENSE) —— MIT 许可证正文
- [ESP-IDF 文档](https://docs.espressif.com/projects/esp-idf/en/stable/)
