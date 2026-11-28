# backlight_levels - 背光档位

## 状态

同一个工程构建三个状态，彼此只差背光占空比：LCD 与触摸完成初始化，绘制一帧静态白屏后停止
刷新。背光分别设为 0 %、50 % 或 100 %。Wi-Fi、BLE、音频、microSD 与 IR 保持关闭，
ESP32-C6 不初始化。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `backlight_0`、`backlight_50`、`backlight_100` |
| 背光 | 0 %、50 % 或 100 %，由变体文件选择 |
| 帧 | 一帧静态白屏，已停止刷新 |

| 变体文件 | 测试 ID | 背光 |
|---|---|---:|
| `sdkconfig.backlight-0.defaults` | `backlight_0` | 0 % |
| `sdkconfig.backlight-50.defaults` | `backlight_50` | 50 % |
| `sdkconfig.backlight-100.defaults` | `backlight_100` | 100 % |

## 构建与烧录

```sh
cd tests/backlight_levels
idf.py -B build_bl0 -D SDKCONFIG=build_bl0/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.backlight-0.defaults" \
  set-target esp32p4 build
idf.py -B build_bl0 -p <PORT> flash monitor
```

另外两个档位用 `build_bl50` / `build_bl100` 配合对应的变体文件。每个档位使用自己的构建目录
与 `sdkconfig`，因此各次构建不会互相覆盖。控制台走 Type-C 接口上的芯片内置
USB-Serial-JTAG。

## 结果

| 测试 ID | 3.7 V 平均电流 | 4.2 V 平均电流 |
|---|---:|---:|
| backlight_0 | 82.2 mA | 73.1 mA |
| backlight_50 | 145.3 mA | 127.3 mA |
| backlight_100 | 218.0 mA | 188.1 mA |

`backlight_0`：[3.7 V 曲线](../../docs/power-graphs/backlight_0/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/backlight_0/4.2v.png)

`backlight_50`：[3.7 V 曲线](../../docs/power-graphs/backlight_50/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/backlight_50/4.2v.png)

`backlight_100`：[3.7 V 曲线](../../docs/power-graphs/backlight_100/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/backlight_100/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- `backlight_0` 保留帧缓存与面板扫描，只有背光 PWM 关闭。
- `backlight_100` 与 `display_only` 是同一状态，用于交叉核对档位定义。
- 背光 PWM 载波为 50 kHz；开关瞬态不在所记录的区间内。
