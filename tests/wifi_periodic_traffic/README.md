# wifi_periodic_traffic - Wi-Fi periodic traffic

## State

The station is associated with `WIFI_PS_NONE` and sends one 64-byte ICMP echo request every
second to the gateway of the station interface. Display, audio and the unused power rails stay off.
Wi-Fi is provided by the Stamp-AddOn C6 For P4 expansion module over ESP-Hosted (SDIO); the ESP32-P4
itself has no radio.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `wifi_periodic_traffic` |
| Wi-Fi module | Stamp-AddOn C6 For P4 (ESP32-C6, ESP-Hosted over SDIO) |
| Power save | `WIFI_PS_NONE` |
| Traffic | one 64-byte ICMP echo per second |
| Display | off |

## Build and Flash

```sh
idf.py -C tests/wifi_periodic_traffic set-target esp32p4
idf.py -C tests/wifi_periodic_traffic build
idf.py -C tests/wifi_periodic_traffic -p <PORT> flash monitor
```

Set the access point through `idf.py -C tests/wifi_periodic_traffic menuconfig`
(PDEMO board menu); credentials are not stored in the repository. The console is the on-chip
USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 134.5 mA |
| 4.2 V | 119.1 mA |

Curves: [3.7 V curve](../../docs/power-graphs/wifi_periodic_traffic/3.7v.png) · [4.2 V curve](../../docs/power-graphs/wifi_periodic_traffic/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Wi-Fi measurement condition: the Stamp-AddOn C6 For P4 module must be fitted; the P4 has no radio.
- The access point must allow ICMP towards its gateway; otherwise the replies time out.
