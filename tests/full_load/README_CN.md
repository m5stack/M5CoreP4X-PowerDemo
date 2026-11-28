# full_load - 满载

## 状态

组合最坏情况：Wi-Fi 连续主动扫描、显示以 100 % 亮度显示静态白屏、扬声器以 100 % 音量播放
1 kHz 正弦。Wi-Fi 由 Stamp-AddOn C6 For P4 扩展模块经 ESP-Hosted（SDIO）提供；ESP32-P4
本身没有射频。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `full_load` |
| Wi-Fi 模块 | Stamp-AddOn C6 For P4（ESP32-C6，ESP-Hosted over SDIO） |
| Wi-Fi 负载 | 全信道连续主动扫描 |
| 显示 | 100 % 亮度，静态白屏 |
| 音频 | 1 kHz 正弦，100 % 音量 |

## 构建与烧录

```sh
idf.py -C tests/full_load set-target esp32p4
idf.py -C tests/full_load build
idf.py -C tests/full_load -p <PORT> flash monitor
```

只有在 `menuconfig` 或本地 `sdkconfig` 中设置了 `CONFIG_PDEMO_FULL_LOAD_ENABLE=y` 时，满载通路
才会被编译进来。请把供电限制在额定电流以内、整机控制在热限以内，并随时可以卸掉负载。控制台
走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 585 mA |
| 4.2 V | 515.5 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/full_load/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/full_load/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- Wi-Fi 测试条件：必须装好 Stamp-AddOn C6 For P4 模块；P4 本身没有射频。
- 这是唯一同时叠加多个负载的状态；负载一旦开始运行，直到整机断电才会停止。
- 单独的显示部分是 `display_only`，单独的射频部分是 `wifi_scan`。
