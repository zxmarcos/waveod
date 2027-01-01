idf_component_register(SRCS "board.c"
                       INCLUDE_DIRS "."
                       REQUIRES lvgl
                       PRIV_REQUIRES esp_driver_i2c esp_driver_gpio esp_lcd esp_timer)
