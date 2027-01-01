/*
 * What an idle pedal turns off (ui.c), apart so the host tests reach it.
 *
 * GLOBAL › POWER has three timers. Two count from the last control touched: SCREEN TIMEOUT (the backlight) and REST
 * (the backlight and the footswitch LEDs); the audio and the footswitches are never touched by them. The third,
 * STANDBY, waits for the pedal not to be in use either, and may mute it (ui.c).
 */
#pragma once

#include <stdint.h>

#define IDLE_SCREEN 1u                      /* the backlight off */
#define IDLE_LEDS   2u                      /* the footswitch LEDs off */

/* `ms`: since the last control; `standby_s`: the screen timeout, 0 = never; `sleep_min`: the sleep timer, 0 = off.
   Signed: a control stamped after `ms`'s clock was read gives a small negative time, not 49 days. */
static inline unsigned idle_off(int32_t ms, unsigned standby_s, unsigned sleep_min)
{
    unsigned off = 0;
    if (standby_s && ms >= (int32_t)standby_s * 1000)
        off |= IDLE_SCREEN;
    if (sleep_min && ms >= (int32_t)sleep_min * 60000)
        off |= IDLE_SCREEN | IDLE_LEDS;
    return off;
}

/* STANDBY (settings.standby_min): `quiet_ms` since the last control and since the pedal was last busy (ui/power.c). */
static inline int idle_standby(int32_t quiet_ms, unsigned standby_min)
{
    return standby_min && quiet_ms >= (int32_t)standby_min * 60000;
}

#define PEDAL_NOISE    64                   /* counts of 4095: about 3 % of a calibrated travel */
#define PEDAL_WAKE     0.2f                 /* of the calibrated travel: a move meant to wake STANDBY */

/* Whether an expression pedal's change counts as a control touched: `counts` of the converter, `travel` of the
   calibrated range. In STANDBY the pedal reads noisier (the light switching the LEDs: bursts of +-100 counts), which
   woke it again, so there only a clear move counts. */
static inline int idle_pedal_moved(int standby, int counts, float travel)
{
    if (standby)
        return travel > PEDAL_WAKE || travel < -PEDAL_WAKE;
    return counts > PEDAL_NOISE || counts < -PEDAL_NOISE;
}

#define BREATHE_MS   4000                   /* one breath */
#define BREATHE_LOW  48                     /* of 256: never quite off, and no slower than about 190 pulses a second */
#define BREATHE_HIGH 224

/* The standby light's brightness at `ms`, of 256: up and down once in BREATHE_MS, slow at the bottom (the eye). */
static inline unsigned breathe_level(uint32_t ms)
{
    uint32_t p = ms % BREATHE_MS, half = BREATHE_MS / 2;
    uint32_t x = (p < half ? p : BREATHE_MS - p) * 256 / half;      /* 0..256..0 */
    return BREATHE_LOW + (BREATHE_HIGH - BREATHE_LOW) * x * x / 65536;
}

/* The LEDs have no brightness, only on and off: called once a millisecond, on for `level` of 256 of the calls, spread
   out as evenly as it goes (`acc` carries the rest). */
static inline int breathe_on(unsigned level, uint16_t *acc)
{
    *acc = (uint16_t)(*acc + level);
    if (*acc < 256)
        return 0;
    *acc = (uint16_t)(*acc - 256);
    return 1;
}
