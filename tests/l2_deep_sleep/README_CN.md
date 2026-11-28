# l2_deep_sleep - L2 深睡

## 状态

ESP32-P4 处于深睡并保持 PSRAM。M5PM1 控制的每一路电源轨都已关断，ESP32-C6 伴侣模块保持在
复位，外设引脚置于停放状态。没有布防任何唤醒源；只保留电源键通路，因此板卡保持睡眠，直到
复位或重新上电。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `l2_deep_sleep` |
| 唤醒源 | 无（仅保留电源键通路） |

## 构建与烧录

```sh
idf.py -C tests/l2_deep_sleep set-target esp32p4
idf.py -C tests/l2_deep_sleep build
idf.py -C tests/l2_deep_sleep -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 492.0 µA |
| 4.2 V | 466.7 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/l2_deep_sleep/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/l2_deep_sleep/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 深睡时 PSRAM 保持供电，其电流计入该状态。
- 常开的 3V3_L2 域继续为触摸控制器供电，因此其待机电流计入该状态。
- 没有唤醒源，板卡只能通过复位或重新上电离开该状态。
