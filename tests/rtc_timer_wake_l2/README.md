# rtc_timer_wake_l2 - RTC timer wake from deep sleep

## State

The ESP32-P4 is in deep sleep with the RX8130CE 16-bit timer armed in auto-reload mode. When
the timer expires, the RTC raises M5PM1 GPIO4, the M5PM1 pulls its interrupt line to the P4 and the
P4 wakes. Every wake re-arms the timer and returns to deep sleep, so the curve holds both the sleep
current and the short charge of a periodic wake.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `rtc_timer_wake_l2` |
| Wake source | RX8130CE 16-bit timer, auto reload |
| Wake path | RX8130 INT -> M5PM1 GPIO4 -> M5PM1 IRQ -> ESP32-P4 EXT1 |

## Build and Flash

```sh
idf.py -C tests/rtc_timer_wake_l2 set-target esp32p4
idf.py -C tests/rtc_timer_wake_l2 build
idf.py -C tests/rtc_timer_wake_l2 -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 501.1 µA |
| 4.2 V | 465.4 µA |

Curves: [3.7 V curve](../../docs/power-graphs/rtc_timer_wake_l2/3.7v.png) · [4.2 V curve](../../docs/power-graphs/rtc_timer_wake_l2/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The published value is the sleep segment of the capture; the short wake pulses are excluded.
- The 16-bit timer counts from the moment it is armed and does not depend on the RTC clock.
- A wake appears as a short pulse in the curve and restarts the firmware.
