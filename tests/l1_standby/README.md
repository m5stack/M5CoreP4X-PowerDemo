# l1_standby - L1 standby

## State

The board is switched off through the M5PM1 while the LDO power hold is kept, so the
3V3_OUT_LDO (L1) domain stays powered. That domain carries only the LSM6DS3TR-C, which is left in
power-down (ODR = 0). The ESP32-P4, the 3V3_L2 domain (touch controller) and every L3B branch are
unpowered. No wake source is armed: the board stays in standby until the power button is pressed.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `l1_standby` |
| LDO power hold | kept (3V3_OUT_LDO stays powered) |
| IMU | LSM6DS3TR-C in power-down, ODR = 0 |
| Wake sources | none (RTC, IMU and touch disabled) |

## Build and Flash

```sh
idf.py -C tests/l1_standby set-target esp32p4
idf.py -C tests/l1_standby build
idf.py -C tests/l1_standby -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 13.0 µA |
| 4.2 V | 17.2 µA |

Curves: [3.7 V curve](../../docs/power-graphs/l1_standby/3.7v.png) · [4.2 V curve](../../docs/power-graphs/l1_standby/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- There is no wake source: press the power button (PWR_BTN S1) once to start the board again.
- The USB console disappears when the board switches off. That is expected.
