/*
 * Pitch Shift (FX › Pitch, waveod's): the guitar transposed by a fixed interval or swept by a pedal, chords included,
 * with a short delay: a delay line read faster or slower than it is written, the read head moved back or forward by
 * a whole number of the signal's own periods whenever it would run into the write head or fall too far behind, the
 * jump chosen where the signal matches itself best and crossfaded, so the splice does not click or beat.
 *
 *   Shift        -24 .. +24 semitones with the pedal at the heel (a fixed shift: leave Pedal at 0)
 *   Toe Shift    -24 .. +24 semitones with the pedal at the toe
 *   Pedal        0 .. 100: where between Shift and Toe Shift the pitch is (link it to an expression pedal for a
 *                whammy; a footswitch link at 0 / 100 makes a momentary shift)
 *   Glide        0 .. 200 ms: how fast the pitch follows Pedal (and Shift turned)
 *   Fine         -50 .. +50 cents on top (a small detune for doubling, against the dry guitar)
 *   Mix          0 the dry guitar .. 50 both at full level .. 100 the shifted guitar alone
 *   Level        -12 .. +12 dB on the shifted guitar
 *
 * How (mono: the left input; both outputs the same):
 *   - x goes into an 8192-sample line, low passed under the read's Nyquist when the read is faster (shifting up);
 *     a copy of the line summed over 8 samples feeds the search;
 *   - the read head lags the write head by `lag` samples and moves at r = 2^(s / 12) samples per sample, so the lag
 *     changes by 1 - r every sample (it grows when shifting down, shrinks when shifting up);
 *   - before the lag leaves [LAG_MIN, the most a splice can take back], a splice: among the jumps J in
 *     [J_MIN, J_MAX] the one where the RW samples ending at the read head best match the RW samples J later
 *     (down) or earlier (up), by the normalised cross-correlation of the 8x decimated copy and then sample by
 *     sample around the best. Jumps up to 54 ms let a chord find a place where all its notes line up again (the
 *     shortest match, one period of its highest note, makes the others beat). The head goes to lag -/+ J over a
 *     raised-cosine crossfade of XF samples.
 *   - The delay heard is LAG_MIN plus half a jump on average: 5-10 ms shifting up or a few semitones down,
 *     25-30 ms an octave down (measured on synthetic notes and chords, docs/blocks.md).
 *   - At 0 semitones (and 0 cents) the dry guitar crossfades in: no delay, no colour.
 * Bypassed it passes the signal and keeps the line filling, so turning it on is clean.
 */
#include "sdk/wvfx.h"

enum { K_SHIFT, K_TOE, K_PEDAL, K_GLIDE, K_FINE, K_MIX, K_LEVEL };

static const struct wvfx_param params[] = {
    { "Shift", -24.0f, 24.0f, 1.0f, -12.0f, K_SHIFT, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Toe Shift", -24.0f, 24.0f, 1.0f, 12.0f, K_TOE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Pedal", 0.0f, 100.0f, 1.0f, 0.0f, K_PEDAL, 0, 0, 0, 0, "%.0f%%" },
    { "Glide", 0.0f, 200.0f, 1.0f, 20.0f, K_GLIDE, 0, 0, 0, 0, "%.0f ms" },
    { "Fine", -50.0f, 50.0f, 1.0f, 0.0f, K_FINE, WVFX_FMT_SIGNED, 0, 0, 0, 0 },
    { "Mix", 0.0f, 100.0f, 1.0f, 100.0f, K_MIX, 0, 0, 0, 0, "%.0f%%" },
    { "Level", -12.0f, 12.0f, 0.5f, 0.0f, K_LEVEL, 0, 0, 0, 0, "%.1f dB" },
};

#define LN 8192u                        /* the line: 186 ms */
#define LM (LN - 1u)
#ifndef DEC
#define DEC 8                           /* the search's decimation */
#endif
#define DN (LN / DEC)
#define DM (DN - 1u)
#define LAG_MIN 48.0f                   /* the read never comes nearer the write than this (1.1 ms) */
#define J_MIN 96                        /* the shortest jump (2.2 ms: a period of 460 Hz) */
#define J_MAX 2400                      /* the longest (54 ms: whole periods of a chord's notes together) */
#define RW 384                          /* the match's window, samples (48 decimated) */
#define XF_MAX 384
#define XF_MIN 64

