# display_only - Static white frame at full brightness

## State

Display load state: the LCD and touch are initialized, one static white frame is drawn and the
refresh is then stopped, leaving the CPU idle. The backlight stays at 100 %. Audio, microSD, IR,
Wi-Fi and BLE are off and the ESP32-C6 is not initialized.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `display_only` |
| Backlight | 100 % |
| Frame | one static white frame, refresh stopped |
| Radios | Wi-Fi and BLE off |

## Build and Flash

```sh
idf.py -C tests/display_only set-target esp32p4
idf.py -C tests/display_only build
idf.py -C tests/display_only -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 217.8 mA |
| 4.2 V | 188.1 mA |

Curves: [3.7 V curve](../../docs/power-graphs/display_only/3.7v.png) · [4.2 V curve](../../docs/power-graphs/display_only/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The MIPI-DSI panel keeps scanning its frame buffer when no new frame is written, so the panel refresh current is part of this state.
- The white frame is a single RGB565 `0xFFFF` fill; the backlight stays at 100 %.
- This state is the display part of `full_load`.
