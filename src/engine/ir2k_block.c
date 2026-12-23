/*
 * 2048-tap impulse responses in the Clone slots (fw/ir2k_format.h, docs/tone_capture.md): an engine block
 * (sdk/wvfx.h) that runs every Clone item whose data is an IR2K record instead of the original's Clone module, which
 * keeps the others (its own captures, empty slots, NAM captures on engine/nam_block.c, tone captures on
 * engine/tonecap_block.c). fw/catalog.c picks the engine per item.
 *
 * The IR is the Cabinet / IR wizard's 2048-tap take (46 ms): a User IR's 1024 taps and 0.95 peak, twice as long, in
 * a Clone slot because the User IR slots keep their 1024. Init reads the record, checks its header (magic, version,
 * tap count, rate) and the CRC of the header and the taps, and refuses a damaged one, so the slot does not run and
 * the signal passes: a damaged capture never plays a wrong cabinet.
 *
 * The convolution is the Cab / User IR engine's (engine/cabir.c), uniformly partitioned overlap-save with partitions
 * of the block size, here 32 partitions of 64 (the real FFT of 128, dsp/rfft.h): the same sum of the input's spectra
 * and the IR's, 16 more partitions than a 1024-tap IR costs. The level and the two filters are the original's too,
 * so an IR heard here has the volume of the same IR in a User IR slot:
 *   Volume  the entry's knob 1: level = 0.27 x VOLUME / 100, moving towards the knob by 0.002 per block (plus
 *           2.27e-4 of the distance), constant over a block, the result limited to +-2.75441;
 *   Low Cut the block's parameter 1 (knob 5, 19..2000 Hz) and
 *   High Cut the block's parameter 2 (knob 6, 2000..20001 Hz): the Cookbook high pass, then the low pass, on the
 *           limited signal (that order matters when a cut moves). A knob below the parameter's range - 0 in a preset
 *           the original app wrote, which never set a Clone slot's knobs 5 and 6 - reads the default (no cut), so
 *           an IR2K never plays through a high cut at 0 Hz, which is silence.
 * The Clone entry's other knobs (Gain, Bass, Middle, Treble) are not this block's: an IR2K is a cabinet, not a
 * tone capture's correction. 7 knobs in all - the entry's five and the two cuts - within the presets' limit.
 *
 * Audio: the left input through the IR, on both outputs, as the original's Cab module does; 32 partitions of 65 bins
 * per 64-frame block. The block runs in blocks of 64 frames (WVFX_MAX_FRAMES, the audio engine's AUDIO_FRAMES):
 * the partitions are fixed, as the original's Clone module's are. State ~34 KB in the state pool (the overlap
 * history, the input's and the IR's spectra): cabir's 1024-tap state is about 31 KB.
 */
#include "dsp/fmath.h"
#include "dsp/rfft.h"
#include "fw/ir2k_format.h"
#include "sdk/wvfx.h"
#include <string.h>

enum { K_VOLUME = 1, K_LOW_CUT = 5, K_HIGH_CUT = 6 };

#define BLOCK       64                          /* frames of a block = a partition */
#define PARTS       (IR2K_TAPS / BLOCK)         /* 32 */
#define BINS        (BLOCK + 1)                 /* 65 of the 128-point real FFT */
#define SPEC        (BINS * 2)                  /* floats of one partition's spectrum */
#define IR_SCALE    1.1920928955078125e-07f     /* 2^-23: the record's 24-bit taps */
#define LEVEL       0.27f
#define VOL_SCALE   0.01f
#define VOL_STEP    0.002f
#define VOL_PULL    2.2676000e-4f
#define W_PER_HZ    1.4247585e-4f               /* 2 pi / 44100, as the original rounds it */
#define ALPHA_SIN   0.70721358f                 /* 1 / (2 Q) */
#define CLIP        2.7544100f                  /* 0x40304850: the level is limited to this before the filters */

struct ir2k_state {
    float h[PARTS][SPEC];                       /* the IR's spectra */
    float x[PARTS][SPEC];                       /* the input's, a ring (x[head] is the newest) */
    struct rfft fft;                            /* the 128-point tables, in the state (no mutable static) */
    uint32_t fft_mem[RFFT_MEM_WORDS(2 * BLOCK)];
    float in[2 * BLOCK];                        /* the last two blocks of input */
    float lo[6], hi[6];                         /* b0 b1 b2 a0 a1 a2 */
    float lo_s[4], hi_s[4];                     /* x1 x2 y1 y2 */
    float seen_low, seen_high;                  /* the cut knobs the filters were designed for */
    float gain;                                 /* level now (0.27 x volume / 100 at the target) */
    int head;                                   /* newest input spectrum */
};

