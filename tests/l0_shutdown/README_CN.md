# l0_shutdown - L0 关机

## 状态

板卡经 M5PM1 关机并释放 LDO 保持。只有常开的 3V3_L0 域继续带电，其上为 M5PM1 与
RX8130CE RTC。ESP32-P4、3V3_L2 域（触摸控制器）以及所有 L3B 分支（LCD、音频、IR、
microSD、Ethernet PHY、IMU）均断电。没有布防任何唤醒源，因此板卡保持关机，直到按下电源键。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `l0_shutdown` |
| 唤醒源 | 无（RTC、IMU 与触摸关闭） |
| LDO 保持 | 释放 |

## 构建与烧录

```sh
idf.py -C tests/l0_shutdown set-target esp32p4
idf.py -C tests/l0_shutdown build
idf.py -C tests/l0_shutdown -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 8.8 µA |
| 4.2 V | 9.5 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/l0_shutdown/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/l0_shutdown/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 没有唤醒源：板卡一旦关机就不会自行恢复。按一次电源键（PWR_BTN S1）即可重新启动。
- RTC 的中断虽已关闭，但仍由常开域供电继续走时，其电流计入该状态。
- 板卡关机后 USB 控制台会消失，这属于正常现象。
