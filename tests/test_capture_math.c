/*
 * The tone capture's analysis on the PC: the Welch PSD (dsp/psd.h), the minimum-phase FIR (dsp/minphase.h), the log
 * sweep and the deconvolution (dsp/sweep.h, dsp/deconv.h), and the host programs that tools/check_tonecap.py drives
 * for the numpy reference.
 */
#include "dsp/deconv.h"
#include "dsp/eqmatch.h"
#include "dsp/minphase.h"
#include "dsp/psd.h"
#include "dsp/sweep.h"
#include "test.h"
#include <math.h>
#include <string.h>

#define RATE 44100.0f

static void test_psd(void)
{
    static uint32_t mem[RFFT_MEM_WORDS(PSD_N)];
    static struct psd p;                /* ~37 KB: static, not on the test's stack */
    float out[PSD_BINS];
    CHECK(psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N) - 1) != 0, "refuse less than the FFT's tables");
    CHECK(psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N)) == 0, "psd init");

    static float x[PSD_N * 4];
    for (int i = 0; i < PSD_N * 4; i++)
        x[i] = sinf(2 * 3.14159265f * 441.0f * i / 44100.0f);
    psd_reset(&p);
    CHECK(psd_windows(&p) == 0, "a reset instance has no windows");
    for (int i = 0; i < 4; i++)
        psd_push(&p, x + i * PSD_N, PSD_N);
    psd_power(&p, out);
    int peak = 0;
    for (int i = 1; i < PSD_BINS; i++)
        if (out[i] > out[peak])
            peak = i;
    float hz = peak * 44100.0f / PSD_N;
    CHECK(fabsf(hz - 441.0f) < 2 * 44100.0f / PSD_N, "peak at 441 Hz, got %.1f", hz);
    CHECK(psd_windows(&p) == 7, "50%% overlap: 7 windows from 4 blocks, got %d", psd_windows(&p));

    /* the same samples in ragged blocks: the same windows, the same power (the tail is kept between pushes) */
    static float out2[PSD_BINS];
    psd_reset(&p);
    for (int i = 0; i < PSD_N * 4; i += 100)
        psd_push(&p, x + i, i + 100 <= PSD_N * 4 ? 100 : PSD_N * 4 - i);
    psd_power(&p, out2);
    CHECK(psd_windows(&p) == 7 && memcmp(out, out2, sizeof out) == 0, "ragged pushes: %d windows, same power",
          psd_windows(&p));

    /* silence: no power anywhere (and a half window has not been analysed) */
    psd_reset(&p);
    for (int i = 0; i < PSD_N / 2; i++)
        x[i] = 0.0f;
    psd_push(&p, x, PSD_N / 2);
    CHECK(psd_windows(&p) == 0, "a partial window is not counted");
    psd_power(&p, out);
    int zero = 1;
    for (int i = 0; i < PSD_BINS; i++)
        zero &= out[i] == 0.0f;
    CHECK(zero, "no windows: every bin zero");
}

/* The response of a FIR at `hz`, in dB, evaluated on the n-point spectrum's grid. */
static float fir_db_at(const float *taps, int n_taps, float hz)
{
    double re = 0, im = 0;
    for (int i = 0; i < n_taps; i++) {
        double a = 2.0 * 3.14159265358979 * hz * (double)i / RATE;
        re += taps[i] * cos(a);
        im -= taps[i] * sin(a);
    }
    return (float)(10.0 * log10(re * re + im * im));
}

