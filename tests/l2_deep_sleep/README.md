# l2_deep_sleep - L2 deep sleep

## State

The ESP32-P4 is in deep sleep with PSRAM retained. Every rail that the M5PM1 controls is
switched off, the ESP32-C6 companion is held in reset and the peripheral pins are parked. No wake
source is armed; only the power-button path stays connected, so the board stays asleep until it is
reset or power-cycled.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `l2_deep_sleep` |
| Wake sources | none (only the power button path) |

## Build and Flash

```sh
idf.py -C tests/l2_deep_sleep set-target esp32p4
idf.py -C tests/l2_deep_sleep build
idf.py -C tests/l2_deep_sleep -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 492.0 µA |
| 4.2 V | 466.7 µA |

Curves: [3.7 V curve](../../docs/power-graphs/l2_deep_sleep/3.7v.png) · [4.2 V curve](../../docs/power-graphs/l2_deep_sleep/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- PSRAM is retained in deep sleep and is part of the current.
- The always-on 3V3_L2 domain keeps the touch controller powered, so its standby current is part of this state.
- With no wake source the board only leaves this state through a reset or a power cycle.
