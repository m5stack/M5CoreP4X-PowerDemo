# normal_active - 典型工况

## 状态

板卡运行典型的用户负载：背光固定在 50 %，每秒绘制一帧完整画面，CST3XX 触摸控制器完成初始化并
每 20 ms 读取一次，RX8130CE RTC 每秒读取一次。Wi-Fi、BLE、音频与 microSD 保持关闭；ESP32-C6
不初始化。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `normal_active` |
| 背光 | 50 % |
| 刷新 | 1 Hz |
| 触摸 / RTC | 触摸每 20 ms 读取一次，RTC 每 1 s 读取一次 |
| 无线 | Wi-Fi 与 BLE 关闭 |

## 构建与烧录

```sh
idf.py -C tests/normal_active set-target esp32p4
idf.py -C tests/normal_active build
idf.py -C tests/normal_active -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 145.6 mA |
| 4.2 V | 127.5 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/normal_active/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/normal_active/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 仓库不包含 LVGL；刷新是一次整帧纯色填充，因此该数值不含动画开销。
