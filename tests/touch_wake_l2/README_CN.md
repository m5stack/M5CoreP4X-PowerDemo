# touch_wake_l2 - 深睡态触摸唤醒

## 状态

ESP32-P4 处于深睡，CST3XX 触摸控制器仍在运行。该控制器由常开的 3V3_L2 电源轨供电，因此
LCD 电源轨可以关断而不影响触摸。其中断输出接到 P4 的 GPIO1，属于 EXT1 唤醒通路。面板保持
不被触碰，因此该状态在无触摸事件的情况下维持。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `touch_wake_l2` |
| 唤醒源 | CST3XX 触摸中断 -> ESP32-P4 GPIO1（EXT1） |
| 触摸供电 | 常开 3V3_L2 电源轨 |
| LCD 电源轨 | 关闭 |

## 构建与烧录

```sh
idf.py -C tests/touch_wake_l2 set-target esp32p4
idf.py -C tests/touch_wake_l2 build
idf.py -C tests/touch_wake_l2 -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 1.02 mA |
| 4.2 V | 0.94 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/touch_wake_l2/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/touch_wake_l2/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- LCD 面板不计入该状态：只关断 LCD 电源轨，触摸控制器继续带电。
- 触碰面板会唤醒板卡。观察该状态时不要触碰面板及其边缘。
