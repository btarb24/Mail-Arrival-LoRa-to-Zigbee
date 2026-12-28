idf_component_register(SRCS "main.c" "zb.c" "house.c" "wio.c" "cmac.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES nvs_flash esp_driver_uart esp_driver_gpio esp_driver_usb_serial_jtag esp_timer)
