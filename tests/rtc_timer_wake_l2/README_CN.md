# rtc_timer_wake_l2 - 深睡态 RTC 定时唤醒

## 状态

ESP32-P4 处于深睡，RX8130CE 的 16 bit 定时器以自动重装模式布防。定时器到期后，RTC 拉高
M5PM1 的 GPIO4，M5PM1 把中断线拉向 P4，P4 随即唤醒。每次唤醒都会重新布防定时器并回到
深睡，因此曲线中既有睡眠电流，也有周期性唤醒的短时电流。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `rtc_timer_wake_l2` |
| 唤醒源 | RX8130CE 16 bit 定时器，自动重装 |
| 唤醒通路 | RX8130 INT -> M5PM1 GPIO4 -> M5PM1 IRQ -> ESP32-P4 EXT1 |

## 构建与烧录

```sh
idf.py -C tests/rtc_timer_wake_l2 set-target esp32p4
idf.py -C tests/rtc_timer_wake_l2 build
idf.py -C tests/rtc_timer_wake_l2 -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 501.1 µA |
| 4.2 V | 465.4 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/rtc_timer_wake_l2/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/rtc_timer_wake_l2/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 公布值取采集中的睡眠段，短时唤醒脉冲不计入。
- 16 bit 定时器从布防时刻开始计数，不依赖 RTC 时钟。
- 唤醒在曲线上表现为一个短脉冲，并使固件重新启动。
