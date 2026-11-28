# imu_wake_l2 - 深睡态 IMU 运动唤醒

## 状态

ESP32-P4 处于深睡，LSM6DS3TR-C 持续采样并监测运动。传感器的 ANY_MOTION 中断输出到 INT1，
再送到 M5PM1；M5PM1 经 EXT1 通路唤醒 P4。板卡保持静止，因此该状态在未触发传感器的情况下
维持。提供两个变体，对应传感器的两种输出数据率。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `imu_wake_l2_odr52`、`imu_wake_l2_odr12` |
| 加速度计 ODR | 52 Hz 或 12.5 Hz，由变体文件选择 |
| 唤醒通路 | LSM6DS3TR-C INT1 -> M5PM1 GPIO0 -> ESP32-P4 EXT1 |

| 变体文件 | 测试 ID | 加速度计 ODR |
|---|---|---|
| `sdkconfig.imu-odr52.defaults` | `imu_wake_l2_odr52` | 52 Hz，最接近 50 Hz 的档位 |
| `sdkconfig.imu-odr12.defaults` | `imu_wake_l2_odr12` | 12.5 Hz，该器件的最低档位 |

LSM6DS3TR-C 既没有 50 Hz 档位，也没有 0.78 Hz 档位，因此 52 Hz 与 12.5 Hz 是所需范围的两端。

## 构建与烧录

```sh
cd tests/imu_wake_l2
idf.py -B build_odr52 -D SDKCONFIG=build_odr52/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr52.defaults" \
  set-target esp32p4 build
idf.py -B build_odr52 -p <PORT> flash monitor
```

12.5 Hz 变体改用 `build_odr12` 与 `sdkconfig.imu-odr12.defaults`。
请在工程目录内构建：`idf.py` 的 `-B` 相对 shell 当前目录解析，而 `SDKCONFIG` 相对工程目录
解析。首次配置前以及每次切换变体前，先删除生成的 `sdkconfig`。控制台走 Type-C 接口上的芯片
内置 USB-Serial-JTAG。

## 结果

| 测试 ID | 3.7 V 平均电流 | 4.2 V 平均电流 |
|---|---:|---:|
| imu_wake_l2_odr52 | 527.6 µA | 490.9 µA |
| imu_wake_l2_odr12 | 508.2 µA | 474.3 µA |

`imu_wake_l2_odr52`：[3.7 V 曲线](../../docs/power-graphs/imu_wake_l2_odr52/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/imu_wake_l2_odr52/4.2v.png)

`imu_wake_l2_odr12`：[3.7 V 曲线](../../docs/power-graphs/imu_wake_l2_odr12/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/imu_wake_l2_odr12/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 搬动或触碰板卡会把它唤醒：固件重新启动，电流上出现一个唤醒脉冲。请把板卡静置在桌面上。
- 运动阈值过松时，桌面振动也可能触发唤醒。
