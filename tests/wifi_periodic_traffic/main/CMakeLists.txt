idf_component_register(SRCS "main.cpp"
                       INCLUDE_DIRS "."
                       REQUIRES test_support corep4x_board corep4x_power corep4x_wifi esp_wifi esp_netif lwip)
