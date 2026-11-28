idf_component_register(SRCS "corep4x_board.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES M5PM1
                                M5IOE1
                                otool_esp_component
                                esp_lcd_st7102
                                esp_lcd_touch_cst3xx
                                esp_lcd_touch
                                esp_lcd
                                esp_driver_gpio
                                esp_driver_i2c
                                esp_hw_support
                                esp_hal_pmu
                                hal
                                driver
                                freertos)
