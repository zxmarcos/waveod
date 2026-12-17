#include "dsp/deconv.h"
#include "platform/sdram_code.h"     /* last: main-loop code, SDRAM (sweep.c and rfft.c stay in the ITCM) */

#define KERN_FLOOR 1e-4f                        /* |kern| under -40 dB of its peak: the sweep did not excite it */

/* Y times the conjugate of the inverse's spectrum, added to the correlation: the block's share of the correlation
   with the inverse sweep, in the frequency domain (the blocks' offsets are multiples of the transform's length, so
   their spectra add as they are). */
static void add_block(struct deconv *d)
{
    rfft_forward(&d->fft, d->blk, d->spec);
    for (int k = 0; k < DECONV_BINS; k++) {
        float yr = d->spec[2 * k], yi = d->spec[2 * k + 1];
        float xr = d->inv[2 * k], xi = d->inv[2 * k + 1];
        d->corr[2 * k] += yr * xr + yi * xi;
        d->corr[2 * k + 1] += yi * xr - yr * xi;
    }
}

int deconv_init(struct deconv *d, const struct sweep *s, int taps, const uint32_t *mem, int words)
{
    if (!d || !s || s->len <= 0 || taps < 1 || taps > DECONV_BLOCK || !mem || words < DECONV_MEM_WORDS(taps))
        return -1;
    /* the tables are written once here and read after: the const tells the caller the memory is its own */
    if (rfft_init(&d->fft, DECONV_BLOCK, (uint32_t *)mem) != 0)
        return -1;
    float *p = (float *)(mem + RFFT_MEM_WORDS(DECONV_BLOCK));
    d->blk = p;
    p += DECONV_BLOCK;
    d->spec = p;
    p += DECONV_BLOCK + 2;
    d->corr = p;
    p += DECONV_BLOCK + 2;
    d->kern = p;
    p += DECONV_BLOCK + 2;
    d->inv = p;
    d->taps = taps;
    d->len = s->len;
    d->got = 0;
    d->fill = 0;
    d->kmax2 = 0.0f;

    /* the sweep's spectrum (kern, a scratch until the kernel is done) and the inverse's (inv), block by block: the
       blocks' offsets are multiples of the transform's length, so their spectra add as they are. The samples come
       from the same recurrence the interrupt plays, and the inverse is the same block pre-emphasised by f(n) / f1
       (g here, what sweep_inverse_at returns), so the whole sweep costs a few milliseconds. */
    for (int i = 0; i < 2 * DECONV_BINS; i++)
        d->kern[i] = d->inv[i] = 0.0f;
    struct sweep w = *s;
    double g = 1.0;
    sweep_reset(&w);
    for (int n0 = 0; n0 < s->len; n0 += DECONV_BLOCK) {
        int n = s->len - n0;
        if (n > DECONV_BLOCK)
            n = DECONV_BLOCK;
        for (int i = 0; i < n; i++)
            d->blk[i] = sweep_next(&w);
        for (int i = n; i < DECONV_BLOCK; i++)
            d->blk[i] = 0.0f;
        rfft_forward(&d->fft, d->blk, d->spec);
        for (int k = 0; k < 2 * DECONV_BINS; k++)
            d->kern[k] += d->spec[k];
        for (int i = 0; i < DECONV_BLOCK; i++) {   /* the inverse: the same samples, pre-emphasised */
            d->blk[i] *= (float)g;
            g *= s->step;
        }
        rfft_forward(&d->fft, d->blk, d->spec);
        for (int k = 0; k < 2 * DECONV_BINS; k++)
            d->inv[k] += d->spec[k];
    }
    /* the kernel: the sweep against the inverse, the product of the two spectra the blocks added up to */
    for (int k = 0; k < DECONV_BINS; k++) {
        float xr = d->kern[2 * k], xi = d->kern[2 * k + 1];
        float ir = d->inv[2 * k], ii = d->inv[2 * k + 1];
        d->kern[2 * k] = xr * ir + xi * ii;
        d->kern[2 * k + 1] = xi * ir - xr * ii;
    }
    for (int k = 0; k < 2 * DECONV_BINS; k++)
        d->corr[k] = 0.0f;
    for (int k = 0; k < DECONV_BINS; k++) {
        float m = d->kern[2 * k] * d->kern[2 * k] + d->kern[2 * k + 1] * d->kern[2 * k + 1];
        if (m > d->kmax2)
            d->kmax2 = m;
    }
    return 0;
}

void deconv_push(struct deconv *d, const float *ret, int frames)
{
    while (frames > 0) {
        int n = DECONV_BLOCK - d->fill;
        if (n > frames)
            n = frames;
        for (int i = 0; i < n; i++)
            d->blk[d->fill + i] = ret[i];
        d->fill += n;
        d->got += n;
        ret += n;
        frames -= n;
        if (d->fill == DECONV_BLOCK) {
            add_block(d);
            d->fill = 0;
        }
    }
}

int deconv_result(struct deconv *d, float *ir, int taps, int *peak)
{
    if (!d || !ir || taps < 1 || taps > d->taps)
        return -1;
    if (d->got < d->len)                        /* a capture that stopped before the sweep's end has no response */
        return -1;
    if (d->fill > 0) {                          /* the last block: its samples, the rest of the window zero */
        for (int i = d->fill; i < DECONV_BLOCK; i++)
            d->blk[i] = 0.0f;
        add_block(d);
        d->fill = 0;
    }
    float floor2 = d->kmax2 * KERN_FLOOR * KERN_FLOOR;
    for (int k = 0; k < DECONV_BINS; k++) {
        float kr = d->kern[2 * k], ki = d->kern[2 * k + 1];
        float m = kr * kr + ki * ki;
        if (m > floor2) {                       /* the correlation divided by the kernel: the transfer function */
            float cr = d->corr[2 * k], ci = d->corr[2 * k + 1];
            d->corr[2 * k] = (cr * kr + ci * ki) / m;
            d->corr[2 * k + 1] = (ci * kr - cr * ki) / m;
        } else {
            d->corr[2 * k] = d->corr[2 * k + 1] = 0.0f;
        }
    }
    rfft_inverse(&d->fft, d->corr, d->blk);
    int p = 0;
    for (int i = 0; i < taps; i++) {
        ir[i] = d->blk[i];
        float a = ir[i] < 0 ? -ir[i] : ir[i];
        float b = ir[p] < 0 ? -ir[p] : ir[p];
        if (a > b)
            p = i;
    }
    if (peak)
        *peak = p;
    return 0;
}
