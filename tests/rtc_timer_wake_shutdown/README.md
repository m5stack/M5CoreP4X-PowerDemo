# rtc_timer_wake_shutdown - Shutdown with RTC timer wake

## State

The board is switched off through the M5PM1 with the LDO power hold released, but the
RX8130CE 16-bit timer stays armed and the RTC keeps running from the always-on 3V3_L0 domain. When
the timer expires, the M5PM1 powers the whole board up again: the firmware restarts, re-arms the
timer and switches the board off. The curve therefore holds both the shutdown current and one
complete power-up per period.

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `rtc_timer_wake_shutdown` |
| Wake source | RX8130CE 16-bit timer, auto reload |
| Wake path | RX8130 INT -> M5PM1 GPIO4 -> M5PM1 IRQ |
| LDO power hold | released |

## Build and Flash

```sh
idf.py -C tests/rtc_timer_wake_shutdown set-target esp32p4
idf.py -C tests/rtc_timer_wake_shutdown build
idf.py -C tests/rtc_timer_wake_shutdown -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | 8.8 µA |
| 4.2 V | 9.5 µA |

Curves: [3.7 V curve](../../docs/power-graphs/rtc_timer_wake_shutdown/3.7v.png) · [4.2 V curve](../../docs/power-graphs/rtc_timer_wake_shutdown/4.2v.png)

All captures are indexed in the [Power Measurement Graphs](../../docs/power-graphs/README.md) index.

## Notes

- The published value is the shutdown segment of the capture; the periodic power-up is excluded.
- When the board is off it only comes back when the timer expires or the power button (PWR_BTN S1) is pressed once.
- The timer counts from the moment it is armed, so it does not depend on the RTC clock.
