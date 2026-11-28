# wifi_light_sleep - Wi-Fi 的 modem 与 host 省电

## 状态

STA 以 `WIFI_PS_MAX_MODEM`、listen interval 3 建立连接，同时主机开启自动 light sleep。显示、
音频与未使用的电源轨保持关闭。Wi-Fi 由 Stamp-AddOn C6 For P4 扩展模块经 ESP-Hosted（SDIO）
提供；ESP32-P4 本身没有射频。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `wifi_light_sleep` |
| Wi-Fi 模块 | Stamp-AddOn C6 For P4（ESP32-C6，ESP-Hosted over SDIO） |
| 省电 | `WIFI_PS_MAX_MODEM`，listen interval 3 |
| 主机 | 自动 light sleep |
| 显示 | 关闭 |

## 构建与烧录

```sh
idf.py -C tests/wifi_light_sleep set-target esp32p4
idf.py -C tests/wifi_light_sleep build
idf.py -C tests/wifi_light_sleep -p <PORT> flash monitor
```

接入点通过 `idf.py -C tests/wifi_light_sleep menuconfig`（PDEMO board 菜单）设置，凭据不写入
仓库。控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 46.3 mA |
| 4.2 V | 39.4 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/wifi_light_sleep/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/wifi_light_sleep/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- Wi-Fi 测试条件：必须装好 Stamp-AddOn C6 For P4 模块；P4 本身没有射频。
- P4 睡眠期间 C6 保持连接，因此电流随信标周期起伏，而不是平直的直流电平。
