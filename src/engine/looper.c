#include "engine/looper.h"
#include "engine/drums.h"
#include "platform/sdram.h"
#include <string.h>

#define HALF_SAMPLES   (LOOPER_SAMPLES / 2)    /* 0x3BC000: the loop's part when undo is on */
#define REC_SCALE      109.22666931152344f     /* 32768 / 300 (DAT_0002BA98) */
#define PLAY_SCALE     9.155273232863692e-07f  /* 300 / 32768 / 1e4 (DAT_0002BA9C) */
#define TRIGGER_LEVEL  0.008f
#define MERGE_BLOCK    256                      /* samples merged as a unit */
#define MERGE_BLOCKS   (HALF_SAMPLES / MERGE_BLOCK)
#define MERGE_PER_CALL 16                       /* merged per audio block besides the part being played */
#define WAVE_SHIFT     9                        /* the waveform: one peak per 512 samples of the buffer */
#define WAVE_BINS      (LOOPER_SAMPLES >> WAVE_SHIFT)
#define RATE           44100.0f
#define Q              16                       /* playback position: frame + Q16 fraction (half speed) */
#define ONE            (1u << Q)
#define PREROLL        8192u                    /* frames of input kept while empty and synced */
#define LATE_MAX       6615u                    /* 150 ms: a start this late after a drum beat counts from it */
#define FADE_IN        64u                      /* frames: the pre-roll's start fades in */
#define WAIT_REC       1
#define WAIT_PLAY      2

#ifdef WAVEOD_HOST
#define LOOPER_MEM
#else
#define LOOPER_MEM __attribute__((section(".looper"), aligned(32)))
#endif

static int16_t buffer[LOOPER_SAMPLES] LOOPER_MEM;

/* peaks (|sample| >> 7) of the loop and of the last overdub, for the screen (OCRAM: the SDRAM is full) */
static uint8_t wave_base[WAVE_BINS], wave_layer[WAVE_BINS];

static inline void peak(uint8_t *bins, uint32_t i, int32_t v)
{
    uint8_t a = (uint8_t)((v < 0 ? -v : v) >> 7), *p = &bins[i >> WAVE_SHIFT];
    if (!(i & ((1u << WAVE_SHIFT) - 1)))
        *p = 0;                             /* the bin's first sample: it starts again */
    if (a > *p)
        *p = a;
}

static inline void peak_max(uint8_t *bins, uint32_t i, int32_t v)
{
    uint8_t a = (uint8_t)((v < 0 ? -v : v) >> 7), *p = &bins[i >> WAVE_SHIFT];
    if (a > *p)
        *p = a;
}

static struct {
    volatile uint8_t cmd, armed, undo_req;
    uint8_t auto_rec;                   /* +0x101: recording waits for the input (main loop only) */
    volatile uint8_t state, place, channels;
    uint8_t want_place, want_undo;
    uint8_t layer_present, layer_hidden;
    int16_t *layer;                     /* last overdub, 0 without undo */
    uint32_t max;                       /* frames */
    volatile uint32_t pos, len;         /* frames */
    float rec_target, rec_gain, play_target, play_gain;
    float env;
    /* merging the overdub before last into the loop: once per block of the layer, by the interrupt */
    uint8_t merging;
    uint8_t discard;                    /* the old layer was taken back: drop it instead of adding it */
    uint32_t merge_next;
    uint8_t merged[MERGE_BLOCKS];

