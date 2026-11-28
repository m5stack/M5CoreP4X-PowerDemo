/*
 * Power-state transitions for the CoreP4X power project.
 *
 * Ported from M5CoreP4X-UserDemo @ cd1e1bd0:
 *   components/m5_corep4_component/m5_corep4_component.cpp:1089-1501
 * The `:line` comments in the implementation mark the reference block of every
 * step. See docs-internal/sleep-sequence.md in the workspace for the full
 * step-by-step mapping table.
 */
#pragma once

#include <cstdint>

#include "esp_err.h"

#include "corep4x_board.hpp"

enum corep4x_rtc_mode {
    COREP4X_RTC_NONE = 0,
    COREP4X_RTC_TIMER,
    COREP4X_RTC_ALARM,
};

struct corep4x_wake_cfg {
    corep4x_rtc_mode rtc = COREP4X_RTC_NONE;
    uint32_t rtc_seconds = 0;
    bool touch           = false;
    bool imu             = false;
    int imu_odr_hz       = 0;
};

/* Which chip's pin table corep4x_sleep_pins_apply() parks. The groups are
 * separate because the P4 pads must be parked after the I2C lines are released
 * (corep4x_enter_deep_sleep) while M5IOE1/M5PM1 are programmed over I2C and
 * therefore have to happen before it (corep4x_prepare_sleep). */
enum corep4x_sleep_pin_group : uint32_t {
    COREP4X_SLEEP_PIN_GROUP_NONE = 0,
    COREP4X_SLEEP_PIN_GROUP_P4   = 1u << 0,
    COREP4X_SLEEP_PIN_GROUP_IOE  = 1u << 1,
    COREP4X_SLEEP_PIN_GROUP_PM1  = 1u << 2,
    /* The six always-connected P4 pads (IR RX/TX, Grove I2C, internal I2C).
     * Separate from the P4 group because the rest of the P4 table was measured
     * at +44.2 uA while these six still need a defined level. */
    COREP4X_SLEEP_PIN_GROUP_P4_MISC = 1u << 3,
    COREP4X_SLEEP_PIN_GROUP_ALL     = COREP4X_SLEEP_PIN_GROUP_P4 | COREP4X_SLEEP_PIN_GROUP_IOE |
                                  COREP4X_SLEEP_PIN_GROUP_PM1 | COREP4X_SLEEP_PIN_GROUP_P4_MISC,
};

/* Give every pad of the selected groups a defined level for deep sleep.
 *
 * Table driven (modules/corep4x_power/corep4x_sleep_pins.cpp): one row per pad
 * with the board bias behind its level. Rows are driven with the board bias,
 * parked as input plus a pull where a resistor already fixes the node, and the
 * wake inputs (P4 GPIO0, P4 GPIO1 when touch wake is armed, PM1 GPIO0 when IMU
 * wake is armed, PM1 GPIO4 when an RTC wake is armed) are never touched.
 *
 * P4 rows write the output latch first, switch the direction, read the pad back
 * and latch it with gpio_hold_en(); LP-domain pads additionally get
 * rtc_gpio_hold_en(). IOE rows measure the board bias first (input, no internal
 * pull, two reads), log it, then drive/pull towards it and read back. Every
 * disagreement between the measured bias and the target is logged as WARN.
 *
 * Callers: corep4x_prepare_sleep() for IOE|PM1 (rails off, I2C still up),
 * corep4x_enter_deep_sleep() for P4 and then P4_MISC (after the I2C release;
 * P4_MISC re-asserts the internal-I2C pull-ups that gpio_high_z() dropped). */
esp_err_t corep4x_sleep_pins_apply(const corep4x_wake_cfg &cfg, uint32_t groups);

/* Quiesce every peripheral before entering a low-power state.
 * Order follows sleep_before_work (m5_corep4_component.cpp:1215-1501). */
esp_err_t corep4x_prepare_sleep(const corep4x_wake_cfg &cfg);

/* Arm the wake sources, hold the reset lines and call esp_deep_sleep_start().
 * Order follows enter_deep_sleep (m5_corep4_component.cpp:1089-1213). */
[[noreturn]] void corep4x_enter_deep_sleep(const corep4x_wake_cfg &cfg);

/* Arm the wake sources and power the board down through M5PM1. */
[[noreturn]] void corep4x_shutdown(bool ldo_hold, const corep4x_wake_cfg &cfg);

/* Print the PM1 LDO enable/hold state of the current boot. `when` names the
 * call site in the log line, e.g. "pre-contract". Only reads registers. */
void corep4x_ldo_hold_report(const char *when);

/* Print `WAKE_EVENT cause=... ext1_mask=0x..` for the current boot. */
void corep4x_log_wake_cause();
