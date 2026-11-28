idf_component_register(SRCS "test_support.c"
                       INCLUDE_DIRS "include"
                       REQUIRES log freertos esp_driver_gpio esp_driver_uart)

# The USB-Serial-JTAG console only exists on some targets and is only needed
# when the console is handed back.
idf_component_optional_requires(PRIVATE esp_driver_usb_serial_jtag esp_hal_usb esp_hw_support vfs)
