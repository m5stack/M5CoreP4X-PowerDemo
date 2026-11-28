# normal_active - Typical operation

## State

The board runs the typical user workload: the backlight is fixed at 50 %, one full frame is
drawn per second, the CST3XX touch controller is initialized and read every 20 ms, and the RX8130CE
RTC is read once per second. Wi-Fi, BLE, audio and microSD stay off; the ESP32-C6 is not
initialized.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `normal_active` |
| Backlight | 50 % |
| Refresh | 1 Hz |
| Touch / RTC | touch read every 20 ms, RTC read every 1 s |
| Radios | Wi-Fi and BLE off |

## Build and Flash

```sh
idf.py -C tests/normal_active set-target esp32p4
idf.py -C tests/normal_active build
idf.py -C tests/normal_active -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 145.6 mA |
| 4.2 V | 127.5 mA |

Curves: [3.7 V curve](../../docs/power-graphs/normal_active/3.7v.png) · [4.2 V curve](../../docs/power-graphs/normal_active/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The repository does not include LVGL; the refresh is a full-frame solid colour fill, so no animation is part of the value.
