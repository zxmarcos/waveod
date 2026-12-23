#include "dsp/minphase.h"
#include "dsp/fmath.h"
#include "platform/sdram_code.h"                 /* last: main-loop code, SDRAM (dsp/rfft.c stays in the ITCM) */

#define PI_F 3.14159265f
#define MAG_FLOOR 1e-6f                          /* -120 dB: log of a null would take the cepstrum to -inf */

int minphase_fir(const float *mag, int bins, float *taps, int n_taps, uint32_t *mem, int mem_words)
{
    if (!mag || !taps || !mem || bins < 5)
        return -1;
    int n = 2 * (bins - 1);
    if (n_taps < 1 || n_taps > n || mem_words < MINPHASE_MEM_WORDS(bins))
        return -1;
    struct rfft fft;
    if (rfft_init(&fft, n, mem) != 0)             /* not a power of two in range */
        return -1;
    float *re = (float *)(mem + RFFT_MEM_WORDS(n)); /* the spectrum: n/2 + 1 bins, interleaved */
    float *x = re + (n + 2);                        /* a sequence, n samples */

    /* log|H| per bin, the imaginary part zero: a real spectrum, so its inverse (the real cepstrum) is even */
    for (int k = 0; k < bins; k++) {
        float m = mag[k];
        re[2 * k] = logf(m > MAG_FLOOR ? m : MAG_FLOOR);
        re[2 * k + 1] = 0.0f;
    }
    /* the real cepstrum, folded onto the positive quefrencies: 0 and n/2 once, 1..n/2 - 1 twice, the rest zero */
    rfft_inverse(&fft, re, x);
    for (int i = 1; i < n / 2; i++)
        x[i] *= 2.0f;
    for (int i = n / 2 + 1; i < n; i++)
        x[i] = 0.0f;
    /* back to the frequency: the complex log spectrum of the minimum-phase filter, whose e^it is its spectrum */
    rfft_forward(&fft, x, re);
    for (int k = 0; k < bins; k++) {
        float g = expf(re[2 * k]), ph = re[2 * k + 1];
        re[2 * k] = g * cosf(ph);
        re[2 * k + 1] = g * sinf(ph);
    }
    re[1] = 0.0f;                                 /* Hermitian: DC and Nyquist are real */
    re[2 * (bins - 1) + 1] = 0.0f;
    /* the causal impulse response: the first n_taps samples, the last MINPHASE_FADE (or all) through a half Hann,
       the peak at 0.99 */
    rfft_inverse(&fft, re, x);
    int fade = n_taps < MINPHASE_FADE ? n_taps : MINPHASE_FADE;
    float peak = 0.0f;
    for (int i = 0; i < n_taps; i++) {
        float v = x[i];
        if (i >= n_taps - fade)
            v *= 0.5f + 0.5f * cosf(PI_F * (float)(i - (n_taps - fade)) / (float)fade);
        taps[i] = v;
        float a = v < 0 ? -v : v;
        if (a > peak)
            peak = a;
    }
    if (peak <= 0.0f)                             /* an all-zero curve has nothing to scale */
        return -1;
    float s = 0.99f / peak;
    for (int i = 0; i < n_taps; i++)
        taps[i] *= s;
    return 0;
}
