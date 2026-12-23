#include "dsp/sweep.h"
#include "dsp/fmath.h"
#include "ui/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define TWO_PI_D 6.283185307179586476925286766559
#define LN2_D    0.69314718055994530942

/* e^x for |x| <= 0.75 (the frequency's per-sample factor, ln(f2/f1)/len): the series to x^20, exact to better
   than 1e-19 there. The firmware has no double exp, and the factor must not carry a float's 6e-8 error into len
   multiplications. */
static double exp_small(double x)
{
    double s = 1.0;
    for (int i = 20; i >= 1; i--)
        s = 1.0 + s * x / (double)i;
    return s;
}

/* ln(x) for x > 0: x = 2^k m with m in [0.75, 1.5), ln(x) = k ln 2 + 2 atanh((m - 1) / (m + 1)), |z| <= 0.2 and
   the series' terms falling by 0.04: 13 terms are exact to 1e-19. */
static double ln_double(double x)
{
    int k = 0;
    while (x > 1.5) {
        x *= 0.5;
        k++;
    }
    while (x < 0.75) {
        x *= 2.0;
        k--;
    }
    double z = (x - 1.0) / (x + 1.0), z2 = z * z, t = z, s = 0.0;
    for (int i = 1; i < 27; i += 2) {
        s += t / (double)i;
        t *= z2;
    }
    return 2.0 * s + (double)k * LN2_D;
}

/* b^n by squaring: the sweep's e^(n / (rate tau)), ~17 multiplications for a few seconds, each with a 1e-16
   relative error. */
static double power(double b, int n)
{
    double r = 1.0;
    while (n > 0) {
        if (n & 1)
            r *= b;
        b *= b;
        n >>= 1;
    }
    return r;
}

/* Sample n: g = f(n) / f1 = e^(n / (rate tau)), the phase 2 pi f1 tau (g - 1) kept as cycles in [0, 1) so that
   the float the sinf takes stays below 2 pi. Outside the sweep there is no sample: 0, and `pre` is defined (the
   pre-emphasis at the start) so that a caller's product never reads an uninitialized value. */
static float sample(const struct sweep *s, int n, double *pre)
{
    if (pre)
        *pre = 1.0;
    if (!s || n < 0 || n >= s->len)
        return 0.0f;
    double g = power(s->step, n);
    double cyc = (double)s->f1 * s->tau * (g - 1.0);
    cyc -= (double)(long long)cyc;
    if (pre)
        *pre = g;
    return sinf((float)(TWO_PI_D * cyc));
}

void sweep_init(struct sweep *s, float rate, float f1, float f2, float seconds)
{
    if (!s)
        return;
    s->rate = rate;
    s->f1 = f1;
    s->f2 = f2;
    s->seconds = seconds;
    s->len = 0;
    s->tau = 0.0;
    s->step = 1.0;
    s->cycle = 0.0;
    s->dcycle = 0.0;
    s->i = 0;
    if (!(rate > 0.0f) || !(f1 > 0.0f) || !(f2 > f1) || !(seconds > 0.0f))
        return;
    double samples = (double)seconds * (double)rate;
    if (samples < 16.0 || samples > 1e7)         /* exp_small's range, and an int's */
        return;
    s->len = (int)(samples + 0.5);
    s->tau = (double)seconds / ln_double((double)f2 / (double)f1);
    s->step = exp_small(1.0 / ((double)rate * s->tau));
    sweep_reset(s);
}

void sweep_reset(struct sweep *s)
{
    if (!s)
        return;
    s->i = 0;
    s->cycle = 0.0;
    /* the step of the discrete recurrence whose geometric sum is the closed form's phase:
       sum of step^k, k < n, times f1 tau (step - 1) is f1 tau (step^n - 1) */
    s->dcycle = (double)s->f1 * s->tau * (s->step - 1.0);
}

int sweep_len(const struct sweep *s)
{
    return s ? s->len : 0;
}

float sweep_at(const struct sweep *s, int n)
{
    return sample(s, n, 0);
}

float sweep_inverse_at(const struct sweep *s, int n)
{
    double g = 1.0;                              /* sample() overwrites it when n is in the sweep */
    float v = sample(s, n, &g);
    return v * (float)g;
}

float sweep_next(struct sweep *s)
{
    if (!s || s->len <= 0 || s->i >= s->len)
        return 0.0f;
    double cyc = s->cycle;
    cyc -= (double)(long long)cyc;
    float v = sinf((float)(TWO_PI_D * cyc));
    s->i++;
    s->cycle += s->dcycle;
    s->dcycle *= s->step;
    return v;
}
