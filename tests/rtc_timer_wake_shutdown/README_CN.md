# rtc_timer_wake_shutdown - 关机态 RTC 定时唤醒

## 状态

板卡经 M5PM1 关机并释放 LDO 保持，但 RX8130CE 的 16 bit 定时器保持布防，RTC 由常开的
3V3_L0 域继续走时。定时器到期后，M5PM1 把整机重新上电：固件重新启动、重新布防定时器并
再次关机。因此曲线中既有关机电流，也有每个周期一次完整上电的过程。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `rtc_timer_wake_shutdown` |
| 唤醒源 | RX8130CE 16 bit 定时器，自动重装 |
| 唤醒通路 | RX8130 INT -> M5PM1 GPIO4 -> M5PM1 IRQ |
| LDO 保持 | 释放 |

## 构建与烧录

```sh
idf.py -C tests/rtc_timer_wake_shutdown set-target esp32p4
idf.py -C tests/rtc_timer_wake_shutdown build
idf.py -C tests/rtc_timer_wake_shutdown -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 8.8 µA |
| 4.2 V | 9.5 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/rtc_timer_wake_shutdown/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/rtc_timer_wake_shutdown/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 公布值取采集中的关机段，周期性上电过程不计入。
- 关机状态下，只有在定时器到期或按一次电源键（PWR_BTN S1）时才会重新上电。
- 定时器从布防时刻开始计数，因此不依赖 RTC 时钟。
