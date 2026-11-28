# touch_wake_l2 - Touch wake from deep sleep

## State

The ESP32-P4 is in deep sleep with the CST3XX touch controller still running. The controller
is fed from the always-on 3V3_L2 rail, so the LCD rail can be switched off without losing touch. Its
interrupt output reaches the P4 on GPIO1, which is part of the EXT1 wake path. The panel is left
untouched, so the state is held without a touch event.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `touch_wake_l2` |
| Wake source | CST3XX touch interrupt -> ESP32-P4 GPIO1 (EXT1) |
| Touch supply | always-on 3V3_L2 rail |
| LCD rail | off |

## Build and Flash

```sh
idf.py -C tests/touch_wake_l2 set-target esp32p4
idf.py -C tests/touch_wake_l2 build
idf.py -C tests/touch_wake_l2 -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 1.02 mA |
| 4.2 V | 0.94 mA |

Curves: [3.7 V curve](../../docs/power-graphs/touch_wake_l2/3.7v.png) · [4.2 V curve](../../docs/power-graphs/touch_wake_l2/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The LCD panel is not part of this state: only the LCD rail is off, the touch controller stays powered.
- Touching the panel wakes the board. Do not touch the panel or its edges while the state is being observed.
