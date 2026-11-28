# <dir> - <一行说明该状态>

## 状态

<该状态下板卡的行为：哪些电源轨保持带电、布防了哪个唤醒源，以及 CPU / 外设的活动情况。>

## 配置

| 项目 | 取值 |
|---|---|
| 板卡 | M5Stack CoreP4X（SKU C157） |
| 目标 | esp32p4 |
| ESP-IDF | 6.1 |
| 测试 ID | `<ID>` |
| <状态参数> | <取值> |

## 构建与烧录

```sh
idf.py -C tests/<dir> set-target esp32p4
idf.py -C tests/<dir> build
idf.py -C tests/<dir> -p <PORT> flash monitor
```

控制台走 Type-C 接口上的芯片内置 USB-Serial-JTAG。

## 结果

| 供电电压 | 平均电流 |
|---|---:|
| 3.7 V | <取值> |
| 4.2 V | <取值> |

曲线：把该状态的 3.7 V 与 4.2 V 图片放到 `docs/power-graphs/<dir>/`，并登记到曲线索引中。

## 备注

- <已知限制或观察规则>
