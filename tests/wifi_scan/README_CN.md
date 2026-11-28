# wifi_scan - Wi-Fi 连续扫描

## 状态

STA 在全信道连续主动扫描而不建立连接，同时显示保持 100 % 亮度的静态白屏。音频与未使用的
电源轨保持关闭。Wi-Fi 由 Stamp-AddOn C6 For P4 扩展模块经 ESP-Hosted（SDIO）提供；
ESP32-P4 本身没有射频。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `wifi_scan` |
| Wi-Fi 模块 | Stamp-AddOn C6 For P4（ESP32-C6，ESP-Hosted over SDIO） |
| 扫描 | 主动扫描，全信道，不建立连接 |
| 显示 | 100 % 亮度 |

## 构建与烧录

```sh
idf.py -C tests/wifi_scan set-target esp32p4
idf.py -C tests/wifi_scan build
idf.py -C tests/wifi_scan -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 308.2 mA |
| 4.2 V | 268.7 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/wifi_scan/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/wifi_scan/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- Wi-Fi 测试条件：必须装好 Stamp-AddOn C6 For P4 模块；P4 本身没有射频。该状态不需要建立连接，因此不使用任何凭据。
- 扫描突发在整段采集上取平均；该数值不是稳定电流。
- 该状态是 `full_load` 中的射频部分。
