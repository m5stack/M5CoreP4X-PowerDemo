# wifi_periodic_traffic - Wi-Fi 周期流量

## 状态

STA 以 `WIFI_PS_NONE` 建立连接，并每秒向 STA 接口的网关发送一个 64 字节 ICMP echo request。
显示、音频与未使用的电源轨保持关闭。Wi-Fi 由 Stamp-AddOn C6 For P4 扩展模块经
ESP-Hosted（SDIO）提供；ESP32-P4 本身没有射频。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `wifi_periodic_traffic` |
| Wi-Fi 模块 | Stamp-AddOn C6 For P4（ESP32-C6，ESP-Hosted over SDIO） |
| 省电 | `WIFI_PS_NONE` |
| 流量 | 每秒一个 64 字节 ICMP echo |
| 显示 | 关闭 |

## 构建与烧录

```sh
idf.py -C tests/wifi_periodic_traffic set-target esp32p4
idf.py -C tests/wifi_periodic_traffic build
idf.py -C tests/wifi_periodic_traffic -p <PORT> flash monitor
```

接入点通过 `idf.py -C tests/wifi_periodic_traffic menuconfig`（PDEMO board 菜单）设置，凭据
不写入仓库。控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 134.5 mA |
| 4.2 V | 119.1 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/wifi_periodic_traffic/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/wifi_periodic_traffic/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- Wi-Fi 测试条件：必须装好 Stamp-AddOn C6 For P4 模块；P4 本身没有射频。
- 接入点必须允许指向其网关的 ICMP，否则应答会超时。
