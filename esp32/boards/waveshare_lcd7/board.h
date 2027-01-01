/*
 * Waveshare ESP32-S3-Touch-LCD-7: the CH422G expander, the 800x480 RGB panel and the GT911 touch controller.
 */
#pragma once

#include "lvgl.h"
#include <stddef.h>
#include <stdint.h>

/* the expander first: the native port wired to USB, not CAN, and the touch controller reset */
void board_init(void);
/* LVGL, the panel and the touch; call the three functions below from one task only */
void board_display_init(void);
void board_backlight(int on);
/* runs on each piece of the picture before it goes to the panel; may change it */
void board_filter(void (*filter)(uint16_t *rgb565, size_t n));
