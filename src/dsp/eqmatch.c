#include "dsp/eqmatch.h"
#include "dsp/fmath.h"
#include "platform/sdram_code.h"     /* last: main-loop code, SDRAM (as dsp/psd.c and dsp/minphase.c) */

#define LN2_F  0.693147181f
#define LN10_F 2.302585093f
#define DB_PER_LOG 4.342944819f      /* 10 / ln(10) */
#define OCT24_DN 0.971531941f        /* 2^(-1/24) */
#define OCT24_UP 1.029302237f        /* 2^(+1/24) */
#define OCT3_UP  1.259921050f        /* 2^(1/3) */
#define OCT3_DN  0.793700526f        /* 2^(-1/3) */

/* floor/ceil of the small non-negative values the bin maths makes, without the library's floorf/ceilf (the
   freestanding firmware has no C library: board/qme200/libm.c provides dsp/fmath.h's few symbols). */
static int ifloor(float x)
{
    int i = (int)x;
    return (float)i > x ? i - 1 : i;
}

static int iceil(float x)
{
    int i = (int)x;
    return (float)i < x ? i + 1 : i;
}

/* The 1/12-octave power of bin k: the weighted mean of the bins whose cells [(j - 1/2) df, (j + 1/2) df] overlap
   k's band [f 2^(-1/24), f 2^(+1/24)]. Weighting by the overlap makes the narrow bands at the bottom an
   interpolation between the bins instead of a step; bin 0 (DC, a zero-width band) keeps its own power. */
static float smooth_at(const float *p, int bins, float df, int k)
{
    float f = (float)k * df;
    if (k < 1 || !(f > 0.0f))
        return p[0];
    const float lo = f * OCT24_DN, hi = f * OCT24_UP;
    int j0 = ifloor(lo / df) - 1, j1 = iceil(hi / df) + 1;
    if (j0 < 0)
        j0 = 0;
    if (j1 > bins - 1)
        j1 = bins - 1;
    float sum = 0.0f, width = 0.0f;
    for (int j = j0; j <= j1; j++) {
        float c0 = j == 0 ? 0.0f : ((float)j - 0.5f) * df;
        float c1 = ((float)j + 0.5f) * df;
        float a = lo > c0 ? lo : c0, b = hi < c1 ? hi : c1;
        if (b > a) {
            sum += p[j] * (b - a);
            width += b - a;
        }
    }
    return width > 0.0f ? sum / width : p[k];
}

/* The band's weight: 1 from 30 Hz to 18 kHz, 0 outside, linear in log2 across the 1/3-octave transitions. */
static float taper(float f)
{
    const float lo_edge = EQMATCH_LO_HZ * OCT3_DN, hi_edge = EQMATCH_HI_HZ * OCT3_UP;
    if (!(f > lo_edge) || f >= hi_edge)
        return 0.0f;
    if (f < EQMATCH_LO_HZ)
        return logf(f / lo_edge) / (LN2_F * EQMATCH_EDGE_OCT);
    if (f <= EQMATCH_HI_HZ)
        return 1.0f;
    return 1.0f - logf(f / EQMATCH_HI_HZ) / (LN2_F * EQMATCH_EDGE_OCT);
}

int eqmatch_curve(const float *t, const float *s, int bins, float rate, float *mag_db)
{
    if (!t || !s || !mag_db || bins < 2 || !(rate > 0.0f))
        return -1;
    const float df = rate / (float)(2 * (bins - 1));
    float smax = 0.0f;
    for (int k = 0; k < bins; k++) {
        float v = smooth_at(s, bins, df, k);
        if (v > smax)
            smax = v;
    }
    if (!(smax > 0.0f)) {                       /* a silent source: no ratio to take, no correction */
        for (int k = 0; k < bins; k++)
            mag_db[k] = 0.0f;
        return 0;
    }
    const float floor = EQMATCH_FLOOR * smax;
    for (int k = 0; k < bins; k++) {
        float ts = smooth_at(t, bins, df, k);
        float ss = smooth_at(s, bins, df, k);
        float r = ts / (ss + floor);
        float db = r > 0.0f ? DB_PER_LOG * logf(r) : -EQMATCH_MAX_DB;
        if (db > EQMATCH_MAX_DB)
            db = EQMATCH_MAX_DB;
        else if (db < -EQMATCH_MAX_DB)
            db = -EQMATCH_MAX_DB;
        mag_db[k] = db * taper((float)k * df);
    }
    return 0;
}

/* The bins whose centre is in [EQMATCH_BAND_LO_HZ, EQMATCH_BAND_HI_HZ]: [k0, k1], or k0 > k1 for too few. */
static void band_bins(float df, int bins, int *k0, int *k1)
{
    *k0 = iceil(EQMATCH_BAND_LO_HZ / df);
    *k1 = ifloor(EQMATCH_BAND_HI_HZ / df);
    if (*k1 > bins - 1)
        *k1 = bins - 1;
}

