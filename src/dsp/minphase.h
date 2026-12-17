/*
 * Minimum-phase FIR from a magnitude curve, for the tone capture: the homomorphic method (the real cepstrum) with
 * the real FFT of dsp/rfft.h at n = 2 (bins - 1) points (2048 for the 1025 bins of dsp/psd.h).
 *
 * log|H| -> the real cepstrum (the inverse FFT; the spectrum is real, so the response is even) -> folded onto the
 * positive quefrencies -> back to the frequency where e^it is the spectrum of the filter with that magnitude and
 * the least phase -> the causal impulse response, the first n_taps samples, their last 64 through a half Hann and
 * the peak scaled to 0.99.
 *
 * Main-loop code (not the audio interrupt): the caller owns the FFT's tables and the working space, as dsp/psd.h's
 * caller does; there is no allocation and no static state. Each transform here reads one buffer and writes the
 * other (dsp/rfft.h allows no aliasing), so besides the tables `mem` holds two n + 2 float slabs: the spectrum and
 * the sequence. MINPHASE_MEM_WORDS(bins) is the whole requirement.
 */
#pragma once

#include <stdint.h>
#include "dsp/rfft.h"

#define MINPHASE_TAPS 512                   /* the tone capture's FIR: 11.6 ms at 44.1 kHz */
#define MINPHASE_FADE 64                    /* samples in the half-Hann fade at the end of those taps */

/* Words (4 bytes) of `mem` minphase_fir needs at `bins`: the n-point FFT's tables and the two float slabs. */
#define MINPHASE_MEM_WORDS(bins) (RFFT_MEM_WORDS(2 * ((bins) - 1)) + 2 * (2 * ((bins) - 1) + 2))

/*
 * `mag[bins]` is the magnitude (linear, not dB) of bins 0..n/2 of an n = 2 (bins - 1) point spectrum; a magnitude
 * under -120 dB is taken as -120 dB (a null that log would take to -inf). Writes `taps[n_taps]`, n_taps <= n, as a
 * minimum-phase FIR of that shape: its last 64 samples (all of them, for a shorter FIR) go through a half Hann and
 * the peak of the impulse response ends at 0.99, so the overall gain is the caller's to set. 0, or -1 on bad
 * arguments (bins not a power of two plus one, no taps or more than n, too little memory).
 */
int minphase_fir(const float *mag, int bins, float *taps, int n_taps, uint32_t *mem, int mem_words);