static void test_minphase(void)
{
    static uint32_t mem[MINPHASE_MEM_WORDS(PSD_BINS)];      /* ~30 KB: static, not on the test's stack */
    static float mag[PSD_BINS], fir[MINPHASE_TAPS];
    for (int i = 0; i < PSD_BINS; i++)
        mag[i] = 1.0f;
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS) - 1) != 0,
          "refuse less than the tables and the two slabs");
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0, "minphase");
    CHECK(fabsf(fir[0] - 0.99f) < 1e-3f, "unity at 0, got %.4f", fir[0]);
    float e = 0;
    for (int i = 1; i < MINPHASE_TAPS; i++)
        e += fir[i] * fir[i];
    CHECK(e < 1e-4f, "no tail, energy %.2g", e);

    /* a shelf of +6 dB above 2 kHz, over half an octave: the shape survives the peak normalisation (which sets the
       overall gain, not the curve), and the minimum phase puts the peak of the response at the first tap */
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N, oct = 0.0f;
        if (hz > 1.0f) {
            oct = (logf(hz / 2000.0f) + 0.25f) / 0.5f;
            oct = oct < 0 ? 0 : oct > 1 ? 1 : oct;
        }
        mag[k] = expf(6.0f * oct * 0.11512925f);           /* dB -> amplitude: ln(10) / 20 */
    }
    CHECK(minphase_fir(mag, PSD_BINS, fir, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0, "shelf");
    int peak = 0;
    for (int i = 1; i < MINPHASE_TAPS; i++)
        if (fabsf(fir[i]) > fabsf(fir[peak]))
            peak = i;
    CHECK(peak == 0, "minimum phase: the peak at the first tap, got %d", peak);
    float lo = fir_db_at(fir, MINPHASE_TAPS, 100.0f), hi = fir_db_at(fir, MINPHASE_TAPS, 10000.0f);
    CHECK(fabsf((hi - lo) - 6.0f) < 0.5f, "+6 dB above 2 kHz: %.2f dB", hi - lo);
}

#define TC_N 22050                         /* 0.5 s at 44.1 kHz */
#define TC_TAIL 128                        /* after the sweep: the system's response must be pushed to its end */

static void test_sweep(void)
{
    struct sweep s;
    sweep_init(&s, RATE, 20.0f, 20000.0f, 0.5f);
    CHECK(sweep_len(&s) == TC_N, "0.5 s at 44.1 kHz: %d samples", sweep_len(&s));
    CHECK(sweep_at(&s, 0) == 0.0f, "the sweep starts at phase 0, got %g", sweep_at(&s, 0));

    /* the frequency climbs: 1000 samples at 20 Hz do not complete a cycle, at ~19 kHz they cross ~430 times */
    int first = 0, last = 0, n = sweep_len(&s);
    for (int i = 1; i < 1000; i++)
        first += (sweep_at(&s, i - 1) < 0.0f) != (sweep_at(&s, i) < 0.0f);
    for (int i = n - 999; i < n; i++)
        last += (sweep_at(&s, i - 1) < 0.0f) != (sweep_at(&s, i) < 0.0f);
    CHECK(first <= 1, "20 Hz at the start: %d zero crossings in 1000 samples", first);
    CHECK(last > 400, "~19 kHz at the end: %d zero crossings in 1000 samples", last);

    /* the inverse is the sweep pre-emphasised by f(n) / f1: 1000x from its start to its end (60 dB over the
       sweep's log2(1000) octaves, +6 dB/octave). The factor is read where the sweep is loud, so the ratio of the
       two signals is the pre-emphasis. */
    int a = 0, b = n - 1;
    while (a < n - 1 && fabsf(sweep_at(&s, a)) < 0.9f)
        a++;
    while (b > 0 && fabsf(sweep_at(&s, b)) < 0.9f)
        b--;
    double ra = (double)sweep_inverse_at(&s, a) / (double)sweep_at(&s, a);
    double rb = (double)sweep_inverse_at(&s, b) / (double)sweep_at(&s, b);
    double want = pow(1000.0, (double)(b - a) / (double)n);
    CHECK(fabs(rb / ra - want) < 0.01 * want, "the pre-emphasis %+.1f dB over the sweep: %.0fx, want %.0fx",
          20.0 * log10(rb / ra), rb / ra, want);

    /* sweep_next walks the same samples and starts over */
    sweep_reset(&s);
    float worst = 0.0f;
    for (int i = 0; i < n; i++) {
        float v = sweep_next(&s);
        float e = fabsf(v - sweep_at(&s, i));
        if (e > worst)
            worst = e;
    }
    CHECK(worst < 1e-5f, "sweep_next tracks the closed form: %.1e", worst);
    CHECK(sweep_next(&s) == 0.0f, "past the end: silence");
    sweep_reset(&s);
    float first0 = sweep_next(&s), first1 = sweep_next(&s);
    CHECK(fabsf(first0 - sweep_at(&s, 0)) < 1e-6f && fabsf(first1 - sweep_at(&s, 1)) < 1e-6f,
          "a reset starts over: %g %g", first0, first1);

    /* outside the sweep the samples are zero (the inverse's pre-emphasis included: no uninitialized factor hides
       behind the product, which would make it NaN) */
    CHECK(sweep_at(&s, -1) == 0.0f && sweep_at(&s, n) == 0.0f && sweep_at(&s, n + 1000) == 0.0f,
          "the sweep outside its length: zero");
    CHECK(sweep_inverse_at(&s, -1) == 0.0f && sweep_inverse_at(&s, n) == 0.0f &&
          sweep_inverse_at(&s, n + 1000) == 0.0f, "the inverse outside its length: zero");
    CHECK(sweep_at(0, 0) == 0.0f && sweep_at(0, n) == 0.0f && sweep_inverse_at(0, 0) == 0.0f &&
          sweep_inverse_at(0, n) == 0.0f, "no instance: zero");

    /* arguments that cannot make a sweep */
    sweep_init(&s, RATE, 20000.0f, 20.0f, 0.5f);
    CHECK(sweep_len(&s) == 0, "f2 <= f1: no sweep");
    CHECK(sweep_next(&s) == 0.0f, "no sweep: silence");
    CHECK(sweep_len(0) == 0, "no instance: no sweep");
}

