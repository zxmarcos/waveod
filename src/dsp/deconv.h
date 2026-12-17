/*
 * The tone capture's deconvolution: the return is correlated with the analytic inverse sweep (dsp/sweep.h) in
 * blocks of DECONV_BLOCK samples, and the correlation is divided by the kernel the sweep itself correlates with
 * that inverse. The quotient is the transfer function, i.e. the impulse response, free of the inverse's amplitude
 * approximation (the time-reversed pre-emphasised sweep approximates 1 / X only to about -20 dB of sidelobes;
 * dividing by the kernel the same approximation leaves behind removes them exactly).
 *
 * Each block of the return is transformed, multiplied by the conjugate of the inverse sweep's spectrum and added
 * to the correlation's spectrum (the block offsets are multiples of the transform's length, so the blocks add
 * without a phase): the correlation is accumulated as a spectrum, and no sample of the return is kept, whatever
 * the capture's length. The kernel (the sweep against the same inverse) is accumulated the same way once, at
 * init. Both are the transfer function sampled on the DECONV_BLOCK bins of the block's own grid, so the impulse
 * response is their inverse transform: the window is DECONV_BLOCK samples, and a response longer than the window
 * wraps onto its start (before the direct sound, which is where the capture's pre-roll would be).
 *
 * Main-loop code (not the audio interrupt): the caller owns the instance and `mem`; there is no allocation and no
 * static state. The return must be pushed from the sweep's first sample (the pre-roll of silence dropped): its
 * lags are the sweep's, so the direct sound lands at the round trip's delay.
 */
#pragma once

#include <stdint.h>
#include "dsp/rfft.h"
#include "dsp/sweep.h"

#define DECONV_BLOCK 4096                       /* the FFT's length, the response's window */
#define DECONV_BINS  (DECONV_BLOCK / 2 + 1)

/* Words (4 bytes) of `mem` deconv_init needs: the DECONV_BLOCK-point FFT's tables and the five float slabs (the
   block, its spectrum, the correlation, the kernel, the inverse's spectrum). The window is DECONV_BLOCK whatever
   `taps` is (taps <= DECONV_BLOCK), so this does not depend on it; the parameter keeps the call sites readable. */
#define DECONV_MEM_WORDS(taps) (RFFT_MEM_WORDS(DECONV_BLOCK) + 4 * (DECONV_BLOCK + 2) + (DECONV_BLOCK))

struct deconv {
    struct rfft fft;                /* the tables in the caller's mem */
    int taps;                       /* the longest impulse response deconv_result will be asked for */
    float *blk;                     /* DECONV_BLOCK: the block being transformed (then the response) */
    float *spec;                    /* DECONV_BINS * 2: its spectrum */
    float *corr;                    /* DECONV_BINS * 2: the correlation's spectrum */
    float *kern;                    /* DECONV_BINS * 2: the kernel's spectrum */
    float *inv;                     /* DECONV_BINS * 2: the inverse sweep's spectrum */
    float kmax2;                    /* the largest |kern|^2 (the floor the division is kept above) */
    int len;                        /* the sweep's length: a shorter capture has no response */
    int got;                        /* samples pushed */
    int fill;                       /* samples in blk */
};

/* Set up on `mem` (DECONV_MEM_WORDS(taps) words, the caller's) for the sweep `s` that was played, taps being the
   longest response deconv_result will be asked for (1..DECONV_BLOCK). The sweep's kernel is accumulated here: it
   walks the whole sweep, which costs a few milliseconds. 0, or -1 on bad arguments. */
int deconv_init(struct deconv *d, const struct sweep *s, int taps, const uint32_t *mem, int words);

/* Add `frames` samples of the return, from the sweep's first sample on, and on through the response (a cable's or
   a cabinet's tail; a capture that ends with the sweep loses the tail). Blocks of DECONV_BLOCK are transformed as
   they fill; whatever does not complete one stays for the next call. */
void deconv_push(struct deconv *d, const float *ret, int frames);

/* The impulse response: ir[taps] = the deconvolution at lags 0..taps-1 (taps <= deconv_init's, in samples), and
   peak (when not null) = the lag of the direct sound in it, the largest |ir|. The last partial block is completed
   with zeros first, so a capture need not end on a block boundary. The accumulations are consumed (the next
   capture starts at deconv_init). 0, or -1 on bad arguments or too few samples for the whole sweep. */
int deconv_result(struct deconv *d, float *ir, int taps, int *peak);
