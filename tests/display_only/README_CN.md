# display_only - 100 % 亮度静态白屏

## 状态

显示负载状态：LCD 与触摸完成初始化，绘制一帧静态白屏后停止刷新，CPU 处于空闲。背光保持
100 %。音频、microSD、IR、Wi-Fi 与 BLE 关闭，ESP32-C6 不初始化。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `display_only` |
| 背光 | 100 % |
| 帧 | 一帧静态白屏，已停止刷新 |
| 无线 | Wi-Fi 与 BLE 关闭 |

## 构建与烧录

```sh
idf.py -C tests/display_only set-target esp32p4
idf.py -C tests/display_only build
idf.py -C tests/display_only -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 217.8 mA |
| 4.2 V | 188.1 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/display_only/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/display_only/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 没有写入新帧时，MIPI-DSI 面板仍持续扫描自己的帧缓存，因此面板刷新电流计入该状态。
- 白屏是一次 RGB565 `0xFFFF` 填充；背光保持 100 %。
- 该状态是 `full_load` 中的显示部分。