static float tcx[TC_N], tcy[TC_N + TC_TAIL], tcir[1024], tcir2[1024];
static uint32_t tcmem[DECONV_MEM_WORDS(1024)];
static struct deconv tcd;

/* y = x * h, h[0..nh) placed at lag `delay`, x being the sweep */
static void synth(const struct sweep *s, const float *h, int nh, int delay)
{
    int n = sweep_len(s);
    for (int i = 0; i < n + TC_TAIL; i++) {
        float v = 0.0f;
        for (int j = 0; j < nh; j++) {
            int k = i - delay - j;
            if (k >= 0 && k < n)
                v += tcx[k] * h[j];
        }
        tcy[i] = v;
    }
}

static void test_deconv(void)
{
    static const float h[8] = { 0.5f, 0.3f, 0.1f, -0.05f, 0.02f, -0.01f, 0.005f, -0.002f };
    struct sweep s;
    sweep_init(&s, RATE, 20.0f, 20000.0f, 0.5f);
    int n = sweep_len(&s);
    CHECK(n == TC_N, "the deconvolution test's sweep: %d samples", n);
    for (int i = 0; i < n; i++)
        tcx[i] = sweep_at(&s, i);

    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024) - 1) != 0, "refuse too little memory");
    struct sweep z;
    sweep_init(&z, RATE, 20000.0f, 20.0f, 0.5f);
    CHECK(deconv_init(&tcd, &z, 1024, tcmem, DECONV_MEM_WORDS(1024)) != 0, "refuse a sweep it cannot make");
    CHECK(deconv_init(&tcd, &s, 0, tcmem, DECONV_MEM_WORDS(1024)) != 0, "refuse no taps");
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "deconv init");

    /* the brief's system through the sweep: 8 taps, ragged pushes of the return */
    synth(&s, h, 8, 0);
    int off = 0;
    while (off < n + TC_TAIL) {
        int k = ((off / 1000) & 1) ? 777 : 100;
        if (k > n + TC_TAIL - off)
            k = n + TC_TAIL - off;
        deconv_push(&tcd, tcy + off, k);
        off += k;
    }
    int peak = -1;
    CHECK(deconv_result(&tcd, tcir, 1024, &peak) == 0, "result");
    CHECK(peak == 0, "the direct sound at lag 0, got %d", peak);
    for (int i = 0; i < 8; i++)
        CHECK(fabsf(tcir[peak + i] - h[i]) < 2e-3f, "tap %d: %+.4f, want %+.4f", i, tcir[peak + i], h[i]);
    float tail = 0.0f;
    for (int i = 64; i < 1024; i++) {
        float a = tcir[i] < 0.0f ? -tcir[i] : tcir[i];
        if (a > tail)
            tail = a;
    }
    CHECK(tail < 1e-4f, "no response after the taps: %.1e", tail);

    /* the same samples in one push: the same impulse response (the blocks are the deconvolution's, not the
       caller's) */
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "re-init");
    deconv_push(&tcd, tcy, n + TC_TAIL);
    CHECK(deconv_result(&tcd, tcir2, 1024, &peak) == 0 && memcmp(tcir, tcir2, sizeof tcir) == 0,
          "one push and ragged pushes: the same response");

    /* a cable: 12 samples of delay and a gain of 0.5, then a longer decaying system at the same delay */
    for (int i = 0; i < n + TC_TAIL; i++)
        tcy[i] = (i >= 12 && i - 12 < n) ? 0.5f * tcx[i - 12] : 0.0f;
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "init, cable");
    deconv_push(&tcd, tcy, n + TC_TAIL);
    CHECK(deconv_result(&tcd, tcir, 1024, &peak) == 0, "cable result");
    CHECK(peak == 12, "the cable's delay at 12, got %d", peak);
    CHECK(fabsf(tcir[peak] - 0.5f) < 2e-3f, "the cable's gain: %.5f, want 0.5", tcir[peak]);

    static float hh[64];
    for (int i = 0; i < 64; i++)
        hh[i] = 0.5f * powf(0.6f, (float)i);
    synth(&s, hh, 64, 12);
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "init, 64 taps");
    deconv_push(&tcd, tcy, n + TC_TAIL);
    CHECK(deconv_result(&tcd, tcir, 1024, &peak) == 0, "64-tap result");
    CHECK(peak == 12, "the 64-tap system's delay at 12, got %d", peak);
    float err = 0.0f;
    for (int i = 0; i < 64; i++) {
        float e = fabsf(tcir[12 + i] - hh[i]);
        if (e > err)
            err = e;
    }
    CHECK(err < 2e-3f, "the 64 taps: %.1e", err);

    /* silence: no response anywhere */
    for (int i = 0; i < n + TC_TAIL; i++)
        tcy[i] = 0.0f;
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "init, silence");
    deconv_push(&tcd, tcy, n + TC_TAIL);
    CHECK(deconv_result(&tcd, tcir, 1024, &peak) == 0 && peak == 0, "silence: a zero response");
    float loud = 0.0f;
    for (int i = 0; i < 1024; i++) {
        float a = tcir[i] < 0.0f ? -tcir[i] : tcir[i];
        if (a > loud)
            loud = a;
    }
    CHECK(loud == 0.0f, "silence: every tap zero, %.1e", loud);

    CHECK(deconv_result(&tcd, tcir, 2048, &peak) != 0, "refuse a longer response than init's");
    CHECK(deconv_result(0, tcir, 1024, &peak) != 0, "refuse a null instance");

    /* a capture that stopped before the sweep's end: no response */
    CHECK(deconv_init(&tcd, &s, 1024, tcmem, DECONV_MEM_WORDS(1024)) == 0, "init, short capture");
    deconv_push(&tcd, tcy, n / 2);
    CHECK(deconv_result(&tcd, tcir, 1024, &peak) != 0, "refuse a capture shorter than the sweep");
}

