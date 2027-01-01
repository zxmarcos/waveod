/*
 * A board without a screen: a light, an optional button, and the optional add-on screen.
 */
#pragma once

#include <stdint.h>

enum light { LIGHT_OFF, LIGHT_SEARCHING, LIGHT_READY, LIGHT_SETUP };

void board_init(void);
void board_light(enum light light);
int board_button(void);             /* its pin is tied to ground */

/*
 * The add-on screen: a 0.96" 128x64 OLED (SSD1306) on I2C, on the pins of pins.h. 1 = one answers; without it the
 * box works as before.
 */
int board_oled_start(void);
void board_oled_show(const uint8_t *fb);        /* 128 x 8 rows of bytes, as wv_oled_draw makes them */
