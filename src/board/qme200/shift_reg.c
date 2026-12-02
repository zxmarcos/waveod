/*
 * Button / LED shift register chain, bit-banged like the original (QME-200 FUN_00035750, QME-100 FUN_00011634):
 * clock GPIO1[0], data out GPIO1[1], data in GPIO1[2]; parallel load and output latch GPIO2[23] / GPIO2[24] on the
 * QME-200 (4 bytes out, 4 in), GPIO3[4] / GPIO3[5] on the QME-100 (8 bytes out: its first 4 clocked bytes in are
 * the buttons, the rest of what comes in is not read).
 */
#include "board/qme200/board.h"
#include "board/qme200/regs.h"
#include "platform/time.h"

/* Outputs (LEDs, analog switches). Starts at the boot state; audio.c switches to the running state. */
#if WAVEOD_QME100
#define LOAD_GPIO GPIO3
#define LOAD_PIN 4
#define LATCH_GPIO GPIO3
#define LATCH_PIN 5
#else
#define LOAD_GPIO GPIO2
#define LOAD_PIN 23
#define LATCH_GPIO GPIO2
#define LATCH_PIN 24
#endif

uint8_t shift_reg_out[SHIFT_OUT];

void shift_reg_xfer(const uint8_t out[SHIFT_OUT], uint8_t in[SHIFT_IN])
{
    gpio_write(LOAD_GPIO, LOAD_PIN, 0);
    time_delay_us(1);
    gpio_write(LOAD_GPIO, LOAD_PIN, 1);
    time_delay_us(1);
    for (int i = 0; i < SHIFT_OUT; i++) {
        uint8_t r = 0;
        for (int k = 7; k >= 0; k--) {
            gpio_write(GPIO1, 1, (out[i] >> k) & 1);
            time_delay_us(1);
            r |= (uint8_t)(((R32(GPIO1) >> 2) & 1u) << k);  /* DR reads the pad of an input pin */
            gpio_write(GPIO1, 0, 1);
            time_delay_us(1);
            gpio_write(GPIO1, 0, 0);
            time_delay_us(1);
        }
        if (in && i < SHIFT_IN)
            in[i] = r;
    }
    gpio_write(LATCH_GPIO, LATCH_PIN, 1);
    time_delay_us(1);
    gpio_write(LATCH_GPIO, LATCH_PIN, 0);
}
