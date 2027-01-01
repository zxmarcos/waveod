/*
 * A small add-on screen (128x64, one bit a pixel) for a box without one of its own: what plays, and while the box
 * is set up, everything needed to get in. Only draws; the board moves the picture to the screen.
 */
#pragma once

#include <stdint.h>

#define WV_OLED_W       128
#define WV_OLED_H       64
#define WV_OLED_BYTES   (WV_OLED_W * WV_OLED_H / 8)     /* eight rows a byte, as the controller keeps them */

/* state: wv_live_state's JSON, net: the network status JSON; either may be NULL. shift: 0..3, moves the picture a
   little so that the same pixels are not lit all the time. */
void wv_oled_draw(uint8_t fb[WV_OLED_BYTES], const char *state, const char *net, int shift);
