/*
 * Test support helpers.
 *
 * This component provides three things:
 *   1. an optional start-up delay (CONFIG_TEST_SUPPORT_BOOT_DELAY_MS);
 *   2. the state contract line `STATE_ENTERED mode=<id>`;
 *   3. an optional console hand-back (CONFIG_TEST_SUPPORT_RELEASE_CONSOLE) and
 *      an optional observation window (CONFIG_TEST_SUPPORT_SLEEP_HOLD_MS).
 *
 * Both console options default to "off": a plain repository build behaves like
 * a normal firmware and keeps its console.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Wait CONFIG_TEST_SUPPORT_BOOT_DELAY_MS before anything else happens.
 *
 * Call this as the first statement of app_main(). With the default of 0 it is
 * a no-op.
 */
void test_support_boot_delay(void);

/**
 * @brief Report a fatal start-up failure and stop forever.
 *
 * Prints one line `TEST_FAIL detail=<detail>` and then blocks. Intended for
 * board bring-up failures where continuing would produce misleading results.
 *
 * @param detail short reason, may be NULL
 */
void test_support_fail(const char *detail);

/**
 * @brief Print the last line of the state contract and finish the transition.
 *
 * Order is fixed: print `STATE_ENTERED mode=<test_id>`, flush, wait for
 * CONFIG_TEST_SUPPORT_SLEEP_HOLD_MS, then release the console when
 * CONFIG_TEST_SUPPORT_RELEASE_CONSOLE is enabled.
 *
 * @param test_id identifier that matches the tests/<dir> directory name
 */
void test_support_state_entered(const char *test_id);

#ifdef __cplusplus
}
#endif