struct state {
    float *line;                        /* LN samples (buffer) */
    float *dline;                       /* DN decimated sums (buffer, after the line) */
    uint32_t w;                         /* samples written; the newest is w - 1 */
    float semis;                        /* the pitch now, gliding */
    float lag;                          /* the read head (and, crossfading, the new one) */
    float lag_old;                      /* the old head while crossfading */
    float fade, fade_step;              /* 0 .. 1 over the crossfade; 0 when none */
    float dry_mix;                      /* toward the dry guitar at 0 semitones: 1 = dry alone */
    float gd, gw;                       /* dry and shifted gains where the last block ended */
    float lp_g, lp_k, s1, s2, s3, s4;   /* the line's low pass (two state-variable stages) */
    float lp_r;                         /* the read speed the low pass is set for */
};

static inline float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

/* tan for 0 .. 1.45 (the low pass's warp), a few 1e-6 */
static float tanf_(float x)
{
    float x2 = x * x;
    float s = x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
    float c = 1.0f - x2 / 2.0f * (1.0f - x2 / 12.0f * (1.0f - x2 / 30.0f * (1.0f - x2 / 56.0f)));
    return s / c;
}

/* the low pass for read speed r: two cascaded TPT state-variable stages, Butterworth Q, at 0.45 fs / r */
static void set_lp(struct state *s, float r)
{
    s->lp_r = r;
    s->lp_g = tanf_(3.14159265f * 0.45f / (r > 1.0f ? r : 1.0f));
    s->lp_k = 1.41421356f;
}

static inline float svf_lp(float g, float k, float x, float *a, float *b)
{
    float h = (x - (k + g) * *a - *b) / (1.0f + g * (g + k));
    float bp = g * h + *a;
    float lp = g * bp + *b;
    *a = g * h + bp;
    *b = g * bp + lp;
    return lp;
}

