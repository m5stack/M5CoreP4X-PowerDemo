# l0_shutdown - L0 shutdown

## State

The board is switched off through the M5PM1 with the LDO power hold released. Only the
always-on 3V3_L0 domain stays powered, which carries the M5PM1 and the RX8130CE RTC. The
ESP32-P4, the 3V3_L2 domain (touch controller) and every L3B branch (LCD, audio, IR, microSD,
Ethernet PHY, IMU) lose power. No wake source is armed, so the board stays off until the power
button is pressed.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `l0_shutdown` |
| Wake sources | none (RTC, IMU and touch disabled) |
| LDO power hold | released |

## Build and Flash

```sh
idf.py -C tests/l0_shutdown set-target esp32p4
idf.py -C tests/l0_shutdown build
idf.py -C tests/l0_shutdown -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 8.8 µA |
| 4.2 V | 9.5 µA |

Curves: [3.7 V curve](../../docs/power-graphs/l0_shutdown/3.7v.png) · [4.2 V curve](../../docs/power-graphs/l0_shutdown/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- There is no wake source: once the board is off it does not come back by itself. Press the power button (PWR_BTN S1) once to start the board again.
- The RTC keeps running from the always-on domain even though its interrupt is disabled; that current is part of this state.
- The USB console disappears when the board switches off. That is expected.
