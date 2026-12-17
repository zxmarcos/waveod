/*
 * The tone capture's logarithmic sine sweep (the exponential sweep of Farina's method) and its inverse. The phase
 * is 2 pi f1 tau (e^(t / tau) - 1) with tau = seconds / ln(f2 / f1), so the instantaneous frequency f1 e^(t / tau)
 * runs from f1 to f2 over `seconds`. The inverse is the sweep with a +6 dB/octave pre-emphasis (its magnitude
 * follows f), which flattens the 1/sqrt(f) spectrum the sweep's own amplitude has.
 *
 * Every sample is a pure function of its index (`sweep_at`, `sweep_inverse_at`), so the interrupt can play the
 * sweep forward while the main loop regenerates any part of it for the deconvolution. `sweep_next` walks the phase
 * recurrence for the interrupt (the same samples, to about 1e-9 rad); `sweep_reset` starts it again. There is no
 * memory beyond the instance, no allocation and no state outside it.
 *
 * The phase arithmetic is in double: the phase reaches ~9e3 rad at 44.1 kHz over 0.5 s, where a float's 6e-8
 * relative error would be 5e-4 rad of phase noise. `sinf` sees the phase reduced to cycles in [0, 1), so its
 * float argument stays below 2 pi. The firmware's libm (board/qme200/libm.c) has no double exp or log, so the
 * frequency's per-sample factor and ln(f2 / f1) come from short double series here.
 */
#pragma once

#include <stdint.h>

struct sweep {
    float rate;                 /* samples per second */
    float f1, f2;               /* the sweep's ends, Hz */
    float seconds;              /* its duration */
    int len;                    /* samples: seconds * rate, rounded (0 when the arguments are unusable) */
    double tau;                 /* seconds / ln(f2 / f1): the e-folding of the instantaneous frequency */
    double step;                /* e^(1 / (rate tau)): the frequency's factor per sample */
    double cycle;               /* sweep_next's phase in cycles (0 at the first sample) */
    double dcycle;              /* the cycles the next sample advances by */
    int i;                      /* samples sweep_next has produced */
};

/* Set up a sweep of `seconds` at `rate` from f1 to f2. Arguments that cannot make one (a non-positive rate or
   duration, f2 <= f1, less than 16 samples) leave `len` 0: sweep_next returns silence and dsp/deconv refuses
   the instance. */
void sweep_init(struct sweep *s, float rate, float f1, float f2, float seconds);

/* The sweep's samples (0 when the arguments were unusable). */
int sweep_len(const struct sweep *s);

/* Sample `n` of the sweep (0 <= n < sweep_len), and of the inverse: the sweep pre-emphasised by f(n) / f1. The
   correlation of the return with the inverse is the deconvolution; as a filter it is applied time-reversed
   (Farina's inverse sweep). 0 outside the sweep. */
float sweep_at(const struct sweep *s, int n);
float sweep_inverse_at(const struct sweep *s, int n);

/* The next sample of the sweep (the interrupt's path), then 0 once the sweep has played out. */
float sweep_next(struct sweep *s);

/* Start the sweep over (the analytic samples do not need it). */
void sweep_reset(struct sweep *s);