/* The EQ-match curve: T = S x 10^(6/10) above 2 kHz is +6 dB of correction there and 0 dB below, the limit, the
   band's taper, and the two take-quality measures (dsp/eqmatch.h). */
static void test_eqmatch(void)
{
    static float s[PSD_BINS], t[PSD_BINS], u[PSD_BINS], mag[PSD_BINS];
    const float six_db = 3.9810717f;                    /* 10^(6/10): a factor of four in power */

    /* the source: a gentle low-pass; the target: the same source with +6 dB (in power) from 2 kHz up */
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N;
        s[k] = 1.0f / (1.0f + (hz / 800.0f) * (hz / 800.0f));
        t[k] = s[k] * (hz >= 2000.0f ? six_db : 1.0f);
    }
    CHECK(eqmatch_curve(t, s, PSD_BINS, RATE, 0) != 0, "refuse no output");
    CHECK(eqmatch_curve(0, s, PSD_BINS, RATE, mag) != 0, "refuse no target");
    CHECK(eqmatch_curve(t, s, 1, RATE, mag) != 0, "refuse fewer than two bins");
    CHECK(eqmatch_curve(t, s, PSD_BINS, 0.0f, mag) != 0, "refuse a zero rate");
    CHECK(eqmatch_curve(t, s, PSD_BINS, RATE, mag) == 0, "the curve");

    float worst = 0.0f;
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N;
        float want = hz >= 3000.0f && hz <= 16000.0f ? 6.0f : hz >= 40.0f && hz <= 1000.0f ? 0.0f : mag[k];
        float e = fabsf(mag[k] - want);
        if (e > worst)
            worst = e;
    }
    CHECK(worst < 0.3f, "+6 dB above 2 kHz, 0 dB below: worst %.3f dB", worst);
    CHECK(mag[0] == 0.0f, "DC is 0 dB, got %.2f", mag[0]);
    CHECK(mag[PSD_BINS - 1] > 0.0f && mag[PSD_BINS - 1] < 2.0f,
          "the last bin is inside the 18 kHz taper: %.2f dB", mag[PSD_BINS - 1]);

    /* a 40 dB difference is limited to +24 dB; a silent source has no curve */
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N;
        u[k] = hz >= 5000.0f ? 1e4f : 1.0f;
    }
    CHECK(eqmatch_curve(u, t, PSD_BINS, RATE, mag) == 0, "the limited curve");
    CHECK(fabsf(mag[600] - 24.0f) < 0.05f, "the limit: %.2f dB, want 24", mag[600]);
    memset(u, 0, sizeof u);
    CHECK(eqmatch_curve(t, u, PSD_BINS, RATE, mag) == 0, "a silent source");
    int zero = 1;
    for (int k = 0; k < PSD_BINS; k++)
        zero &= mag[k] == 0.0f;
    CHECK(zero, "a silent source: 0 dB everywhere");

    /* coherence: T == S is 1; a common gain is still 1 (the level is the trim's business); the opposite tilt of
       the same source is a different shape; a silent band is no take */
    CHECK(fabsf(eqmatch_coherence(t, t, PSD_BINS, RATE) - 1.0f) < 1e-5f, "T == S: coherence 1, got %.5f",
          eqmatch_coherence(t, t, PSD_BINS, RATE));
    for (int k = 0; k < PSD_BINS; k++)
        u[k] = t[k] * 3.9810717f;
    CHECK(fabsf(eqmatch_coherence(u, t, PSD_BINS, RATE) - 1.0f) < 1e-4f, "a common gain: coherence 1, got %.5f",
          eqmatch_coherence(u, t, PSD_BINS, RATE));
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N;
        s[k] = hz > 0.0f ? sqrtf(1000.0f / hz) : 1.0f;      /* -3 dB/octave of power */
        u[k] = 1.0f / s[k];                                 /* +3 dB/octave: the opposite tilt */
    }
    CHECK(eqmatch_coherence(u, s, PSD_BINS, RATE) < 0.5f, "the opposite tilt: coherence %.3f, want < 0.5",
          eqmatch_coherence(u, s, PSD_BINS, RATE));
    memset(u, 0, sizeof u);
    CHECK(eqmatch_coherence(u, s, PSD_BINS, RATE) == 0.0f, "a silent band: no coherence");
    CHECK(eqmatch_coherence(0, s, PSD_BINS, RATE) == -1.0f, "refuse no target");

    /* stability: identical halves read 0; a factor of two of power (3.01 dB) in 1..2 kHz is worst there; 6 dB is
       worse still */
    for (int k = 0; k < PSD_BINS; k++)
        s[k] = 1.0f;
    CHECK(eqmatch_stability(s, s, PSD_BINS, RATE) == 0.0f, "identical halves: 0 dB");
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * RATE / (float)PSD_N;
        t[k] = hz >= 1000.0f && hz <= 2000.0f ? 2.0f : 1.0f;
    }
    float st3 = eqmatch_stability(t, s, PSD_BINS, RATE);
    CHECK(st3 > 3.0f && st3 < 3.1f, "3 dB in a band: %.3f dB, want just over 3", st3);
    for (int k = 0; k < PSD_BINS; k++)
        t[k] = t[k] > 1.0f ? 4.0f : 1.0f;
    CHECK(eqmatch_stability(t, s, PSD_BINS, RATE) > 3.0f, "6 dB in a band: %.2f dB, want > 3",
          eqmatch_stability(t, s, PSD_BINS, RATE));
    CHECK(eqmatch_stability(0, s, PSD_BINS, RATE) == -1.0f, "refuse no first half");
}

