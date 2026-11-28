# full_load - Full load

## State

Combined worst case: continuous active Wi-Fi scanning, the display at 100 % brightness on a
static white frame and a 1 kHz sine at 100 % volume on the speaker. Wi-Fi is provided by the
Stamp-AddOn C6 For P4 expansion module over ESP-Hosted (SDIO); the ESP32-P4 itself has no radio.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `full_load` |
| Wi-Fi module | Stamp-AddOn C6 For P4 (ESP32-C6, ESP-Hosted over SDIO) |
| Wi-Fi load | continuous active scan, all channels |
| Display | 100 % brightness, static white frame |
| Audio | 1 kHz sine at 100 % volume |

## Build and Flash

```sh
idf.py -C tests/full_load set-target esp32p4
idf.py -C tests/full_load build
idf.py -C tests/full_load -p <PORT> flash monitor
```

The full-load path is compiled in only when `CONFIG_PDEMO_FULL_LOAD_ENABLE=y` is set
in `menuconfig` or in a local `sdkconfig`. Keep the supply within its rated current, keep the board
within its thermal limit and be ready to remove the load at any moment. The console is the on-chip
USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 585 mA |
| 4.2 V | 515.5 mA |

Curves: [3.7 V curve](../../docs/power-graphs/full_load/3.7v.png) · [4.2 V curve](../../docs/power-graphs/full_load/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- Wi-Fi measurement condition: the Stamp-AddOn C6 For P4 module must be fitted; the P4 has no radio.
- This is the only state that runs several loads at once; the load runs until the board is powered down.
- The display part alone is `display_only` and the radio part alone is `wifi_scan`.
