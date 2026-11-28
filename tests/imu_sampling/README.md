# imu_sampling - IMU continuous sampling at 104 Hz

## State

The LSM6DS3TR-C runs its accelerometer and gyroscope at 104 Hz and the firmware reads the sensor
every 10 ms. The sensor is powered from the 3V3_OUT_LDO (L1) domain. The LCD and touch are not
initialized, audio and the unused rails are off, and Wi-Fi, BLE and microSD stay off.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `imu_sampling` |
| Sensor | LSM6DS3TR-C, accelerometer and gyroscope at 104 Hz |
| Read interval | 10 ms |
| Display / radios | off |

## Build and Flash

```sh
idf.py -C tests/imu_sampling set-target esp32p4
idf.py -C tests/imu_sampling build
idf.py -C tests/imu_sampling -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 49.0 mA |
| 4.2 V | 43.5 mA |

Curves: [3.7 V curve](../../docs/power-graphs/imu_sampling/3.7v.png) · [4.2 V curve](../../docs/power-graphs/imu_sampling/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The read interval and the ODR are fixed: a FIFO batch read or a motion-interrupt path would give a different current and cannot be mixed with this value.
- The sample values are not printed; periodic logging would add to the measured current.
