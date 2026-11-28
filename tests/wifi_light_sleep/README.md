# wifi_light_sleep - Wi-Fi with modem and host power save

## State

The station is associated with `WIFI_PS_MAX_MODEM`, listen interval 3, and the host enables
automatic light sleep. Display, audio and the unused power rails stay off. Wi-Fi is provided by the
Stamp-AddOn C6 For P4 expansion module over ESP-Hosted (SDIO); the ESP32-P4 itself has no radio.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `wifi_light_sleep` |
| Wi-Fi module | Stamp-AddOn C6 For P4 (ESP32-C6, ESP-Hosted over SDIO) |
| Power save | `WIFI_PS_MAX_MODEM`, listen interval 3 |
| Host | automatic light sleep |
| Display | off |

## Build and Flash

```sh
idf.py -C tests/wifi_light_sleep set-target esp32p4
idf.py -C tests/wifi_light_sleep build
idf.py -C tests/wifi_light_sleep -p <PORT> flash monitor
```

Set the access point through `idf.py -C tests/wifi_light_sleep menuconfig` (PDEMO
board menu); credentials are not stored in the repository. The console is the on-chip
USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 46.3 mA |
| 4.2 V | 39.4 mA |

Curves: [3.7 V curve](../../docs/power-graphs/wifi_light_sleep/3.7v.png) · [4.2 V curve](../../docs/power-graphs/wifi_light_sleep/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Wi-Fi measurement condition: the Stamp-AddOn C6 For P4 module must be fitted; the P4 has no radio.
- The C6 keeps the association while the P4 sleeps, so the current follows the beacon period instead of being a flat DC level.