    /* waveod's: tempo sync, half speed, reverse */
    volatile uint8_t sync, want_rev, want_half;
    volatile uint16_t bpm;              /* the effects' tempo: the beat while the drums do not play */
    uint8_t rev, half;                  /* in effect */
    uint8_t pending;                    /* a speed / direction change waits for the synced loop's next beat */
    volatile uint8_t wait;              /* WAIT_REC / WAIT_PLAY: a start waits for the drums' next beat */
    uint8_t drums;                      /* the drums play (this block) */
    uint32_t since;                     /* frames from the drums' last beat to this block */
    double beat;                        /* frames a beat (this block) */
    uint32_t close_at;                  /* recording a synced loop: its length, recorded up to before it plays */
    uint8_t close_to;                   /* and the state it goes to then */
    volatile uint16_t beats;            /* the loop's length in beats, 0 = not synced */
    double excess;                      /* len - beats x beat (0..1): paid back by a frame shorter pass */
    double carry;                       /* how far the passes so far are past the beats, frames */
    uint32_t end;                       /* frames this pass plays: len, or len - 1 paying back */
    uint32_t phase;                     /* Q16 fraction of pos */
    float hold[2];                      /* half speed overdub: the frame's first input */
    volatile uint16_t cycle;            /* passes */
    uint32_t ring, ring_fill;           /* the pre-roll: next frame, frames held */
} lp;

/* the buffer is lent (looper_borrow): the interrupt leaves the looper alone */
static volatile uint8_t lent;

SDRAM_FUNC void *looper_borrow(uint32_t *bytes)
{
    lent = 1;
    lp.cmd = LOOP_CMD_CLEAR;                /* taken when the buffer comes back: the loop is gone */
    *bytes = sizeof buffer;
    return buffer;
}

void looper_return(void)
{
    lp.cmd = LOOP_CMD_CLEAR;
    lent = 0;
}

SDRAM_FUNC void looper_init(void)
{
    memset(&lp, 0, sizeof lp);
    lp.channels = 1;
    lp.max = LOOPER_SAMPLES;
    lp.bpm = 120;
    looper_set(100, 100, 0, 1);
}

SDRAM_FUNC void looper_set(int rec_level, int play_level, int post, int undo)
{
    lp.rec_target = (float)(rec_level < 0 ? 0 : rec_level > 100 ? 100 : rec_level) * REC_SCALE;
    lp.play_target = (float)(play_level < 0 ? 0 : play_level > 100 ? 100 : play_level) * PLAY_SCALE;
    lp.want_place = (uint8_t)(post != 0);
    lp.want_undo = (uint8_t)(undo != 0);
}

void looper_set_sync(int on)
{
    lp.sync = (uint8_t)(on != 0);
}

void looper_set_tempo(int bpm)
{
    lp.bpm = (uint16_t)(bpm < 40 ? 40 : bpm > 300 ? 300 : bpm);
}

void looper_reverse(int on)
{
    lp.want_rev = (uint8_t)(on != 0);
}

void looper_half(int on)
{
    lp.want_half = (uint8_t)(on != 0);
}

void looper_command(int cmd)
{
    lp.cmd |= (uint8_t)cmd;
}

void looper_arm(int on)
{
    if (on)
        lp.env = 0.0f;
    lp.armed = (uint8_t)(on != 0);
}

void looper_set_auto(int on)
{
    lp.auto_rec = (uint8_t)(on != 0);
}

int looper_auto(void)
{
    return lp.auto_rec;
}

void looper_undo(void)
{
    lp.undo_req = 1;
}

SDRAM_FUNC void looper_status(struct looper_status *out)
{
    out->state = lp.state;
    out->place = lp.place;
    out->armed = lp.armed;
    out->layer = lp.layer_present ? (lp.layer_hidden ? 2 : 1) : 0;
    out->pos = lp.pos;
    out->len = lp.len;
    out->max = lp.max;
    out->wait = lp.wait != 0;
    out->rev = lp.want_rev;
    out->half = lp.want_half;
    out->sync = lp.sync;
    out->beats = lp.beats;
    out->cycle = lp.cycle;
}

