# <dir> - <state in one line>

## State

<What the board does in this state: which rails stay on, which wake source is armed, and what the
CPU/peripheral activity is.>

## Configuration

| Item | Value |
|---|---|
| Board | M5Stack CoreP4X (SKU C157) |
| Target | esp32p4 |
| ESP-IDF | 6.1 |
| Test id | `<ID>` |
| <state parameter> | <value> |

## Build and Flash

```sh
idf.py -C tests/<dir> set-target esp32p4
idf.py -C tests/<dir> build
idf.py -C tests/<dir> -p <PORT> flash monitor
```

The console is the on-chip USB-Serial-JTAG port on the Type-C connector.

## Results

| Voltage | Average current |
|---|---:|
| 3.7 V | <value> |
| 4.2 V | <value> |

Curves: add the 3.7 V and 4.2 V images for this state to `docs/power-graphs/<dir>/` and list them in
the graph index.

## Notes

- <known limitation or observation rule>
