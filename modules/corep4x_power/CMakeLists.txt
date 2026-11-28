idf_component_register(SRCS "corep4x_power.cpp"
                            "corep4x_sleep_pins.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES corep4x_board
                                esp_driver_gpio
                                esp_hw_support
                                esp_hal_pmu
                                hal
                                driver
                                freertos)