/* the block's two parameters, after the Clone entry's five: the cuts the Cab / User IR policy puts on an IR */
static const struct wvfx_param params[2] = {
    { "Low Cut", 19.0f, 2000.0f, 1.0f, 19.0f, K_LOW_CUT, 0, 0, 0, 0, 0 },
    { "High Cut", 2000.0f, 20001.0f, 1.0f, 20001.0f, K_HIGH_CUT, 0, 0, 0, 0, 0 },
};
enum { P_LOW_CUT, P_HIGH_CUT };

/* The cut knobs as the original's policy takes them: below 20 Hz the low cut is 19 and above 20 kHz the high cut
   20001 (the parameters' defaults). A knob outside its parameter's own range - 0 in a preset from the original app,
   which never wrote a Clone slot's knobs 5 and 6, or another effect's value - reads that default too, so an IR2K
   never plays through a filter designed at 0 Hz (a high cut there is silence). */
static float low_cut_of(float k)
{
    return k < 20.0f ? params[P_LOW_CUT].def
         : k > params[P_LOW_CUT].max ? params[P_LOW_CUT].max : k;
}

static float high_cut_of(float k)
{
    return k < params[P_HIGH_CUT].min || k > params[P_HIGH_CUT].max ? params[P_HIGH_CUT].def : k;
}

/* the two filters, as engine/cabir.c and the original design them */
static void design_low_cut(struct ir2k_state *s, float hz)
{
    float w = hz * W_PER_HZ, cs = cosf(w), alpha = sinf(w) * ALPHA_SIN;
    s->lo[0] = (cs + 1.0f) * 0.5f;
    s->lo[1] = -(cs + 1.0f);
    s->lo[2] = (cs + 1.0f) * 0.5f;
    s->lo[3] = alpha + 1.0f;
    s->lo[4] = cs * -2.0f;
    s->lo[5] = 1.0f - alpha;
    s->seen_low = hz;
}

static void design_high_cut(struct ir2k_state *s, float hz)
{
    float w = hz * W_PER_HZ, cs = cosf(w), alpha = sinf(w) * ALPHA_SIN;
    s->hi[0] = (1.0f - cs) * 0.5f;
    s->hi[1] = 1.0f - cs;
    s->hi[2] = (1.0f - cs) * 0.5f;
    s->hi[3] = alpha + 1.0f;
    s->hi[4] = cs * -2.0f;
    s->hi[5] = 1.0f - alpha;
    s->seen_high = hz;
}

/* direct form I as the original computes it: (b0 x + b1 x1 + b2 x2 - (a1 y1 + a2 y2)) / a0, multiply-adds */
static inline float biquad(const float *k, float *s, float x)
{
    float p = __builtin_fmaf(k[2], s[1], __builtin_fmaf(k[1], s[0], k[0] * x));
    float q = __builtin_fmaf(k[5], s[3], k[4] * s[2]);
    float y = (p - q) / k[3];
    s[1] = s[0];
    s[0] = x;
    s[3] = s[2];
    s[2] = y;
    return y;
}

/* the original's level ramp: a pull towards the knob, then 0.002 more, never past it */
static void level_step(struct ir2k_state *s, float knob)
{
    float t = knob * VOL_SCALE, g = s->gain;
    g = g + (t - g) * VOL_PULL;
    if (g != t) {
        if (t > g) {
            g += VOL_STEP;
            if (g >= t)
                g = t;
        } else {
            g -= VOL_STEP;
            if (g <= t)
                g = t;
        }
    }
    s->gain = g;
}

static int32_t decode24(const uint8_t *q)
{
    uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
    return (int32_t)(u << 8) >> 8;
}

