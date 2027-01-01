/*
 * Brightness and warmth, applied to the pixels on their way to the panel. The board's backlight only switches on
 * and off, so this is what dims: it saves no power.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define PICTURE_WARMTHS 4

/* brightness in percent (20..100), warmth 0 (none) .. 3 */
void picture_set(int brightness, int warmth);
void picture_apply(uint16_t *rgb565, size_t n);