/* the line at `pos` samples behind the newest (pos >= 2), cubic Hermite */
static inline float read_at(const struct state *s, float lag)
{
    float p = (float)(s->w - 1u) - lag;
    int32_t i = (int32_t)p;
    if ((float)i > p)
        i--;
    float f = p - (float)i;
    uint32_t u = (uint32_t)i;
    float xm = s->line[(u - 1u) & LM], x0 = s->line[u & LM], x1 = s->line[(u + 1u) & LM], x2 = s->line[(u + 2u) & LM];
    float c1 = 0.5f * (x1 - xm), c2 = xm - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

/* correlation of the decimated windows ending at decimated sample index a and a + d (d may be negative): c and the
   second window's energy */
static void dmatch(const struct state *s, uint32_t a, int d, float *c, float *e)
{
    float cc = 0.0f, ee = 1e-12f;
    uint32_t p = a - (uint32_t)(RW / DEC) + 1u, q = p + (uint32_t)d;
    for (int t = 0; t < RW / DEC; t++) {
        float x = s->dline[(p + (uint32_t)t) & DM], y = s->dline[(q + (uint32_t)t) & DM];
        cc += x * y;
        ee += y * y;
    }
    *c = cc;
    *e = ee;
}

static void fmatch(const struct state *s, uint32_t a, int d, float *c, float *e)
{
    float cc = 0.0f, ee = 1e-12f;
    uint32_t p = a - (uint32_t)RW + 1u, q = p + (uint32_t)d;
    for (int t = 0; t < RW; t++) {
        float x = s->line[(p + (uint32_t)t) & LM], y = s->line[(q + (uint32_t)t) & LM];
        cc += x * y;
        ee += y * y;
    }
    *c = cc;
    *e = ee;
}

/* the jump (samples, > 0) for a splice of the head at `lag`: dir +1 = toward the write head (shifting down),
   -1 = away from it (up); jmax limits it. 0 when nothing fits. */
static int find_jump(const struct state *s, float lag, int dir, int jmin, int jmax)
{
    if (jmax < jmin)
        return 0;
    uint32_t read = s->w - 1u - (uint32_t)lag;             /* the head's sample */
    uint32_t da = read / DEC;
    if (da * DEC + DEC > s->w)                             /* its decimated sum is not complete yet */
        da--;
    /* the reference window's energy */
    float ea = 1e-12f;
    for (int t = 0; t < RW / DEC; t++) {
        float x = s->dline[(da - (uint32_t)(RW / DEC) + 1u + (uint32_t)t) & DM];
        ea += x * x;
    }
    int lo = (jmin + DEC - 1) / DEC, hi = jmax / DEC;
    float best = -1.0f;
    int bj = 0;
    for (int j = lo; j <= hi && j <= J_MAX / DEC; j++) {
        float c, e;
        dmatch(s, da, dir * j, &c, &e);
        float n = c > 0.0f ? c * c / (ea * e) : -(c * c) / (ea * e);      /* signed squared NCC */
        if (n > best) {
            best = n;
            bj = j;
        }
    }
    if (bj == 0)
        return 0;
    /* sample by sample around it */
    int center = bj * DEC, fj = center;
    float fb = -2.0f;
    float eaf = 1e-12f;
    for (int t = 0; t < RW; t++) {
        float x = s->line[(read - (uint32_t)RW + 1u + (uint32_t)t) & LM];
        eaf += x * x;
    }
    for (int j = center - DEC + 1; j <= center + DEC - 1; j += 1) {
        if (j < jmin || j > jmax)
            continue;
        float c, e;
        fmatch(s, read, dir * j, &c, &e);
        float n = c > 0.0f ? c * c / (eaf * e) : -(c * c) / (eaf * e);
        if (n > fb) {
            fb = n;
            fj = j;
        }
    }
    return fj;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *k)
{
    struct state *s = state;
    (void)env;
    *s = (struct state){ .line = buffer, .dline = (float *)buffer + LN, .w = LN, .lag = LAG_MIN + J_MIN,
                         .gd = 0.0f, .gw = 1.0f };
    for (uint32_t i = 0; i < LN; i++)
        s->line[i] = 0.0f;
    for (uint32_t i = 0; i < DN; i++)
        s->dline[i] = 0.0f;
    float pos = clampf(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    s->semis = k[K_SHIFT] + pos * (k[K_TOE] - k[K_SHIFT]) + k[K_FINE] * 0.01f;
    s->dry_mix = s->semis == 0.0f ? 1.0f : 0.0f;
    set_lp(s, wvfx_exp2(s->semis * (1.0f / 12.0f)));
    return 0;
}

static inline void put(struct state *s, float x)
{
    if (s->lp_r > 1.0001f) {
        x = svf_lp(s->lp_g, s->lp_k, x, &s->s1, &s->s2);
        x = svf_lp(s->lp_g, s->lp_k, x, &s->s3, &s->s4);
    }
    s->line[s->w & LM] = x;
    s->w++;
    if ((s->w & (DEC - 1u)) == 0) {
        uint32_t b = s->w - DEC;
        float v = 0.0f;
        for (uint32_t i = 0; i < DEC; i++)
            v += s->line[(b + i) & LM];
        s->dline[(b / DEC) & DM] = v;
    }
}

static void process(void *state, const struct wvfx_io *io)
{
    struct state *s = state;
    const float *k = io->knobs;
    float *p = io->io;
    int n = io->frames;
    if (!io->enabled) {                                     /* the line keeps filling; no splice under way */
        for (int i = 0; i < n; i++)
            put(s, p[2 * i]);
        s->fade = 0.0f;
        return;
    }
    /* the pitch asked for, and its glide (a one-pole per block in semitones) */
    float pos = clampf(k[K_PEDAL] * 0.01f, 0.0f, 1.0f);
    float target = k[K_SHIFT] + pos * (k[K_TOE] - k[K_SHIFT]) + k[K_FINE] * 0.01f;
    float glide_ms = clampf(k[K_GLIDE], 0.0f, 200.0f);
    float a = glide_ms <= 0.5f ? 0.0f : wvfx_exp2(-1442.69504f * (float)n / (glide_ms * 44100.0f));
    float s0 = s->semis, s1 = target + (s0 - target) * a;
    if (s1 - target < 0.001f && target - s1 < 0.001f)
        s1 = target;
    s->semis = s1;
    float r0 = wvfx_exp2(s0 * (1.0f / 12.0f)), r1 = wvfx_exp2(s1 * (1.0f / 12.0f));
    float rstep = (r1 - r0) / (float)n;
    if (r1 > s->lp_r * 1.01f || r1 < s->lp_r * 0.99f)
        set_lp(s, r1 > r0 ? r1 : r0);
    /* gains: Mix as a crossfade that keeps both at full level in the middle, Level on the shifted side */
    float m = clampf(k[K_MIX] * 0.01f, 0.0f, 1.0f);
    float gd1 = clampf(2.0f - 2.0f * m, 0.0f, 1.0f), gw1 = clampf(2.0f * m, 0.0f, 1.0f) * wvfx_db(k[K_LEVEL]);
    float gds = (gd1 - s->gd) / (float)n, gws = (gw1 - s->gw) / (float)n;
    float gd = s->gd, gw = s->gw;
    float unison = (s1 == 0.0f) ? 1.0f : 0.0f;
    float r = r0;
    for (int i = 0; i < n; i++) {
        float x = p[2 * i];
        put(s, x);
        r += rstep;
        float dl = 1.0f - r;                                /* the lag's change per sample */
        float y = read_at(s, s->lag);
        if (s->fade > 0.0f) {                               /* old head out, new head in */
            float f = s->fade, w = 0.5f - 0.5f * (1.0f - 2.0f * f) * (1.5f - 0.5f * (1.0f - 2.0f * f) * (1.0f - 2.0f * f));
            float yo = read_at(s, s->lag_old);
            y = yo + w * (y - yo);
            s->lag_old += dl;
            s->fade += s->fade_step;
            if (s->fade >= 1.0f)
                s->fade = 0.0f;
        }
        s->lag += dl;
        /* a splice due: down, before the head falls further behind than a jump can bring back; up, before it
           reaches the write head (with room for the crossfade) */
        if (s->fade == 0.0f && (dl > 1e-5f || dl < -1e-5f)) {
            float speed = dl > 0.0f ? dl : -dl;
            int xf = (int)(128.0f / speed);
            xf = xf < XF_MIN ? XF_MIN : xf > XF_MAX ? XF_MAX : xf;
            int j = 0;
            if (dl > 0.0f && s->lag > LAG_MIN + (float)J_MIN + speed * (float)xf) {
                /* down: a jump toward the write head that leaves at least LAG_MIN after the crossfade */
                int jmax = (int)(s->lag - LAG_MIN - speed * (float)xf);
                if (s->lag > LAG_MIN + (float)J_MAX * 0.5f || jmax >= J_MAX)
                    j = find_jump(s, s->lag, 1, J_MIN, jmax > J_MAX ? J_MAX : jmax);
                if (j == 0 && s->lag > (float)(LN - RW - 2 * XF_MAX - 64))
                    j = (int)(s->lag - LAG_MIN - speed * (float)xf);     /* never: the line's end */
                if (j > 0) {
                    s->lag_old = s->lag;
                    s->lag -= (float)j;
                }
            } else if (dl < 0.0f && s->lag < LAG_MIN + speed * (float)(xf + 2 * 64)) {
                /* up: back by a jump long enough that the next splice is a while away */
                int jmin = (int)(speed * (float)(xf + 4 * 64)) + 1;
                jmin = jmin < J_MIN ? J_MIN : jmin;
                int jroom = (int)((float)(LN - RW - 64) - s->lag);
                int jmax = jroom < J_MAX ? jroom : J_MAX;
                j = find_jump(s, s->lag, -1, jmin, jmax);
                if (j == 0)
                    j = jmin;
                s->lag_old = s->lag;
                s->lag += (float)j;
            }
            if (j > 0) {
                s->fade = 1e-6f;
                s->fade_step = 1.0f / (float)xf;
            }
        }
        if (s->lag < 2.0f)
            s->lag = 2.0f;
        /* at unison the dry guitar takes over (no delay) */
        if (s->dry_mix != unison)
            s->dry_mix = unison > s->dry_mix ? clampf(s->dry_mix + 1.0f / 256.0f, 0.0f, 1.0f)
                                             : clampf(s->dry_mix - 1.0f / 256.0f, 0.0f, 1.0f);
        y += s->dry_mix * (x - y);
        gd += gds;
        gw += gws;
        p[2 * i] = p[2 * i + 1] = gd * x + gw * y;
    }
    s->gd = gd1;
    s->gw = gw1;
}

const struct wvfx_desc pitch_shift_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_FX, 2),
    .menu = WVFX_FX,
    .nparams = sizeof params / sizeof params[0],
    .name = "Pitch Shift",
    .category = "Pitch",
    .params = params,
    .state_size = sizeof(struct state),
    .buffer_size = (LN + DN) * sizeof(float),
    .init = init,
    .process = process,
    .poll = 0,
};