/* the IR's spectra: 32 partitions of 64 taps, each the 128-point real FFT of the partition and 64 zeros */
static void spectra(struct ir2k_state *s, const uint8_t *taps)
{
    float frame[2 * BLOCK];
    for (int p = 0; p < PARTS; p++) {
        for (int i = 0; i < BLOCK; i++)
            frame[i] = (float)decode24(taps + 3 * (p * BLOCK + i)) * IR_SCALE;
        memset(frame + BLOCK, 0, sizeof(float) * BLOCK);
        rfft_forward(&s->fft, frame, s->h[p]);
    }
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    struct ir2k_state *s = state;
    (void)buffer;
    if (!ir2k_valid(env->data, env->data_size))
        return -1;                              /* a damaged record: the slot passes the signal */
    const struct ir2k_header *h = (const struct ir2k_header *)env->data;
    if (h->sample_rate != (uint32_t)env->rate)
        return -1;                              /* another rate would play at the wrong pitch */
    if (env->max_frames != BLOCK)
        return -1;                              /* the partitions are fixed at 64: another block size fails the slot */
    if (rfft_init(&s->fft, 2 * BLOCK, s->fft_mem) != 0)
        return -1;
    spectra(s, (const uint8_t *)env->data + IR2K_HEADER);
    memset(s->x, 0, sizeof s->x);
    memset(s->in, 0, sizeof s->in);
    memset(s->lo_s, 0, sizeof s->lo_s);
    memset(s->hi_s, 0, sizeof s->hi_s);
    s->head = 0;
    s->gain = knobs[K_VOLUME] * VOL_SCALE;      /* Init takes the knob as it is (engine/cabir.c) */
    design_low_cut(s, low_cut_of(knobs[K_LOW_CUT]));
    design_high_cut(s, high_cut_of(knobs[K_HIGH_CUT]));
    return 0;
}

/* the newest BLOCK output samples: Y = sum over p of X[n - p] H[p] */
static void convolve(const struct ir2k_state *s, float *out)
{
    float y[SPEC], frame[2 * BLOCK];
    memset(y, 0, sizeof y);
    int slot = s->head;
    for (int p = 0; p < PARTS; p++) {
        const float *x = s->x[slot], *hp = s->h[p];
        for (int k = 0; k < BINS; k++) {
            float xr = x[2 * k], xi = x[2 * k + 1], hr = hp[2 * k], hi = hp[2 * k + 1];
            y[2 * k] += xr * hr - xi * hi;
            y[2 * k + 1] += xr * hi + xi * hr;
        }
        slot = slot ? slot - 1 : PARTS - 1;
    }
    rfft_inverse(&s->fft, y, frame);
    memcpy(out, frame + BLOCK, sizeof(float) * BLOCK);
}

static void process(void *state, const struct wvfx_io *io)
{
    struct ir2k_state *s = state;
    if (!io->enabled || io->frames != BLOCK)
        return;                                 /* init refused anything but the 64-frame blocks the engine gives */
    /* a changed cut: the knob brought inside its range, as Init takes it */
    float lo = low_cut_of(io->knobs[K_LOW_CUT]), hi = high_cut_of(io->knobs[K_HIGH_CUT]);
    if (lo != s->seen_low)
        design_low_cut(s, lo);
    if (hi != s->seen_high)
        design_high_cut(s, hi);
    s->seen_low = lo;
    s->seen_high = hi;
    level_step(s, io->knobs[K_VOLUME]);

    float y[BLOCK];
    memmove(s->in, s->in + BLOCK, sizeof(float) * BLOCK);
    for (int i = 0; i < BLOCK; i++)
        s->in[BLOCK + i] = io->io[2 * i];       /* the left input only, as the original's Cab module */
    s->head = s->head + 1 == PARTS ? 0 : s->head + 1;
    rfft_forward(&s->fft, s->in, s->x[s->head]);
    convolve(s, y);

    /* level, the limit, then the high cut and the low cut (that order matters when a cut moves) */
    for (int i = 0; i < BLOCK; i++) {
        float v = y[i] * LEVEL * s->gain;
        v = v < -CLIP ? -CLIP : v > CLIP ? CLIP : v;
        v = biquad(s->hi, s->hi_s, v);
        v = biquad(s->lo, s->lo_s, v);
        io->io[2 * i] = io->io[2 * i + 1] = v;
    }
}

const struct wvfx_desc ir2k_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_CLONE, 2),
    .menu = WVFX_CLONE,
    .nparams = 2,
    .flags = WVFX_ENGINE | WVFX_INHERIT,
    .name = "IR 2k",
    .category = "",
    .params = params,
    .state_size = sizeof(struct ir2k_state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = 0,
};
