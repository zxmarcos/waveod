#include "dsp/psd.h"
#include "dsp/fmath.h"
#include <string.h>
#include "platform/sdram_code.h"           /* last: main-loop code, SDRAM (dsp/rfft.c stays in the ITCM) */

#define HOP     (PSD_N / 2)                 /* 50% overlap */
#define TWO_PI_F 6.283185307f

int psd_init(struct psd *p, const uint32_t *mem, int mem_words)
{
    if (!p || !mem || mem_words < RFFT_MEM_WORDS(PSD_N))
        return -1;
    /* the tables are written once here and read after: the const tells the caller the memory is its own */
    if (rfft_init(&p->fft, PSD_N, (uint32_t *)mem) != 0)
        return -1;
    for (int i = 0; i < PSD_N; i++)
        p->win[i] = 0.5f - 0.5f * cosf(TWO_PI_F * (float)i / (float)PSD_N);
    psd_reset(p);
    return 0;
}

void psd_reset(struct psd *p)
{
    p->fill = p->windows = 0;
    for (int k = 0; k < PSD_BINS; k++)
        p->acc[k] = 0.0f;
}

/* One complete window's spectrum: buf through win, the real FFT into re (the instance's own slabs). */
static void spectrum(struct psd *p)
{
    for (int i = 0; i < PSD_N; i++)
        p->x[i] = p->buf[i] * p->win[i];
    rfft_forward(&p->fft, p->x, p->re);
}

/* The window's |X|^2 into the accumulator. */
static void add_power(struct psd *p)
{
    for (int k = 0; k < PSD_BINS; k++)
        p->acc[k] += p->re[2 * k] * p->re[2 * k] + p->re[2 * k + 1] * p->re[2 * k + 1];
}

/* The second half of the window starts the next one (50% overlap) */
static void advance(struct psd *p)
{
    memmove(p->buf, p->buf + PSD_N - HOP, HOP * sizeof *p->buf);
    p->fill = HOP;
    p->windows++;
}

/* One complete window: Hann, real FFT, |X|^2 into the accumulator; the second half starts the next window */
static void analyse(struct psd *p)
{
    spectrum(p);
    add_power(p);
    advance(p);
}

void psd_push(struct psd *p, const float *x, int frames)
{
    while (frames > 0) {
        int n = PSD_N - p->fill;
        if (n > frames)
            n = frames;
        memcpy(p->buf + p->fill, x, (size_t)n * sizeof *x);
        p->fill += n;
        x += n;
        frames -= n;
        if (p->fill == PSD_N)
            analyse(p);
    }
}

void psd_power(const struct psd *p, float *out)
{
    float s = p->windows ? 1.0f / (float)p->windows : 0.0f;
    for (int k = 0; k < PSD_BINS; k++)
        out[k] = p->acc[k] * s;
}

int psd_windows(const struct psd *p)
{
    return p->windows;
}

void psd_push_cross(struct psd *t, struct psd *s, const float *xt, const float *xs, int frames, float *cre,
                    float *cim)
{
    if (!t || !s || !xt || !xs || !cre || !cim || frames < 0 || t->fill != s->fill)
        return;
    while (frames > 0) {
        int n = PSD_N - t->fill;
        if (n > frames)
            n = frames;
        memcpy(t->buf + t->fill, xt, (size_t)n * sizeof *xt);
        memcpy(s->buf + s->fill, xs, (size_t)n * sizeof *xs);
        t->fill += n;
        s->fill += n;
        xt += n;
        xs += n;
        frames -= n;
        if (t->fill == PSD_N) {
            spectrum(t);
            spectrum(s);
            add_power(t);
            add_power(s);
            for (int k = 0; k < PSD_BINS; k++) {
                const float tr = t->re[2 * k], ti = t->re[2 * k + 1];
                const float sr = s->re[2 * k], si = s->re[2 * k + 1];
                cre[k] += tr * sr + ti * si;    /* T conj(S) = (tr + i ti)(sr - i si) */
                cim[k] += ti * sr - tr * si;
            }
            advance(t);
            advance(s);
        }
    }
}
