# imu_sampling - IMU 以 104 Hz 连续采样

## 状态

LSM6DS3TR-C 的加速度计与陀螺仪按 104 Hz 运行，固件每 10 ms 读取一次传感器。传感器由
3V3_OUT_LDO（L1）域供电。LCD 与触摸不初始化，音频与未使用的电源轨关闭，Wi-Fi、BLE 与
microSD 保持关闭。

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `imu_sampling` |
| 传感器 | LSM6DS3TR-C，加速度计与陀螺仪 104 Hz |
| 读取间隔 | 10 ms |
| 显示 / 无线 | 关闭 |

## 构建与烧录

```sh
idf.py -C tests/imu_sampling set-target esp32p4
idf.py -C tests/imu_sampling build
idf.py -C tests/imu_sampling -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | 49.0 mA |
| 4.2 V | 43.5 mA |

曲线：[3.7 V 曲线](../../docs/power-graphs/imu_sampling/3.7v.png) · [4.2 V 曲线](../../docs/power-graphs/imu_sampling/4.2v.png)

全部曲线都收录在[功耗测量曲线](../../docs/power-graphs/README_CN.md)索引中。

## 备注

- 读取间隔与 ODR 是固定的：改用 FIFO 批量读取或运动中断通路会得到不同的电流，不能与该数值混用。
- 不打印采样值；周期性打印会增加实测电流。
