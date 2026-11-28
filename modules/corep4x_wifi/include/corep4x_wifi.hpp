/*
 * Wi-Fi component for the CoreP4X power project.
 *
 * The public API is declared in corep4x_board.hpp, next to the rest of the
 * frozen module interface:
 *
 *   esp_err_t corep4x_wifi_begin();
 *   esp_err_t corep4x_wifi_connect(const char* ssid, const char* pass, uint32_t timeout_ms);
 *   esp_err_t corep4x_wifi_scan_once(uint16_t* ap_count);
 *
 * The implementation lives in modules/corep4x_wifi so that projects which do
 * not use Wi-Fi never link esp-hosted. A project that calls these functions
 * must therefore add `corep4x_wifi` to its component REQUIRES.
 */
#pragma once

#include "corep4x_board.hpp"