/* The simultaneous pair of the Stomp/Amp take: psd_push_cross's two windows and their cross-spectrum, and
   eqmatch_xcoherence's real coherence over the same windows. */
static uint32_t cross_noise(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return *s;
}

static void test_psd_cross(void)
{
    static uint32_t mem_t[RFFT_MEM_WORDS(PSD_N)], mem_s[RFFT_MEM_WORDS(PSD_N)];
    static struct psd t, s;                     /* ~37 KB each: static, not on the test's stack */
    static float cre[PSD_BINS], cim[PSD_BINS], tp[PSD_BINS], sp[PSD_BINS];
    static float x[PSD_N * 8], y[PSD_N * 8];
    const int n = PSD_N * 8;                    /* 15 complete windows */
    CHECK(psd_init(&t, mem_t, RFFT_MEM_WORDS(PSD_N)) == 0 &&
          psd_init(&s, mem_s, RFFT_MEM_WORDS(PSD_N)) == 0, "the pair's two analysers");
    for (int i = 0; i < n; i++) {
        x[i] = sinf(2.0f * 3.14159265f * 441.0f * (float)i / RATE);
        y[i] = x[i];
    }
    memset(cre, 0, sizeof cre);
    memset(cim, 0, sizeof cim);
    for (int i = 0; i < n; i += 64)
        psd_push_cross(&t, &s, x + i, y + i, 64, cre, cim);
    CHECK(psd_windows(&t) > 0 && psd_windows(&t) == psd_windows(&s), "the pair completes windows together");
    psd_power(&t, tp);
    psd_power(&s, sp);
    int w = psd_windows(&t);
    float coh = eqmatch_xcoherence(cre, cim, w, tp, sp, PSD_BINS, RATE);
    CHECK(fabsf(coh - 1.0f) < 1e-3f, "the same signal on both sides: real coherence %.6f, want 1", coh);
    float at = 441.0f * (float)PSD_N / RATE;    /* the tone's bin: the mean cross is the power there */
    int k = (int)(at + 0.5f);
    CHECK(fabsf(cre[k] / (float)w - tp[k]) < 0.02f * tp[k] && fabsf(cim[k]) < 0.02f * tp[k],
          "T == S: the cross is the power, %.6f vs %.6f", cre[k] / (float)w, tp[k]);

    /* a constant delay: every window's term takes the same phase, the coherence does not change */
    psd_reset(&t);
    psd_reset(&s);
    memset(cre, 0, sizeof cre);
    memset(cim, 0, sizeof cim);
    for (int i = 0; i < n; i++)
        y[i] = i >= 8 ? x[i - 8] : 0.0f;
    for (int i = 0; i < n; i += 64)
        psd_push_cross(&t, &s, x + i, y + i, 64, cre, cim);
    psd_power(&t, tp);
    psd_power(&s, sp);
    coh = eqmatch_xcoherence(cre, cim, psd_windows(&t), tp, sp, PSD_BINS, RATE);
    CHECK(fabsf(coh - 1.0f) < 1e-2f, "a constant delay: coherence %.6f, want 1", coh);

    /* two performances that are not the same event: about 1 / sqrt(windows) per bin */
    psd_reset(&t);
    psd_reset(&s);
    memset(cre, 0, sizeof cre);
    memset(cim, 0, sizeof cim);
    uint32_t s1 = 5, s2 = 9;
    for (int i = 0; i < n; i++) {
        x[i] = (float)(int32_t)cross_noise(&s1) * (1.0f / 2147483648.0f);
        y[i] = (float)(int32_t)cross_noise(&s2) * (1.0f / 2147483648.0f);
    }
    for (int i = 0; i < n; i += 64)
        psd_push_cross(&t, &s, x + i, y + i, 64, cre, cim);
    psd_power(&t, tp);
    psd_power(&s, sp);
    coh = eqmatch_xcoherence(cre, cim, psd_windows(&t), tp, sp, PSD_BINS, RATE);
    CHECK(coh < 0.5f, "two performances: coherence %.3f, want < 0.5 (1/sqrt(%d) = %.3f)", coh,
          psd_windows(&t), 1.0f / sqrtf((float)psd_windows(&t)));
    CHECK(eqmatch_xcoherence(cre, cim, 0, tp, sp, PSD_BINS, RATE) == 0.0f, "no windows: no coherence");
    memset(sp, 0, sizeof sp);
    CHECK(eqmatch_xcoherence(cre, cim, psd_windows(&t), tp, sp, PSD_BINS, RATE) == 0.0f,
          "a silent side: no coherence");
    CHECK(eqmatch_xcoherence(0, cim, 3, tp, sp, PSD_BINS, RATE) == -1.0f, "refuse no cross");
    CHECK(eqmatch_xcoherence(cre, cim, 3, tp, sp, PSD_BINS, 0.0f) == -1.0f, "refuse a zero rate");
}