SDRAM_FUNC void looper_wave(uint8_t *out, int columns, uint32_t span)
{
    uint32_t c = lp.channels ? lp.channels : 1, n = span * c, len = (lp.state == LOOP_REC ? lp.pos : lp.len) * c;
    int layer = lp.layer && lp.layer_present && !lp.layer_hidden;
    for (int x = 0; x < columns; x++) {
        uint32_t i0 = (uint32_t)((uint64_t)n * (uint32_t)x / (uint32_t)columns);
        uint32_t i1 = (uint32_t)((uint64_t)n * (uint32_t)(x + 1) / (uint32_t)columns);
        uint8_t m = 0;
        if (i1 > len)
            i1 = len;
        for (uint32_t b = i0 >> WAVE_SHIFT; (b << WAVE_SHIFT) < i1 && b < WAVE_BINS; b++) {
            uint8_t v = wave_base[b], l = layer ? wave_layer[b] : 0;
            v = l > v ? l : v;
            m = v > m ? v : m;
        }
        out[x] = m;
    }
}

static inline int16_t sat16(int32_t v)
{
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

/* the layer of merge block b goes into the loop (or away) */
static void merge_block(uint32_t b)
{
    if (lp.merged[b])
        return;
    lp.merged[b] = 1;
    uint32_t i0 = b * MERGE_BLOCK, i1 = i0 + MERGE_BLOCK;
    for (uint32_t i = i0; i < i1; i++) {
        if (!lp.discard)
            buffer[i] = sat16(buffer[i] + lp.layer[i]);
        lp.layer[i] = 0;
    }
    uint32_t w = i0 >> WAVE_SHIFT;          /* the sum's peak, near enough: the louder of the two */
    if (!lp.discard && wave_layer[w] > wave_base[w])
        wave_base[w] = wave_layer[w];
    if (!(i1 & ((1u << WAVE_SHIFT) - 1)))
        wave_layer[w] = 0;
}

/* samples [from, from + n) */
static void merge_range(uint32_t from, uint32_t n)
{
    if (!lp.merging || !n)
        return;
    for (uint32_t b = from / MERGE_BLOCK, e = (from + n - 1) / MERGE_BLOCK; b <= e && b < MERGE_BLOCKS; b++)
        merge_block(b);
}

/* `count` frames from `first` on in the playing direction, round the loop's end */
static void merge_frames(uint32_t first, uint32_t count, int rev)
{
    uint32_t c = lp.channels, len = lp.len;
    if (!lp.merging || !len || first >= len)
        return;
    if (count > len)
        count = len;
    if (!rev) {
        uint32_t n = len - first < count ? len - first : count;
        merge_range(first * c, n * c);
        merge_range(0, (count - n) * c);
    } else {
        uint32_t n = first + 1 < count ? first + 1 : count;
        merge_range((first + 1 - n) * c, n * c);
        merge_range((len - (count - n)) * c, (count - n) * c);
    }
}

static void merge_background(void)
{
    if (!lp.merging)
        return;
    uint32_t blocks = (lp.len * lp.channels + MERGE_BLOCK - 1) / MERGE_BLOCK;
    for (int k = 0; k < MERGE_PER_CALL && lp.merge_next < blocks; k++)
        merge_block(lp.merge_next++);
    if (lp.merge_next >= blocks)
        lp.merging = 0;
}

static void start_dub(void)
{
    if (lp.layer && lp.layer_present) {         /* the overdub before goes into the loop as this one runs */
        lp.merging = 1;
        lp.discard = lp.layer_hidden;
        lp.merge_next = 0;
        memset(lp.merged, 0, sizeof lp.merged);
    }
    lp.layer_present = lp.layer != 0;
    lp.layer_hidden = 0;
    lp.hold[0] = lp.hold[1] = 0.0f;
    lp.state = LOOP_DUB;
}

/* ---------------------------------------------------------------- position */

/* a pass ended (lp.end frames), the next one starts: a synced loop is a fraction of a frame longer than its beats,
   so the next pass is a frame shorter whenever that keeps the passes within half a frame of the beats */
static void pass(void)
{
    lp.cycle++;
    if (lp.beats) {
        lp.carry += (double)lp.end - ((double)lp.len - lp.excess);
        lp.end = lp.carry + lp.excess > 0.5 ? lp.len - 1 : lp.len;
    } else {
        lp.end = lp.len;
    }
}

/* t output frames into a pass from its start (forwards: frame 0, backwards: the last frame) */
static void seek(uint32_t t)
{
    uint64_t d = (uint64_t)t * (lp.half ? ONE / 2 : ONE);
    uint32_t whole = (uint32_t)(d >> Q) % lp.end, frac = (uint32_t)d & (ONE - 1);
    if (!lp.rev) {
        lp.pos = whole;
        lp.phase = frac;
    } else if (!frac) {
        lp.pos = lp.end - 1 - whole;
        lp.phase = 0;
    } else {
        lp.pos = whole + 2 <= lp.end ? lp.end - 2 - whole : lp.end - 1;
        lp.phase = ONE - frac;
    }
}

static inline void advance(uint32_t *pos, uint32_t *ph, uint32_t step)
{
    if (!lp.rev) {
        *ph += step;
        *pos += *ph >> Q;
        *ph &= ONE - 1;
        if (*pos >= lp.end) {
            *pos -= lp.end;
            pass();
        }
    } else if (*ph >= step) {
        *ph -= step;
    } else {
        *ph += ONE - step;
        if (*pos == 0) {
            pass();
            *pos = lp.end - 1;
        } else {
            (*pos)--;
        }
    }
}

static void apply_modes(void)
{
    if (lp.half && !lp.want_half)
        lp.phase = 0;                       /* back to whole frames */
    lp.rev = lp.want_rev;
    lp.half = lp.want_half;
    lp.pending = 0;
    lp.hold[0] = lp.hold[1] = 0.0f;
}

/* a synced loop: frame pos starts one of its beats in the playing direction */
static int at_beat(uint32_t pos)
{
    if (lp.rev && pos + 1 >= lp.end)
        return 1;
    float bf = (float)((double)lp.len - lp.excess) / (float)lp.beats;
    float p = (float)(lp.rev ? pos + 1 : pos), k = (float)(int)(p / bf + 0.5f), d = p - k * bf;
    return d < 0.5f && d > -0.5f;
}

/* ---------------------------------------------------------------- starting and closing */

/* REC from empty, PLAY from stopped: synced with running drums they start on a beat, and a start up to a quarter
   beat (at most LATE_MAX) after one counts from it; *late = frames since that beat */
static int on_beat(uint32_t *late)
{
    *late = 0;
    if (!lp.sync || !lp.drums)
        return 1;
    uint32_t window = (uint32_t)(lp.beat * 0.25);
    if (window > LATE_MAX)
        window = LATE_MAX;
    if (lp.since > window)
        return 0;
    *late = lp.since;
    return 1;
}

static void start_rec(uint32_t late)
{
    lp.pos = 0;
    lp.layer_present = 0;
    lp.rec_gain = 0.0f;
    lp.state = LOOP_REC;
    lp.wait = 0;
    lp.close_at = 0;
    lp.beats = 0;
    if (!late)
        return;
    /* the frames since the beat: what the pre-roll holds of them (it fades in), silence before */
    uint32_t c = lp.channels, base = lp.max - PREROLL, held = late < lp.ring_fill ? late : lp.ring_fill;
    uint32_t r = (lp.ring + PREROLL - held) % PREROLL;
    for (uint32_t f = 0; f < late; f++) {
        uint32_t j = f + held - late;       /* frame of the pre-roll's part, valid when f >= late - held */
        float g = f + held < late ? 0.0f : j < FADE_IN ? (float)j / (float)FADE_IN : 1.0f;
        for (uint32_t k = 0; k < c; k++) {
            uint32_t i = f * c + k;
            buffer[i] = g ? (int16_t)((float)buffer[(base + r) * c + k] * g) : 0;
            peak(wave_base, i, buffer[i]);
            if (lp.layer) {
                lp.layer[i] = 0;
                peak(wave_layer, i, 0);
            }
        }
        if (f + held >= late)
            r = (r + 1) % PREROLL;
    }
    lp.pos = late;
    lp.rec_gain = lp.rec_target;
}

static void start_play(uint32_t late)
{
    lp.play_gain = 0.0f;
    lp.state = LOOP_PLAY;
    lp.wait = 0;
    lp.end = lp.len;
    lp.carry = 0.0;
    seek(late);
}

/* the recording closed at len frames, `at` frames played into the next pass already (recorded past len) */
static void loop_start(uint32_t len, uint32_t at, uint8_t to)
{
    apply_modes();
    if (to == LOOP_DUB && at && !lp.rev && !lp.half) {     /* what was played past the end is the overdub's start */
        uint32_t c = lp.channels;
        for (uint32_t i = 0; i < at * c; i++) {
            int16_t *dst = lp.layer ? &lp.layer[i] : &buffer[i];
            *dst = sat16(*dst + buffer[len * c + i]);
            peak_max(lp.layer ? wave_layer : wave_base, i, *dst);
        }
    }
    lp.len = len;
    lp.end = len;                           /* the recording was the first pass */
    lp.carry = 0.0;
    lp.close_at = 0;
    pass();
    if (to == LOOP_STOPPED) {
        lp.pos = 0;
        lp.phase = 0;
        lp.state = LOOP_STOPPED;
        return;
    }
    seek(at);
    if (to == LOOP_DUB)
        start_dub();
    else
        lp.state = LOOP_PLAY;
}

static uint32_t ceil_frames(double x)
{
    uint32_t n = (uint32_t)x;
    return (double)n < x ? n + 1 : n;
}

/* REC ends: a free loop here, a synced one at the nearest whole number of beats (recording on up to it, or the
   frames past it played as the next pass) */
static void close_loop(uint8_t to)
{
    uint32_t len = lp.pos;
    if (!len) {
        lp.state = LOOP_EMPTY;
        return;
    }
    if (lp.sync && lp.beat >= 1.0) {
        double b = lp.beat;
        uint32_t n = (uint32_t)((double)len / b + 0.5);
        if (!n)
            n = 1;
        while (n > 1 && ceil_frames(n * b) > lp.max)
            n--;
        uint32_t q = ceil_frames(n * b);
        if (q <= lp.max) {
            lp.beats = (uint16_t)n;
            lp.excess = (double)q - n * b;
            if (q > len) {
                lp.close_at = q;
                lp.close_to = to;
                return;
            }
            loop_start(q, len - q, to);
            return;
        }
    }
    loop_start(len, 0, to);
}

/* the state machine (FUN_0002B98C): commands, settings of an empty looper */
static void step(void)
{
    uint8_t cmd = lp.cmd;
    lp.cmd = 0;
    if (lp.undo_req) {
        lp.undo_req = 0;
        if (lp.state != LOOP_DUB && lp.layer_present)
            lp.layer_hidden = !lp.layer_hidden;
    }
    if (cmd & LOOP_CMD_CLEAR) {
        lp.state = LOOP_EMPTY;
        lp.pos = lp.len = 0;
        lp.layer_present = lp.layer_hidden = 0;
        lp.merging = 0;
        lp.wait = 0;
        lp.close_at = 0;
        lp.beats = 0;
        lp.want_rev = lp.want_half = 0;
        lp.ring_fill = 0;
        lp.armed = 0;                       /* nor does auto record go on waiting for the input */
        cmd = 0;
    }
    if (cmd & LOOP_CMD_STOP) {
        lp.wait = 0;
        lp.armed = 0;
    }
    uint8_t st = lp.state;
    if (lp.want_rev != lp.rev || lp.want_half != lp.half) {
        if ((st == LOOP_PLAY || st == LOOP_DUB) && lp.beats && lp.sync)
            lp.pending = 1;                 /* on the loop's next beat (looper_process) */
        else
            apply_modes();
    } else {
        lp.pending = 0;
    }
    uint32_t late;
    if (st == LOOP_EMPTY) {
        uint32_t max_was = lp.max;
        uint8_t ch_was = lp.channels;
        lp.place = lp.want_place;
        lp.channels = lp.place == LOOP_POST ? 2 : 1;
        lp.layer = lp.want_undo ? buffer + HALF_SAMPLES : 0;
        uint32_t m = lp.want_undo ? HALF_SAMPLES : LOOPER_SAMPLES;
        lp.max = (m - m % 2) / lp.channels;
        if (lp.max != max_was || lp.channels != ch_was)
            lp.ring_fill = 0;
        if ((cmd & (LOOP_CMD_REC | LOOP_CMD_DUB)) || lp.wait == WAIT_REC) {
            if (on_beat(&late))
                start_rec(late);
            else
                lp.wait = WAIT_REC;
        }
        return;
    }
    switch (st) {
    case LOOP_REC:
        if (cmd & (LOOP_CMD_PLAY | LOOP_CMD_DUB | LOOP_CMD_REC | LOOP_CMD_STOP)) {
            uint8_t to = cmd & LOOP_CMD_STOP ? LOOP_STOPPED : cmd & LOOP_CMD_DUB ? LOOP_DUB : LOOP_PLAY;
            if (lp.close_at)                /* closing on the beat already: only where it goes changes */
                lp.close_to = to;
            else
                close_loop(to);
        }
        break;
    case LOOP_PLAY:
        if (cmd & LOOP_CMD_STOP) {
            lp.pos = 0;
            lp.phase = 0;
            lp.state = LOOP_STOPPED;
        } else if (cmd & (LOOP_CMD_DUB | LOOP_CMD_REC)) {
            start_dub();
        }
        break;
    case LOOP_DUB:
        if (cmd & LOOP_CMD_STOP) {
            lp.pos = 0;
            lp.phase = 0;
            lp.state = LOOP_STOPPED;
        } else if (cmd & LOOP_CMD_PLAY) {
            lp.state = LOOP_PLAY;
        }
        break;
    case LOOP_STOPPED:
        if ((cmd & (LOOP_CMD_PLAY | LOOP_CMD_DUB | LOOP_CMD_REC)) || lp.wait == WAIT_PLAY) {
            if (on_beat(&late))
                start_play(late);
            else
                lp.wait = WAIT_PLAY;
        }
        break;
    default:
        break;
    }
}

/* the beat at this block: the drums' while they play, else the effects' tempo */
static void clock(int frames)
{
    struct drum_clock dc;
    drums_clock(&dc);
    lp.drums = dc.running;
    if (dc.running && dc.beat_frames >= 1.0f) {
        lp.beat = dc.beat_frames;
        lp.since = dc.beat ? 0 : lp.since < 0x40000000u ? lp.since + (uint32_t)frames : lp.since;
    } else {
        lp.drums = 0;
        lp.beat = 44100.0 * 60.0 / (double)(lp.bpm ? lp.bpm : 120);
        lp.since = 0x40000000u;
    }
}

void looper_block(const float *in, int frames)
{
    if (lent)
        return;
    if (lp.armed && (lp.state == LOOP_EMPTY || lp.state == LOOP_PLAY)) {   /* FUN_0002B318: record / overdub */
        float env = lp.env;
        for (int f = 0; f < frames; f++) {
            float x = in[2 * f] < 0 ? -in[2 * f] : in[2 * f];
            env = x + (env - x) * (x > env ? 0.995f : 0.999f);
        }
        lp.env = env;
        if (env > TRIGGER_LEVEL) {
            lp.cmd |= LOOP_CMD_REC;
            lp.armed = 0;
        }
    }
    clock(frames);
    step();
    merge_background();
}

/* ---------------------------------------------------------------- loops from outside */

SDRAM_FUNC int16_t *looper_load_begin(uint32_t *max)
{
    if (lent || lp.state != LOOP_EMPTY || lp.wait || lp.cmd)
        return 0;
    lent = 1;                               /* the interrupt leaves the looper alone (it is not mid-block now) */
    *max = HALF_SAMPLES;
    return buffer;
}

SDRAM_FUNC void looper_load_end(uint32_t frames)
{
    if (frames > HALF_SAMPLES)
        frames = HALF_SAMPLES;
    if (frames) {
        lp.cmd = 0;
        lp.armed = 0;
        lp.wait = 0;
        lp.place = LOOP_PRE;
        lp.channels = 1;
        lp.layer = lp.want_undo ? buffer + HALF_SAMPLES : 0;
        lp.max = lp.want_undo ? HALF_SAMPLES : LOOPER_SAMPLES;
        lp.layer_present = lp.layer_hidden = 0;
        lp.merging = 0;
        lp.close_at = 0;
        lp.beats = 0;
        lp.excess = lp.carry = 0.0;
        lp.rev = lp.half = lp.want_rev = lp.want_half = 0;
        lp.pending = 0;
        lp.pos = lp.phase = 0;
        lp.len = lp.end = frames;
        lp.play_gain = 0.0f;
        lp.ring_fill = 0;
        for (uint32_t i = 0; i < frames; i++) {
            peak(wave_base, i, buffer[i]);
            peak(wave_layer, i, 0);
        }
        if (lp.layer)
            memset(lp.layer, 0, frames * sizeof *lp.layer);
        lp.state = LOOP_PLAY;
    }
    lent = 0;
}

SDRAM_FUNC int looper_read(int16_t *out, uint32_t from, uint32_t count)
{
    uint8_t st = lp.state;
    if (lent || (st != LOOP_PLAY && st != LOOP_STOPPED) || lp.channels != 1 || lp.merging ||
        from > lp.len || count > lp.len - from)
        return -1;
    int layer = lp.layer && lp.layer_present && !lp.layer_hidden;
    for (uint32_t i = 0; i < count; i++)
        out[i] = sat16(buffer[from + i] + (layer ? lp.layer[from + i] : 0));
    return 0;
}

/* ---------------------------------------------------------------- audio */

/* while empty and synced: the last PREROLL frames of the input, at the top of the loop's part */
static void preroll(const float *io, int frames)
{
    uint32_t c = lp.channels, base = lp.max - PREROLL, r = lp.ring;
    for (int f = 0; f < frames; f++) {
        for (uint32_t k = 0; k < c; k++)
            buffer[(base + r) * c + k] = sat16((int32_t)(io[2 * f + k] * lp.rec_target));
        r = (r + 1) % PREROLL;
    }
    lp.ring = r;
    lp.ring_fill = lp.ring_fill + (uint32_t)frames < PREROLL ? lp.ring_fill + (uint32_t)frames : PREROLL;
}

/* frames recorded (less than `frames` when a synced loop closed on its beat, or the buffer is full) */
static int record(const float *io, int frames)
{
    int c = lp.channels;
    float rg = lp.rec_gain, rs = (lp.rec_target - rg) / (float)frames;
    uint32_t pos = lp.pos, stop = lp.close_at ? lp.close_at : lp.max;
    int f = 0;
    for (; f < frames && pos < stop; f++) {
        rg += rs;
        for (int k = 0; k < c; k++) {
            uint32_t i = pos * (uint32_t)c + (uint32_t)k;
            buffer[i] = sat16((int32_t)(io[2 * f + k] * rg));
            peak(wave_base, i, buffer[i]);
            if (lp.layer) {
                lp.layer[i] = 0;
                peak(wave_layer, i, 0);
            }
        }
        pos++;
    }
    lp.pos = pos;
    lp.rec_gain = lp.rec_target;
    if (pos >= stop) {
        if (lp.close_at)
            loop_start(lp.close_at, 0, lp.close_to);
        else                                /* full: play what was recorded */
            lp.cmd |= LOOP_CMD_PLAY;
    }
    return f;
}

static void play(float *io, int frames)
{
    uint8_t st = lp.state;
    int c = lp.channels, dub = st == LOOP_DUB;
    float rg = lp.rec_gain, rs = (lp.rec_target - rg) / (float)frames;
    float pg = lp.play_gain, ps = (lp.play_target - pg) / (float)frames;
    uint32_t pos = lp.pos, ph = lp.phase;
    if (lp.merging) {                       /* what this block reads and writes: merged first */
        uint32_t span = (uint32_t)frames + 2;
        if (lp.pending) {
            merge_frames(pos, span, 0);
            merge_frames(pos, span, 1);
        } else {
            merge_frames(pos, lp.half ? span / 2 + 2 : (uint32_t)frames, lp.rev);
        }
    }
    int show_layer = lp.layer && lp.layer_present && !lp.layer_hidden;
    int16_t *dst = lp.layer ? lp.layer : buffer;
    uint8_t *bins = lp.layer ? wave_layer : wave_base;
    for (int f = 0; f < frames; f++) {
        if (lp.pending && !ph && at_beat(pos))
            apply_modes();
        pg += ps;
        rg += rs;
        uint32_t i0 = pos * (uint32_t)c, i1 = i0;
        if (ph)                             /* between this frame and the next (round the end) */
            i1 = (pos + 1 >= lp.end ? 0 : pos + 1) * (uint32_t)c;
        float fr = (float)ph * (1.0f / (float)ONE);
        for (int k = 0; k < c; k++) {
            int32_t v = buffer[i0 + k] + (show_layer ? lp.layer[i0 + k] : 0);
            float in = io[2 * f + k], out;
            if (!ph) {
                out = (float)v * pg;
            } else {
                int32_t w = buffer[i1 + k] + (show_layer ? lp.layer[i1 + k] : 0);
                out = ((float)v + (float)(w - v) * fr) * pg;
            }
            if (dub) {
                uint32_t i = i0 + (uint32_t)k;
                int32_t add = 0, write = 1;
                if (!lp.half) {
                    add = (int32_t)(in * rg);
                } else if (!ph) {           /* half speed: a frame is heard twice, written once, the mean */
                    lp.hold[k] = in * rg;
                    write = 0;
                } else {
                    add = (int32_t)((lp.hold[k] + in * rg) * 0.5f);
                    i = (lp.rev ? i1 : i0) + (uint32_t)k;   /* backwards the second time is the frame after */
                }
                if (write) {
                    dst[i] = sat16(dst[i] + add);
                    peak_max(bins, i, dst[i]);
                }
            }
            if (c == 1) {
                io[2 * f] += out;
                io[2 * f + 1] += out;
            } else {
                io[2 * f + k] += out;
            }
        }
        advance(&pos, &ph, lp.half ? ONE / 2 : ONE);
    }
    lp.pos = pos;
    lp.phase = ph;
    lp.play_gain = lp.play_target;
    lp.rec_gain = lp.rec_target;
}

void looper_process(float *io, int frames, int place)
{
    if (lent)
        return;
    if (place != lp.place)
        return;
    uint8_t st = lp.state;
    if (st == LOOP_EMPTY) {
        if (lp.sync)
            preroll(io, frames);
        return;
    }
    if (st == LOOP_REC) {
        int f = record(io, frames);
        if (f < frames && (lp.state == LOOP_PLAY || lp.state == LOOP_DUB))
            play(io + 2 * f, frames - f);
        return;
    }
    if (st == LOOP_PLAY || st == LOOP_DUB)
        play(io, frames);
}
