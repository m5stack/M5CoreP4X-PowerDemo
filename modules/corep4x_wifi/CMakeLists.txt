idf_component_register(SRCS "corep4x_wifi.cpp"
                       INCLUDE_DIRS "include"
                       REQUIRES corep4x_board
                                esp_wifi
                                esp_wifi_remote
                                esp-hosted-mcu
                                esp_netif
                                nvs_flash
                                esp_event
                                esp_driver_gpio
                                freertos
                                log)
