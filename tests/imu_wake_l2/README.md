# imu_wake_l2 - IMU motion wake from deep sleep

## State

The ESP32-P4 is in deep sleep while the LSM6DS3TR-C keeps sampling and watches for motion. The
sensor's ANY_MOTION interrupt is routed to INT1, which reaches the M5PM1; the M5PM1 wakes the P4
through the EXT1 path. The board is left still, so the state is held without triggering the sensor.
Two variants are provided, one per output data rate of the sensor.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test ids | `imu_wake_l2_odr52`, `imu_wake_l2_odr12` |
| Accelerometer ODR | 52 Hz or 12.5 Hz, selected by the variant file |
| Wake path | LSM6DS3TR-C INT1 -> M5PM1 GPIO0 -> ESP32-P4 EXT1 |

| Variant file | Test id | Accelerometer ODR |
|---|---|---|
| `sdkconfig.imu-odr52.defaults` | `imu_wake_l2_odr52` | 52 Hz, the closest step to 50 Hz |
| `sdkconfig.imu-odr12.defaults` | `imu_wake_l2_odr12` | 12.5 Hz, the lowest step of the part |

The LSM6DS3TR-C has no 50 Hz step and no 0.78 Hz step, so 52 Hz and 12.5 Hz are the two ends of the
requested range.

## Build and Flash

```sh
cd tests/imu_wake_l2
idf.py -B build_odr52 -D SDKCONFIG=build_odr52/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.imu-odr52.defaults" \
  set-target esp32p4 build
idf.py -B build_odr52 -p <PORT> flash monitor
```

The 12.5 Hz variant uses `build_odr12` and `sdkconfig.imu-odr12.defaults` instead.
Build from inside the project directory: `idf.py` resolves `-B` against the shell directory but
resolves `SDKCONFIG` against the project directory. Remove the generated `sdkconfig` before the
first configuration and whenever you switch variants. The console is the on-chip USB-Serial-JTAG
port on the Type-C connector.

## Results

| Test id | 3.7 V average current | 4.2 V average current |
|---|---:|---:|
| imu_wake_l2_odr52 | 527.6 µA | 490.9 µA |
| imu_wake_l2_odr12 | 508.2 µA | 474.3 µA |

`imu_wake_l2_odr52`: [3.7 V curve](../../docs/power-graphs/imu_wake_l2_odr52/3.7v.png) · [4.2 V curve](../../docs/power-graphs/imu_wake_l2_odr52/4.2v.png)

`imu_wake_l2_odr12`: [3.7 V curve](../../docs/power-graphs/imu_wake_l2_odr12/3.7v.png) · [4.2 V curve](../../docs/power-graphs/imu_wake_l2_odr12/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Moving or handling the board wakes it: the firmware restarts and the current shows a wake pulse. Keep the board still on the desk.
- A motion threshold that is too loose can be triggered by desk vibration.
