# l1_standby - L1 待机

## 状态

板卡经 M5PM1 关机并保持 LDO 供电，因此 3V3_OUT_LDO（L1）域继续带电。该域上只有
LSM6DS3TR-C，且保持在下电模式（ODR = 0）。ESP32-P4、3V3_L2 域（触摸控制器）以及所有
L3B 分支均断电。没有布防任何唤醒源：板卡保持待机，直到按下电源键。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `l1_standby` |
| LDO 保持 | 保持（3V3_OUT_LDO 继续带电） |
| IMU | LSM6DS3TR-C 处于下电模式，ODR = 0 |
| 唤醒源 | 无（RTC、IMU 与触摸关闭） |

## 构建与烧录

```sh
idf.py -C tests/l1_standby set-target esp32p4
idf.py -C tests/l1_standby build
idf.py -C tests/l1_standby -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 13.0 µA |
| 4.2 V | 17.2 µA |

曲线：[3.7 V 曲线](../../docs/power-graphs/l1_standby/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/l1_standby/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 没有唤醒源：按一次电源键（PWR_BTN S1）即可重新启动。
- 板卡关机后 USB 控制台会消失，这属于正常现象。
