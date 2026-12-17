/*
 * Welch power spectral density of a signal, for the tone capture's analysis: windows of PSD_N samples through a Hann
 * window with 50% overlap, a real FFT of each, and the mean of |X|^2 per bin over the windows.
 *
 * Main-loop code (not the audio interrupt): the caller owns the instance and the FFT's tables, as dsp/rfft.h's
 * callers do; there is no allocation and no static state. The signal is pushed in blocks as it arrives, so a capture
 * of any length is analysed without buffering it whole.
 */
#pragma once

#include "dsp/rfft.h"

#define PSD_N    2048                       /* points: 21.5 Hz bins at 44.1 kHz, a 46 ms window */
#define PSD_BINS (PSD_N / 2 + 1)

struct psd {
    struct rfft fft;                        /* the tables in the caller's mem */
    float win[PSD_N];                       /* Hann */
    float buf[PSD_N];                       /* the raw samples of the window being filled */
    float x[PSD_N];                         /* buf through win */
    float re[PSD_N + 2];                    /* the spectrum of x */
    float acc[PSD_BINS];                    /* the sum of |X|^2 over the complete windows */
    int fill;                               /* samples in buf: PSD_N processes a window */
    int windows;                            /* complete windows so far (the mean's denominator) */
};

/* Set up on `mem` (RFFT_MEM_WORDS(PSD_N) words, the caller's), then reset. 0, or -1 on bad arguments. */
int psd_init(struct psd *p, const uint32_t *mem, int mem_words);

/* Forget the signal: no windows and the accumulators at zero (the tables and the window stay). */
void psd_reset(struct psd *p);

/* Add `frames` samples. Once PSD_N are gathered the window is analysed and its second half kept as the next
   window's start (50% overlap); whichever samples do not complete a window stay for the next call. */
void psd_push(struct psd *p, const float *x, int frames);

/* The mean power per bin, out[PSD_BINS] (all zero before the first complete window). The scale is the windowed
   FFT's: a sine of amplitude A reads A^2 sum(w)^2 / 4 at its bin, not A^2. */
void psd_power(const struct psd *p, float *out);

/* The complete windows so far (psd_power's denominator). */
int psd_windows(const struct psd *p);

/* --- the simultaneous pair (the tone capture's Stomp and Amp modes) ---

   Two analysers in lockstep plus their cross-spectrum: `xt` and `xs` are the same block of two signals (the source
   slot's output and the FX return), and every completed window adds one term T conj(S) to `cre` / `cim` beside each
   analyser's |X|^2, where T and S are that window's spectra. `cre`/`cim` are the caller's PSD_BINS accumulators,
   zeroed before the take.

   The two analysers must be reset together and receive the same samples in the same calls (this is the only push
   either may see), so their sample windows — and their `windows` counts — coincide; a call with the two out of
   step does nothing. The mean cross-spectrum is cre[k] / psd_windows(t), and the magnitude coherence per bin from
   the same windows is

       c(f) = |sum T conj(S)| / sqrt(sum |T|^2 sum |S|^2) = |cre[k] + i cim[k]| / (windows sqrt(t[k] s[k]))

   with t[k], s[k] the mean powers psd_power returns (dsp/eqmatch.h's eqmatch_xcoherence does that division and
   the band's mean). A constant delay between the signals multiplies every window's term by the same e^(-i w d), so
   the sum's magnitude ignores its phase - but only while the lag is small against the 2048-sample window: the Hann
   taper stays fixed while the content slides, so the delayed signal is weighted differently at the window's edges.
   Measured with this pairing: magnitude coherence 0.976 at a 124-sample lag, 0.903 at 256, 0.665 at 512, under the
   0.5 gate from about 1024. The pedal's documented loop (the buffers' 124 samples plus the converters) is in that
   safe range; a longer lag is not realigned either, so the take fails the gate and the wizard asks for another
   (engine/capture.c). */
void psd_push_cross(struct psd *t, struct psd *s, const float *xt, const float *xs, int frames,
                    float *cre, float *cim);
