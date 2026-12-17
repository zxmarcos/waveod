/*
 * Tone captures in the Clone slots (docs/tone_capture.md, docs/blocks.md): an engine block (sdk/wvfx.h) that runs
 * every Clone item whose data is a TCAP record (fw/tcap_format.h) instead of the original's Clone module, which
 * keeps the others (its own captures, empty slots). fw/catalog.c picks the engine per item.
 *
 * The record's 512 int16 taps are the minimum-phase FIR the Stomp / Amp wizard measured against the source, at a
 * 0.99 peak and the scale 2^-15: init copies them into the state (the slot may be written while the preset plays)
 * and refuses a record whose magic, version, tap count or CRC is wrong, so the slot does not run and the signal
 * passes (a damaged capture never plays a wrong curve).
 *
 * The knobs are the Clone entry's (0..100), so presets, the edit screen and the PC editor keep the five they had;
 * the block declares no parameters of its own, like the NAM block:
 *   0 Gain    MIX    0 = the dry signal, 100 = the capture alone (the design's default; the Clone entry's own
 *                    default is 50, so a preset that wants the capture alone sets this knob to 100)
 *   1 Volume  LEVEL  -24 dB at 0, 0 dB at 50, +12 dB at 100
 *   2 Bass    LOW    low shelf 100 Hz, (k - 50) x 0.24 dB (±12 dB)
 *   3 Middle  MID    peak 800 Hz Q 0.7, (k - 50) x 0.24 dB
 *   4 Treble  HIGH   high shelf 4 kHz, (k - 50) x 0.24 dB
 * A band at 50 is 0 dB and is not run (the usual case). The mix and the level move over one block, like the other
 * blocks' knobs; a tone band is recomputed in the poll when its knob moves.
 *
 * The header's level_db is not applied to the taps here: the minimum-phase FIR keeps the curve's shape and
 * normalises its overall gain away. Apply puts the record's trim on this block's Volume knob instead
 * (model/tonecap.c, level_knob), so the clone's loudness is the real rig's. The source model is not part of the
 * block either: the preset has it before this one (the design).
 *
 * Audio: the mono sum of the chain, (L + R) / 2, through the FIR (512 taps, direct, on a circular line), the three
 * bands, the dry / clone crossfade and the level; both outputs get the result. 512 MAC per frame: 22.6 M MAC/s.
 * The design's estimate of ~4 % of the 600 MHz core assumes one MAC per cycle and is an estimate, not a
 * measurement; the emulator counts 183 046 instructions per 64-frame block with the bands at rest (186 947 with
 * all three), and the pedal's procedure is docs/bench.md. State: 4.2 KB (the taps and the line 4 KB, the bands and
 * the last knobs the rest), no buffer.
 */
#include "dsp/biquad.h"
#include "fw/tcap_format.h"
#include "sdk/wvfx.h"

enum { K_GAIN, K_VOLUME, K_BASS, K_MIDDLE, K_TREBLE };

#define TAP_SCALE (1.0f / 32768.0f)         /* the record's int16 taps: a 0.99 peak is 32440 */

struct tc_band {
    struct biquad_coef c;
    struct biquad_state z;                  /* the mono channel's */
};

struct tonecap_state {
    float taps[TCAP_TAPS];                  /* the capture's FIR */
    float line[TCAP_TAPS];                  /* the last 512 inputs, circular: line[pos] is the newest */
    int pos;
    float eq_knob[3];                       /* the tone knobs the coefficients were designed for */
    struct tc_band eq[3];                   /* LOW, MID, HIGH */
    float g_mix, g_level;                   /* the gains of the last block (ramped over the next) */
};

/* a tone knob: ±12 dB at the ends */
static float tone_db(float k)
{
    return (k - 50.0f) * 0.24f;
}

/* LEVEL: -24 dB at 0, 0 dB at 50, +12 dB at 100 */
static float level_db(float k)
{
    return k < 50.0f ? (k - 50.0f) * 0.48f : (k - 50.0f) * 0.24f;
}

static float mix_gain(const float *knobs)
{
    return wvfx_clamp(knobs[K_GAIN] * 0.01f, 0.0f, 1.0f);
}

static float level_gain(const float *knobs)
{
    return wvfx_db(level_db(knobs[K_VOLUME]));
}

/* the three bands, designed again for a tone knob that moved (the original's filters, dsp/biquad.h) */
static void eq_update(struct tonecap_state *s, const float *knobs, int force)
{
    for (int i = 0; i < 3; i++) {
        const float k = knobs[K_BASS + i];
        if (!force && k == s->eq_knob[i])
            continue;
        s->eq_knob[i] = k;
        const float db = tone_db(k);
        switch (i) {
        case 0:  biquad_low_shelf(&s->eq[i].c, 100.0f, 0.70710678f, db); break;
        case 1:  biquad_peak(&s->eq[i].c, 800.0f, 0.7f, db); break;
        default: biquad_high_shelf(&s->eq[i].c, 4000.0f, 0.70710678f, db); break;
        }
        if (k == 50.0f)                     /* not run: it starts again from rest */
            s->eq[i].z = (struct biquad_state){0, 0, 0, 0};
    }
}