void test_capture_math(void)
{
    test_psd();
    test_psd_cross();
    test_minphase();
    test_sweep();
    test_deconv();
    test_eqmatch();
}
/*
 * IN: float32 samples. OUT: float32 PSD_BINS, the mean power per bin (the incomplete window at the end of IN is
 * dropped, as the capture's last partial window is). tools/check_tonecap.py --psd generates IN and compares OUT.
 */
int psd_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static uint32_t mem[RFFT_MEM_WORDS(PSD_N)];
    static struct psd p;
    static float chunk[PSD_N], bins[PSD_BINS];
    if (psd_init(&p, mem, RFFT_MEM_WORDS(PSD_N)) != 0)
        return 1;
    size_t n;
    while ((n = fread(chunk, sizeof *chunk, PSD_N, in)) > 0)
        psd_push(&p, chunk, (int)n);
    psd_power(&p, bins);
    int ok = fwrite(bins, sizeof *bins, PSD_BINS, out) == PSD_BINS;
    fclose(in);
    fclose(out);
    return ok ? 0 : 1;
}

/*
 * IN: float32 PSD_BINS, the linear magnitude of bins 0..PSD_N/2. OUT: float32 MINPHASE_TAPS, the minimum-phase FIR
 * with the peak at 0.99. tools/check_tonecap.py --minphase generates IN and compares OUT.
 */
