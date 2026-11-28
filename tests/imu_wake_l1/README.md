# imu_wake_l1 - IMU motion wake from L1 standby

## State

The board is switched off through the M5PM1 while the LDO power hold is kept, so the
3V3_OUT_LDO (L1) domain keeps the LSM6DS3TR-C powered even though the P4 itself has no power. The
accelerometer keeps sampling and watches for motion; its ANY_MOTION interrupt reaches the M5PM1,
which powers the board up again. The board is left still, so the state is held without triggering
the sensor. Two variants are provided, one per output data rate of the sensor.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test ids | `imu_wake_l1_odr52`, `imu_wake_l1_odr12` |
| Accelerometer ODR | 52 Hz or 12.5 Hz, selected by the variant file |
| LDO power hold | kept (the L1 domain stays powered) |
| Wake path | LSM6DS3TR-C INT1 -> M5PM1 GPIO0 |

| Variant file | Test id | Accelerometer ODR |
|---|---|---|
| `sdkconfig.imu-odr52.defaults` | `imu_wake_l1_odr52` | 52 Hz, the closest step to 50 Hz |
| `sdkconfig.imu-odr12.defaults` | `imu_wake_l1_odr12` | 12.5 Hz, the lowest step of the part |

## Build and Flash

```sh
cd tests/imu_wake_l1
idf.py -B build_odr52 -D SDKCONFIG=build_odr52/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr52.defaults" \
  set-target esp32p4 build
idf.py -B build_odr52 -p <PORT> flash monitor
```

The 12.5 Hz variant uses `build_odr12` and `sdkconfig.imu-odr12.defaults` instead.
Build from inside the project directory and remove the generated `sdkconfig` whenever you switch
variants. The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Test id | 3.7 V average current | 4.2 V average current |
|---|---:|---:|
| imu_wake_l1_odr52 | 38.8 µA | 39.4 µA |
| imu_wake_l1_odr12 | 22.0 µA | 22.3 µA |

`imu_wake_l1_odr52`: [3.7 V curve](../../docs/power-graphs/imu_wake_l1_odr52/3.7v.png) · [4.2 V curve](../../docs/power-graphs/imu_wake_l1_odr52/4.2v.png)

`imu_wake_l1_odr12`: [3.7 V curve](../../docs/power-graphs/imu_wake_l1_odr12/3.7v.png) · [4.2 V curve](../../docs/power-graphs/imu_wake_l1_odr12/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The P4 has no power while the board is off; the M5PM1 performs the wake. When the board is off it only comes back on motion or when the power button (PWR_BTN S1) is pressed once.
- Moving or handling the board wakes it: keep the board still on the desk.
