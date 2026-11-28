# wifi_connected - Wi-Fi station connected

## State

The station is associated with the configured access point with power save disabled
(`WIFI_PS_NONE`) and no periodic traffic. Display, audio and the unused power rails stay off. Wi-Fi is
provided by the Stamp-AddOn C6 For P4 expansion module over ESP-Hosted (SDIO); the ESP32-P4 itself
has no radio.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `wifi_connected` |
| Wi-Fi module | Stamp-AddOn C6 For P4 (ESP32-C6, ESP-Hosted over SDIO) |
| Power save | `WIFI_PS_NONE` |
| Traffic | none |
| Display | off |

## Build and Flash

```sh
idf.py -C tests/wifi_connected set-target esp32p4
idf.py -C tests/wifi_connected build
idf.py -C tests/wifi_connected -p <PORT> flash monitor
```

Set the access point through `idf.py -C tests/wifi_connected menuconfig` (PDEMO board
menu); credentials are not stored in the repository. The console is the on-chip USB-Serial-JTAG port
on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 134.4 mA |
| 4.2 V | 118.5 mA |

Curves: [3.7 V curve](../../docs/power-graphs/wifi_connected/3.7v.png) · [4.2 V curve](../../docs/power-graphs/wifi_connected/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Wi-Fi measurement condition: the Stamp-AddOn C6 For P4 module must be fitted; the P4 has no radio.
- `WIFI_PS_NONE` keeps the radio awake between beacons.
- The access point channel and signal strength are reported at boot but are not part of the published value.