int minphase_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static uint32_t mem[MINPHASE_MEM_WORDS(PSD_BINS)];
    static float mag[PSD_BINS], taps[MINPHASE_TAPS];
    int ok = fread(mag, sizeof *mag, PSD_BINS, in) == PSD_BINS &&
             minphase_fir(mag, PSD_BINS, taps, MINPHASE_TAPS, mem, MINPHASE_MEM_WORDS(PSD_BINS)) == 0 &&
             fwrite(taps, sizeof *taps, MINPHASE_TAPS, out) == MINPHASE_TAPS;
    fclose(in);
    fclose(out);
    return ok ? 0 : 1;
}

/*
 * IN: two files, TARGET.bin and SOURCE.bin, each float32 PSD_BINS mean powers (dsp/psd.h). OUT: float32 PSD_BINS,
 * the EQ-match correction in dB (dsp/eqmatch.h). tools/check_tonecap.py --eq generates the pair and compares OUT.
 */
int eq_apply(const char *t_path, const char *s_path, const char *out_path)
{
    FILE *tf = fopen(t_path, "rb"), *sf = fopen(s_path, "rb"), *out = fopen(out_path, "wb");
    static float t[PSD_BINS], s[PSD_BINS], mag[PSD_BINS];
    int ok = tf && sf && out && fread(t, sizeof *t, PSD_BINS, tf) == PSD_BINS &&
             fread(s, sizeof *s, PSD_BINS, sf) == PSD_BINS &&
             eqmatch_curve(t, s, PSD_BINS, RATE, mag) == 0 &&
             fwrite(mag, sizeof *mag, PSD_BINS, out) == PSD_BINS;
    if (tf)
        fclose(tf);
    if (sf)
        fclose(sf);
    if (out)
        fclose(out);
    return ok ? 0 : 1;
}

