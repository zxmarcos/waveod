idf_component_register(SRCS "../headless/board.c"
                       INCLUDE_DIRS "../headless"
                       PRIV_INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c)
