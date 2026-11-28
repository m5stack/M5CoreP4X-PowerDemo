# backlight_levels - Backlight levels

## State

One project builds three states that differ only in the backlight duty cycle: the LCD and
touch are initialized, one static white frame is drawn and the refresh is stopped. The backlight is
set to 0 %, 50 % or 100 %. Wi-Fi, BLE, audio, microSD and IR stay off, and the ESP32-C6 is not
initialized.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test ids | `backlight_0`, `backlight_50`, `backlight_100` |
| Backlight | 0 %, 50 % or 100 %, selected by the variant file |
| Frame | one static white frame, refresh stopped |

| Variant file | Test id | Backlight |
|---|---|---:|
| `sdkconfig.backlight-0.defaults` | `backlight_0` | 0 % |
| `sdkconfig.backlight-50.defaults` | `backlight_50` | 50 % |
| `sdkconfig.backlight-100.defaults` | `backlight_100` | 100 % |

## Build and Flash

```sh
cd tests/backlight_levels
idf.py -B build_bl0 -D SDKCONFIG=build_bl0/sdkconfig \
  -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.backlight-0.defaults" \
  set-target esp32p4 build
idf.py -B build_bl0 -p <PORT> flash monitor
```

Use `build_bl50` / `build_bl100` with the matching variant file for the other two
levels. Each level uses its own build directory and `sdkconfig`, so the builds do not overwrite each
other. The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Test id | 3.7 V average current | 4.2 V average current |
|---|---:|---:|
| backlight_0 | 82.2 mA | 73.1 mA |
| backlight_50 | 145.3 mA | 127.3 mA |
| backlight_100 | 218.0 mA | 188.1 mA |

`backlight_0`: [3.7 V curve](../../docs/power-graphs/backlight_0/3.7v.png) · [4.2 V curve](../../docs/power-graphs/backlight_0/4.2v.png)

`backlight_50`: [3.7 V curve](../../docs/power-graphs/backlight_50/3.7v.png) · [4.2 V curve](../../docs/power-graphs/backlight_50/4.2v.png)

`backlight_100`: [3.7 V curve](../../docs/power-graphs/backlight_100/3.7v.png) · [4.2 V curve](../../docs/power-graphs/backlight_100/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- `backlight_0` keeps the frame buffer and the panel scan; only the backlight PWM is off.
- `backlight_100` is the same state as `display_only` and is used to cross-check the level definition.
- The backlight PWM carrier is 50 kHz; the switching transient is outside the recorded state.