float eqmatch_coherence(const float *t, const float *s, int bins, float rate)
{
    if (!t || !s || bins < 2 || !(rate > 0.0f))
        return -1.0f;
    const float df = rate / (float)(2 * (bins - 1));
    int k0, k1;
    band_bins(df, bins, &k0, &k1);
    int n = k1 - k0 + 1;
    if (n < 2)
        return 0.0f;
    float tmax = 0.0f, smax = 0.0f;
    for (int k = k0; k <= k1; k++) {
        if (t[k] > tmax)
            tmax = t[k];
        if (s[k] > smax)
            smax = s[k];
    }
    if (!(tmax > 0.0f) || !(smax > 0.0f))
        return 0.0f;                            /* a silent spectrum is no take at all */
    /* the log-power vectors, floored 90 dB below each band's peak, as their mean and (unnormalised) variance and
       covariance; the proxy is the correlation, i.e. their normalised inner product with the level removed */
    float tf = tmax * 1e-9f, sf = smax * 1e-9f;
    float mt = 0.0f, ms = 0.0f;
    for (int k = k0; k <= k1; k++) {
        mt += DB_PER_LOG * logf(t[k] + tf);
        ms += DB_PER_LOG * logf(s[k] + sf);
    }
    mt /= (float)n;
    ms /= (float)n;
    float vt = 0.0f, vs = 0.0f, cov = 0.0f;
    for (int k = k0; k <= k1; k++) {
        float a = DB_PER_LOG * logf(t[k] + tf) - mt;
        float b = DB_PER_LOG * logf(s[k] + sf) - ms;
        vt += a * a;
        vs += b * b;
        cov += a * b;
    }
    if (!(vt > 0.0f) && !(vs > 0.0f))
        return 1.0f;                            /* two flat spectra: the same shape after any gain */
    if (!(vt > 0.0f) || !(vs > 0.0f))
        return 0.0f;                            /* a shape against a flat line */
    float c = cov / (float)sqrt((double)vt * (double)vs);
    return c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c;
}

float eqmatch_xcoherence(const float *cre, const float *cim, int windows, const float *t, const float *s, int bins,
                         float rate)
{
    if (!cre || !cim || !t || !s || bins < 2 || !(rate > 0.0f))
        return -1.0f;
    if (windows < 1)
        return 0.0f;                            /* no complete window: nothing was compared */
    const float df = rate / (float)(2 * (bins - 1));
    int k0, k1;
    band_bins(df, bins, &k0, &k1);
    if (k1 - k0 + 1 < 2)
        return 0.0f;
    float tmax = 0.0f, smax = 0.0f;
    for (int k = k0; k <= k1; k++) {
        if (t[k] > tmax)
            tmax = t[k];
        if (s[k] > smax)
            smax = s[k];
    }
    if (!(tmax > 0.0f) || !(smax > 0.0f))
        return 0.0f;                            /* a silent spectrum is no take at all */
    const float tf = tmax * 1e-9f, sf = smax * 1e-9f;   /* -90 dB below the band's peak: a null, not a signal */
    const float w = (float)windows;
    float sum = 0.0f;
    int n = 0;
    for (int k = k0; k <= k1; k++) {
        if (!(t[k] > tf) || !(s[k] > sf))
            continue;                           /* the phase of a null is the floor's, not the signal's */
        float d = w * (float)sqrt((double)t[k] * (double)s[k]);   /* windows sqrt(t s) = sqrt(sum T^2 sum S^2) */
        float m = (float)sqrt((double)cre[k] * (double)cre[k] + (double)cim[k] * (double)cim[k]);
        float c = d > 0.0f ? m / d : 0.0f;
        sum += c > 1.0f ? 1.0f : c;
        n++;
    }
    if (n < 2)
        return 0.0f;
    float c = sum / (float)n;
    return c < 0.0f ? 0.0f : c > 1.0f ? 1.0f : c;
}

float eqmatch_stability(const float *a, const float *b, int bins, float rate)
{
    if (!a || !b || bins < 2 || !(rate > 0.0f))
        return -1.0f;
    const float df = rate / (float)(2 * (bins - 1));
    float worst = 0.0f;
    float edge = EQMATCH_BAND_LO_HZ;
    while (edge < EQMATCH_BAND_HI_HZ) {
        float next = edge * OCT3_UP;
        if (next > EQMATCH_BAND_HI_HZ)
            next = EQMATCH_BAND_HI_HZ;
        int k0 = iceil(edge / df), k1 = iceil(next / df) - 1;   /* centres in [edge, next) */
        float pa = 0.0f, pb = 0.0f;
        int n = 0;
        for (int k = k0; k <= k1 && k < bins; k++) {
            pa += a[k];
            pb += b[k];
            n++;
        }
        if (n > 0) {
            pa /= (float)n;
            pb /= (float)n;
            float d;
            if (pa > 0.0f && pb > 0.0f)
                d = DB_PER_LOG * logf(pa / pb);
            else if (pa <= 0.0f && pb <= 0.0f)
                d = 0.0f;                       /* both silent: nothing differs */
            else
                d = EQMATCH_SILENT_DB;          /* one half measured nothing: the worst a take can be */
            d = d < 0.0f ? -d : d;
            if (d > worst)
                worst = d;
        }
        edge = next;
    }
    return worst;
}
