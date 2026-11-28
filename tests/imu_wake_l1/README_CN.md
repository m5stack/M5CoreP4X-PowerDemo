# imu_wake_l1 - 待机态 IMU 运动唤醒

## 状态

板卡经 M5PM1 关机并保持 LDO 供电，因此即使 P4 本身断电，3V3_OUT_LDO（L1）域仍为
LSM6DS3TR-C 供电。加速度计持续采样并监测运动；其 ANY_MOTION 中断送到 M5PM1，由 M5PM1
把整机重新上电。板卡保持静止，因此该状态在未触发传感器的情况下维持。提供两个变体，对应
传感器的两种输出数据率。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `imu_wake_l1_odr52`、`imu_wake_l1_odr12` |
| 加速度计 ODR | 52 Hz 或 12.5 Hz，由变体文件选择 |
| LDO 保持 | 保持（L1 域继续带电） |
| 唤醒通路 | LSM6DS3TR-C INT1 -> M5PM1 GPIO0 |

| 变体文件 | 测试 ID | 加速度计 ODR |
|---|---|---|
| `sdkconfig.imu-odr52.defaults` | `imu_wake_l1_odr52` | 52 Hz，最接近 50 Hz 的档位 |
| `sdkconfig.imu-odr12.defaults` | `imu_wake_l1_odr12` | 12.5 Hz，该器件的最低档位 |

## 构建与烧录

```sh
cd tests/imu_wake_l1
idf.py -B build_odr52 -D SDKCONFIG=build_odr52/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr52.defaults" \
  set-target esp32p4 build
idf.py -B build_odr52 -p <PORT> flash monitor
```

12.5 Hz 变体改用 `build_odr12` 与 `sdkconfig.imu-odr12.defaults`。
请在工程目录内构建，并在每次切换变体时删除生成的 `sdkconfig`。控制台走 Type-C 接口上的
芯片内置 USB-Serial-JTAG。

## 结果

| 测试 ID | 3.7 V 平均电流 | 4.2 V 平均电流 |
|---|---:|---:|
| imu_wake_l1_odr52 | 38.8 µA | 39.4 µA |
| imu_wake_l1_odr12 | 22.0 µA | 22.3 µA |

`imu_wake_l1_odr52`：[3.7 V 曲线](../../docs/power-graphs/imu_wake_l1_odr52/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/imu_wake_l1_odr52/4.2v.png)

`imu_wake_l1_odr12`：[3.7 V 曲线](../../docs/power-graphs/imu_wake_l1_odr12/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/imu_wake_l1_odr12/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 关机时 P4 断电，唤醒由 M5PM1 完成。关机状态下，只有出现运动或按一次电源键（PWR_BTN S1）才会重新上电。
- 搬动或触碰板卡会把它唤醒：请把板卡静置在桌面上。
