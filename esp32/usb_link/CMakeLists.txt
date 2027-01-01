idf_component_register(SRCS "wv_usb.c"
                       INCLUDE_DIRS "."
                       REQUIRES core
                       PRIV_REQUIRES usb esp_timer esp_ringbuf)
