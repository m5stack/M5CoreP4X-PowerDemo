# rtc_alarm_wake_l2 - 深睡态 RTC 闹钟唤醒

## 状态

ESP32-P4 处于深睡，并在 RX8130CE 上布防了闹钟。闹钟到点后，RTC 拉高 M5PM1 的 GPIO4，
M5PM1 把中断线拉向 P4，P4 随即唤醒。每次唤醒都会重新布防闹钟并回到深睡，因此曲线中既有
睡眠电流，也有周期性唤醒的短时电流。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `rtc_alarm_wake_l2` |
| 唤醒源 | RX8130CE 闹钟 |
| 唤醒通路 | RX8130 INT -> M5PM1 GPIO4 -> M5PM1 IRQ -> ESP32-P4 EXT1 |

## 构建与烧录

```sh
idf.py -C tests/rtc_alarm_wake_l2 set-target esp32p4
idf.py -C tests/rtc_alarm_wake_l2 build
idf.py -C tests/rtc_alarm_wake_l2 -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 500.4 µA |
| 4.2 V | 466.2 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/rtc_alarm_wake_l2/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/rtc_alarm_wake_l2/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 公布值取采集中的睡眠段，短时唤醒脉冲不计入。
- 闹钟跟随 RTC 时钟，因此 RTC 时间必须有效，闹钟才能在预期时刻触发。
- 唤醒在曲线上表现为一个短脉冲，并使固件重新启动。
