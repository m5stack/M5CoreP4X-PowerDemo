# wifi_scan - Continuous Wi-Fi scan

## State

The station performs continuous active scans on all channels without associating, while the
display holds a static white frame at 100 % brightness. Audio and the unused power rails stay off.
Wi-Fi is provided by the Stamp-AddOn C6 For P4 expansion module over ESP-Hosted (SDIO); the ESP32-P4
itself has no radio.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `wifi_scan` |
| Wi-Fi module | Stamp-AddOn C6 For P4 (ESP32-C6, ESP-Hosted over SDIO) |
| Scan | active, all channels, not associated |
| Display | 100 % brightness |

## Build and Flash

```sh
idf.py -C tests/wifi_scan set-target esp32p4
idf.py -C tests/wifi_scan build
idf.py -C tests/wifi_scan -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 308.2 mA |
| 4.2 V | 268.7 mA |

Curves: [3.7 V curve](../../docs/power-graphs/wifi_scan/3.7v.png) · [4.2 V curve](../../docs/power-graphs/wifi_scan/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Wi-Fi measurement condition: the Stamp-AddOn C6 For P4 module must be fitted; the P4 has no radio. No association is needed, so no credentials are used.
- The scan bursts are averaged over the whole capture; the value is not a steady current.
- This state is the radio part of `full_load`.
