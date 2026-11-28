# 第三方组件声明

本仓库在 `components/` 下收录了七个第三方组件，全部原样复制自参考固件 `M5CoreP4X-UserDemo`
的提交 `cd1e1bd0bfd4b6e51a4898999b33a9392ea11f65`。另有两条驱动源码树嵌套在
`otool_esp_component` 内部。它们都保留了各自的上游许可证文件；构建时从 ESP 组件注册表拉取的
组件列在 [`components/README.md`](components/README.md#registry-dependencies) 中。修改规则与快照
说明同样见该文件。

| 组件 | 参考仓库中的源路径 | 参考提交 | 上游地址 | 上游版本 / 提交 | 许可证 |
|---|---|---|---|---|---|
| `M5PM1` | `components/M5PM1` | `cd1e1bd0` | <https://github.com/m5stack/M5PM1> | 1.0.7 / `be9a5456c007c333e7ac963f33bfde1ffa5d82ee` | MIT |
| `M5IOE1` | `components/M5IOE1` | `cd1e1bd0` | <https://github.com/m5stack/M5IOE1.git> | 1.0.9 / `846eec7d05e25c09013be2acdb8804487f48a62e` | MIT |
| `otool_esp_component` | `components/otool_esp_component` | `cd1e1bd0` | <https://github.com/onexs-xsi/otool_esp_component.git> | 清单未声明 / `82406f282adfe54e7bee5f46f9b54ba935e953b4` | MIT |
| `esp_lcd_st7102` | `components/m5_corep4_component/third_party_component/esp_lcd_st7102` | `cd1e1bd0` | <https://github.com/espressif/esp-iot-solution/tree/master/components/display/lcd/esp_lcd_st7102> | 1.0.0 / `d09966201afeab0135aa741e8ad6ed5a1ed09b6a` | Apache-2.0 |
| `esp_lcd_touch_cst3xx` | `components/m5_corep4_component/third_party_component/esp_lcd_touch_cst3xx` | `cd1e1bd0` | 清单未声明 | 清单未声明 | Apache-2.0 |
| `esp-hosted-mcu` | `components/m5_corep4_component/third_party_component/esp-hosted-mcu` | `cd1e1bd0` | <https://github.com/espressif/esp-hosted-mcu> | 2.12.9 / 未记录 | Apache-2.0 |
| `esp_wifi_remote` | `components/m5_corep4_component/third_party_component/esp_wifi_remote` | `cd1e1bd0` | <https://github.com/espressif/esp-wifi-remote> | 1.4.0 / 未记录 | Apache-2.0 |
| `BMI270_SensorAPI` | `components/otool_esp_component/otool_bmi270/BMI270_SensorAPI` | `cd1e1bd0` | <https://github.com/boschsensortec/BMI270_SensorAPI.git> | 清单未声明 / `41129fcfe39c583ee5462d79195741945d51c1fe` | BSD-3-Clause |
| `BMM150_SensorAPI` | `components/otool_esp_component/otool_bmi270/BMM150_SensorAPI` | `cd1e1bd0` | <https://github.com/boschsensortec/BMM150_SensorAPI.git> | 清单未声明 / `0dce0617873cda1f6d51f6b7b961fdc2641e0c7c` | BSD-3-Clause |

两条 Bosch Sensortec 源码树嵌套在 `otool_esp_component/otool_bmi270` 之下，各自带有 `LICENSE`，
没有自己的组件清单。许可证正文均未改动：`M5PM1`、`M5IOE1`、`otool_esp_component`、
`esp-hosted-mcu`、`esp_wifi_remote`、`BMI270_SensorAPI`、`BMM150_SensorAPI` 使用 `LICENSE`；
`esp_lcd_st7102`、`esp_lcd_touch_cst3xx` 使用 `license.txt`。本仓库自有代码按 MIT 许可证发布，
正文见 [`LICENSE`](LICENSE)；参考固件中的 `m5_corep4_component` 有意不作收录，仅复用其引脚映射
头文件，具体见 [`components/README.md`](components/README.md)。