/*
 * IN: float32 samples, the return of the 0.5 s sweep of dsp/sweep.h (20 Hz..20 kHz) through a system, from the
 * sweep's first sample. OUT: float32 IR_APPLY_TAPS, the deconvolution at lags 0..IR_APPLY_TAPS-1 (the direct sound
 * in it, and room for the reference's 1024-tap system behind its delay). tools/check_tonecap.py --ir generates IN
 * and compares OUT.
 */
#define IR_APPLY_TAPS 2048

int ir_apply(const char *in_path, const char *out_path)
{
    FILE *in = fopen(in_path, "rb"), *out = fopen(out_path, "wb");
    if (!in || !out)
        return 1;
    static uint32_t mem[DECONV_MEM_WORDS(IR_APPLY_TAPS)];
    static struct deconv d;
    static float chunk[DECONV_BLOCK], ir[IR_APPLY_TAPS];
    struct sweep s;
    sweep_init(&s, 44100.0f, 20.0f, 20000.0f, 0.5f);
    int ok = 0;
    if (deconv_init(&d, &s, IR_APPLY_TAPS, mem, DECONV_MEM_WORDS(IR_APPLY_TAPS)) == 0) {
        size_t n;
        int peak;
        while ((n = fread(chunk, sizeof *chunk, DECONV_BLOCK, in)) > 0)
            deconv_push(&d, chunk, (int)n);
        ok = deconv_result(&d, ir, IR_APPLY_TAPS, &peak) == 0 &&
             fwrite(ir, sizeof *ir, IR_APPLY_TAPS, out) == IR_APPLY_TAPS;
    }
    fclose(in);
    fclose(out);
    return ok ? 0 : 1;
}