/* The capture over the newest input: taps[i] times the input i frames ago. The line is circular, so the taps run
   back from pos to 0 and then from the line's end to pos + 1, in two runs with no wrap in the inner loops. */
static inline float fir(struct tonecap_state *s, float x)
{
    float *line = s->line;
    const float *t = s->taps;
    const int p = s->pos;
    float y = 0.0f;
    int i = 0;
    line[p] = x;
    for (int k = p; k >= 0; k--)
        y += t[i++] * line[k];
    for (int k = TCAP_TAPS - 1; k > p; k--)
        y += t[i++] * line[k];
    s->pos = p + 1 < TCAP_TAPS ? p + 1 : 0;
    return y;
}

static int init(void *state, void *buffer, const struct wvfx_env *env, const float *knobs)
{
    struct tonecap_state *s = state;
    (void)buffer;
    if (!tcap_is(env->data, env->data_size))
        return -1;
    const struct tcap_header *h = (const struct tcap_header *)env->data;
    const int16_t *taps = (const int16_t *)(const void *)((const uint8_t *)env->data + TCAP_HEADER_SIZE);
    if (h->crc32 != tcap_crc(h, taps))
        return -1;
    for (int i = 0; i < TCAP_TAPS; i++)
        s->taps[i] = (float)taps[i] * TAP_SCALE;
    for (int i = 0; i < TCAP_TAPS; i++)
        s->line[i] = 0.0f;
    s->pos = 0;
    for (int i = 0; i < 3; i++)
        s->eq[i].z = (struct biquad_state){0, 0, 0, 0};
    eq_update(s, knobs, 1);
    s->g_mix = mix_gain(knobs);
    s->g_level = level_gain(knobs);
    return 0;
}

static void process(void *state, const struct wvfx_io *io)
{
    struct tonecap_state *s = state;
    const int n = io->frames;
    if (!io->enabled || n <= 0 || n > WVFX_MAX_FRAMES)
        return;
    eq_update(s, io->knobs, 0);             /* the poll has usually done it: a knob that arrives with the block */
    const float tm = mix_gain(io->knobs), tl = level_gain(io->knobs);
    const float inv = 1.0f / (float)n;
    const float dm = (tm - s->g_mix) * inv, dl = (tl - s->g_level) * inv;
    float mix = s->g_mix, lev = s->g_level;
    for (int f = 0; f < n; f++) {
        const float dry = (io->io[2 * f] + io->io[2 * f + 1]) * 0.5f;
        float y = fir(s, dry);
        for (int i = 0; i < 3; i++) {       /* direct form I, as the original's filters */
            if (s->eq_knob[i] == 50.0f)     /* 0 dB: not run */
                continue;
            struct tc_band *q = &s->eq[i];
            const float v = y, y1 = q->z.y1, y2 = q->z.y2;
            y = (q->c.b0 * v + q->c.b1 * q->z.x1 + q->c.b2 * q->z.x2 - q->c.a1 * y1 - q->c.a2 * y2) / q->c.a0;
            q->z.x2 = q->z.x1;
            q->z.x1 = v;
            q->z.y2 = y1;
            q->z.y1 = y;
        }
        mix += dm;
        lev += dl;
        const float out = (y * mix + dry * (1.0f - mix)) * lev;
        io->io[2 * f] = out;
        io->io[2 * f + 1] = out;
    }
    s->g_mix = tm;
    s->g_level = tl;
}

static int poll(void *state, const float *knobs)
{
    struct tonecap_state *s = state;
    const int changed = knobs[K_BASS] != s->eq_knob[0] || knobs[K_MIDDLE] != s->eq_knob[1] ||
                        knobs[K_TREBLE] != s->eq_knob[2];
    if (changed)
        eq_update(s, knobs, 0);
    return changed;
}

const struct wvfx_desc tonecap_block = {
    .magic = WVFX_MAGIC,
    .abi = WVFX_ABI,
    .id = WVFX_ID(WVFX_CLONE, 1),
    .menu = WVFX_CLONE,
    .nparams = 0,
    .flags = WVFX_ENGINE | WVFX_INHERIT,
    .name = "Tone Capture",
    .category = "",
    .params = 0,
    .state_size = sizeof(struct tonecap_state),
    .buffer_size = 0,
    .init = init,
    .process = process,
    .poll = poll,
};
