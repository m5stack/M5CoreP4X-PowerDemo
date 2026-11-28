# wifi_connected - Wi-Fi 已连接

## 状态

STA 与已配置的接入点建立连接，关闭省电（`WIFI_PS_NONE`），并且没有周期性流量。显示、音频与
未使用的电源轨保持关闭。Wi-Fi 由 Stamp-AddOn C6 For P4 扩展模块经 ESP-Hosted（SDIO）提供；
ESP32-P4 本身没有射频。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `wifi_connected` |
| Wi-Fi 模块 | Stamp-AddOn C6 For P4（ESP32-C6，ESP-Hosted over SDIO） |
| 省电 | `WIFI_PS_NONE` |
| 流量 | 无 |
| 显示 | 关闭 |

## 构建与烧录

```sh
idf.py -C tests/wifi_connected set-target esp32p4
idf.py -C tests/wifi_connected build
idf.py -C tests/wifi_connected -p <PORT> flash monitor
```

接入点通过 `idf.py -C tests/wifi_connected menuconfig`（PDEMO board 菜单）设置，凭据不写入
仓库。控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 134.4 mA |
| 4.2 V | 118.5 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/wifi_connected/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/wifi_connected/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- Wi-Fi 测试条件：必须装好 Stamp-AddOn C6 For P4 模块；P4 本身没有射频。
- `WIFI_PS_NONE` 让射频在信标之间保持唤醒。
- 接入点的信道与信号强度在启动时打印，但不计入公布值。
