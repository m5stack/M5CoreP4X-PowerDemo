# Third-party notices

This repository vendors seven third-party components under `components/`, copied verbatim from the
reference firmware `M5CoreP4X-UserDemo` at commit `cd1e1bd0bfd4b6e51a4898999b33a9392ea11f65`. Two
further driver trees are nested inside `otool_esp_component`. All of them keep their upstream license
files; components pulled from the ESP Component Registry at build time are listed in
[`components/README.md`](components/README.md#registry-dependencies). Editing rules and snapshot
details are also in [`components/README.md`](components/README.md).

| Component | Source path in the reference repo | Reference commit | Upstream URL | Upstream version / commit | License |
|---|---|---|---|---|---|
| `M5PM1` | `components/M5PM1` | `cd1e1bd0` | <https://github.com/m5stack/M5PM1> | 1.0.7 / `be9a5456c007c333e7ac963f33bfde1ffa5d82ee` | MIT |
| `M5IOE1` | `components/M5IOE1` | `cd1e1bd0` | <https://github.com/m5stack/M5IOE1.git> | 1.0.9 / `846eec7d05e25c09013be2acdb8804487f48a62e` | MIT |
| `otool_esp_component` | `components/otool_esp_component` | `cd1e1bd0` | <https://github.com/onexs-xsi/otool_esp_component.git> | not declared in the manifest / `82406f282adfe54e7bee5f46f9b54ba935e953b4` | MIT |
| `esp_lcd_st7102` | `components/m5_corep4_component/third_party_component/esp_lcd_st7102` | `cd1e1bd0` | <https://github.com/espressif/esp-iot-solution/tree/master/components/display/lcd/esp_lcd_st7102> | 1.0.0 / `d09966201afeab0135aa741e8ad6ed5a1ed09b6a` | Apache-2.0 |
| `esp_lcd_touch_cst3xx` | `components/m5_corep4_component/third_party_component/esp_lcd_touch_cst3xx` | `cd1e1bd0` | not declared in the manifest | not declared in the manifest | Apache-2.0 |
| `esp-hosted-mcu` | `components/m5_corep4_component/third_party_component/esp-hosted-mcu` | `cd1e1bd0` | <https://github.com/espressif/esp-hosted-mcu> | 2.12.9 / not recorded | Apache-2.0 |
| `esp_wifi_remote` | `components/m5_corep4_component/third_party_component/esp_wifi_remote` | `cd1e1bd0` | <https://github.com/espressif/esp-wifi-remote> | 1.4.0 / not recorded | Apache-2.0 |
| `BMI270_SensorAPI` | `components/otool_esp_component/otool_bmi270/BMI270_SensorAPI` | `cd1e1bd0` | <https://github.com/boschsensortec/BMI270_SensorAPI.git> | not declared / `41129fcfe39c583ee5462d79195741945d51c1fe` | BSD-3-Clause |
| `BMM150_SensorAPI` | `components/otool_esp_component/otool_bmi270/BMM150_SensorAPI` | `cd1e1bd0` | <https://github.com/boschsensortec/BMM150_SensorAPI.git> | not declared / `0dce0617873cda1f6d51f6b7b961fdc2641e0c7c` | BSD-3-Clause |

The two Bosch Sensortec trees are nested copies inside `otool_esp_component/otool_bmi270` and carry
their own `LICENSE` files; they have no component manifest of their own. The license texts are kept
unmodified: `LICENSE` in `M5PM1`, `M5IOE1`, `otool_esp_component`, `esp-hosted-mcu`,
`esp_wifi_remote`, `BMI270_SensorAPI` and `BMM150_SensorAPI`; `license.txt` in `esp_lcd_st7102` and
`esp_lcd_touch_cst3xx`. Project-owned source code is released under the MIT License in
[`LICENSE`](LICENSE); `m5_corep4_component` from the reference firmware is deliberately not vendored,
and only its pin map header is reused, as noted in [`components/README.md`](components/README.md).
