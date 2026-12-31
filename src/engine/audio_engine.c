#include "engine/audio_engine.h"
#include "engine/modulators.h"
#include "dsp/biquad.h"
#include "dsp/global_eq.h"
#include "dsp/io_filter.h"
#include "engine/drums.h"
#include "engine/capture_monitor.h"
#include "engine/latency.h"
#include "engine/level_taps.h"
#include "engine/looper.h"
#include "engine/overload.h"
#include "engine/scope.h"
#include "platform/audio.h"
#include "platform/sdram.h"                 /* the main loop's setters: SDRAM, not ITCM */
#include "platform/time.h"
#include "usb/usb_audio.h"
#include <string.h>

#define FULL_SCALE      980586112.0f        /* 0x4E69CA3A in the original loop */
#define IN_SCALE        (1.0f / FULL_SCALE)
#define CONV_SCALE      2147483648.0f       /* the converters' full scale: a sample of 1.0 is 6.8 dB below it */
#define PRESET_RMS_K    (AUDIO_FRAMES / (44100.0f * 0.3f))  /* the PRESET meter's mean square: 300 ms, per block */
#define GAIN_STEP       0.01f               /* input / AUX gain change per block (DAT_00032230) */
#define AUX_STEP        0.125f              /* AUX IN leaving / joining the outputs, per block (12 ms in all) */
#define SUSPEND_WAIT_MS 30
#define TUNER_RING      2048                /* guitar samples at 22.05 kHz for the tuner (93 ms) */

/* spillover */
#define SPILL_TAILS     2                   /* the one ringing out and the one being cut (rapid changes) */
#define SPILL_IN_FADE   4                   /* blocks the guitar takes to leave the old preset (5.8 ms) */
/* The whole old chain runs until the slots before its tails are silent (their output under SPILL_FLOOR for
   SPILL_STILL blocks; an amp, its cab and EQ take 100-300 ms) or SPILL_DRAIN_MS have passed (a block with a
   noise of its own), and only then the tails alone: earlier, what those slots still put out would be lost */
#define SPILL_DRAIN_MS  300
#define SPILL_STILL     4
#define SPILL_CUT       4                   /* blocks to fade out a tail cut by the next change */
#define SPILL_END_MS    1000                /* the fade at the end of the time allowed */
#define SPILL_QUIET_MS  2500                /* silence this long ends a tail (longer than the delays' repeats) */
#define SPILL_FLOOR     1e-5f               /* -100 dB of full scale */
#define SPILL_CPU_MS    1.05f               /* a slower block cuts the tails (the overload guard counts 1.25) */
#define SPILL_SPARE_MS  0.10f               /* less than that for a tail the next preset can take over whole */
#define SPILL_DRY_RUNS  3                   /* blocks of silence that measure a preset; the first one, with cold caches, does
                                               not count */
enum { SPILL_FIT_TAIL = 1, SPILL_FIT_CUT };
#define BLOCKS_OF_MS(ms) ((uint32_t)((ms) * (float)AUDIO_RATE / (1000.0f * AUDIO_FRAMES)) + 1u)

struct spill {
    struct chain *volatile chain;           /* 0 = free; a copy of the chain that ran (chain_tail) */
    uint16_t skip;                          /* slots left out after the drain */
    uint32_t blocks, quiet, still;
    float level_l, level_r;                 /* the old preset's volume / pan */
    float gain, step;                       /* 1, down by `step` per block when it ends */
    uint8_t whole;                          /* the last block ran the slots left out too */
    uint8_t ending;                         /* the drain ends early: blocks left of the fade of the slots left out */
};

/* input level -20..+20 dB (FUN_00026C0C, table 0x47070) */
static const float level_db[41] = {
    0.10000000149011612f, 0.11220184713602066f, 0.1258925348520279f, 0.1412537544965744f, 0.15848931670188904f,
    0.17782793939113617f, 0.19952623546123505f, 0.223872110247612f, 0.25118863582611084f, 0.2818382978439331f,
    0.3162277638912201f, 0.3548133969306946f, 0.3981071710586548f, 0.4466835856437683f, 0.5011872053146362f,
    0.5623413324356079f, 0.6309573650360107f, 0.7079457640647888f, 0.7943282127380371f, 0.8912509083747864f,
    1.0f, 1.1220184564590454f, 1.258925437927246f, 1.4125375747680664f, 1.5848932266235352f,
    1.778279423713684f, 1.9952622652053833f, 2.2387211322784424f, 2.5118863582611084f, 2.818382978439331f,
    3.1622776985168457f, 3.5481338500976562f, 3.981071710586548f, 4.466835975646973f, 5.011872291564941f,
    5.6234130859375f, 6.309573650360107f, 7.079457759857178f, 7.943282127380371f, 8.912508964538574f, 10.0f,
};

static struct {
    struct chain *chain;
    float cycles_to_ms;
    volatile uint8_t want_run;              /* main loop -> interrupt */
    volatile uint8_t running;               /* interrupt -> main loop */
    float in_gain, in_target;               /* input level */
    float aux_gain, aux_target;             /* AUX IN level */
    float aux_direct;                       /* AUX IN straight to the outputs, 1..0 (0: a row of the chain plays it) */
    uint8_t aux_chain;                      /* the chain last run had AUX IN as a row's source */
    float rec_gain, rec_target;             /* USB recording level (channels 1 / 2) */
    float mon_gain, mon_target;             /* USB playback into the outputs */
    volatile uint8_t usb_rec_aux, usb_rec_wet[2];
    float preset_l, preset_r;               /* preset volume / pan: targets and current gains */
    float level_l, level_r;
    float preset_ms;                        /* the preset's mean square, 300 ms (the PRESET meter) */
    /* MASTER, the jacks' volumes and the outputs MASTER scales, main loop -> interrupt as one: the main loop fills
       the copy the interrupt is not reading, then flips `jacks_at` (as cabir_poll hands over its spectra), so a
       block never meets a new mask with an old knob or volume */
    struct engine_jacks jacks[2];
    volatile uint8_t jacks_at;
    float out_l, out_r, out_s;              /* L / R: (MASTER) x volume x output fade x full scale, FX send: (MASTER) x
                                               volume x full scale; current */
    float jret;                             /* the FX return's volume, current */
    float fade;                             /* the chain's output, 0..1, ramps in after a resume */
    uint8_t mon_was;                        /* the capture screen's A/B played the last block */
    float out_fade;                         /* the output, 0..1: down with the chain, up while a tail rings */
    struct spill spill[SPILL_TAILS];
    struct chain *volatile spill_req;       /* main loop -> interrupt: take this tail */
    volatile uint8_t spill_stop;            /* main loop -> interrupt: cut every tail */
    volatile uint8_t spill_on;              /* interrupt: tails running */
    volatile uint8_t spill_wild;            /* the last tail ran away: its modules are not to be used again */
    volatile uint8_t spill_fit;             /* main loop -> interrupt: SPILL_FIT_x, room for the next preset */
    volatile uint32_t irq_cycles;           /* the cycles the blocks have taken, all together (engine_spill_fit) */
    uint32_t spill_max;                     /* blocks a tail may ring (0 = no spillover) */
    float spill_in[2 * AUDIO_FRAMES], spill_aux[2 * AUDIO_FRAMES];   /* the input of this block */
    float eq_in[2 * AUDIO_FRAMES];          /* the global EQ's input, for the analyser */
    float spill_io[2 * AUDIO_FRAMES], spill_tmp[2 * AUDIO_FRAMES];
    float spill_send[2 * AUDIO_FRAMES], spill_ret[2 * AUDIO_FRAMES], spill_auxin[2 * AUDIO_FRAMES];
    float *spill_extra[3];
    float spill_mix[2 * AUDIO_FRAMES];      /* the tails' sum, added after the preset level */
    volatile uint8_t no_cab;                /* CAB_OFF_x */
    volatile uint8_t eq_on;
    volatile uint8_t eq_outs;               /* the outputs the global EQ is on: GEQ_OUT_* bits */
    float eq_params[EQ_PARAMS];
    struct global_eq eq;
    struct biquad_state in_state[2], out_state[2], send_state[2];
    struct engine_stats stats;
    struct overload_guard guard;
    volatile uint8_t overloaded;            /* interrupt -> main loop: the guard switched the chain off */
    volatile uint8_t runaway;               /* interrupt -> main loop: the chain is silenced, a block of it ran away */
    float io[2 * AUDIO_FRAMES];
    float aux[2 * AUDIO_FRAMES];
    float fx_send[2 * AUDIO_FRAMES];
    float fx_return[2 * AUDIO_FRAMES];
    float aux_in[2 * AUDIO_FRAMES];         /* AUX IN at the AUX level: straight to the outputs */
    float aux_row[2 * AUDIO_FRAMES];        /* AUX IN as it comes: a row's source (the row has a level of its own) */
    float dry[AUDIO_FRAMES];                /* the filtered guitar alone (USB recording, tuner) */
    float usb_play[USB_PLAY_CHANNELS * AUDIO_FRAMES];
    float usb_rec[USB_REC_CHANNELS * AUDIO_FRAMES];
    float *extra[3];                        /* FX send, FX return, AUX IN: what chain_process takes */
    volatile uint8_t mute;                  /* output silenced (tuner), the chain is not run */
    volatile uint8_t tuner_feed;
    volatile uint32_t tuner_head;           /* written by the interrupt */
    uint32_t tuner_tail;                    /* read by the main loop */
    uint8_t tuner_gap;                      /* the reader lost samples since it last asked (the main loop's) */
    float tuner_odd;                        /* first half of a decimation pair */
    float tuner_ring[TUNER_RING];
    uint32_t sec_t;                         /* the section timer: cycle count at the last mark */
    uint32_t sec_blocks;
    volatile uint8_t sec_reset;             /* main loop -> interrupt */
    uint64_t sec_sum[ENGINE_SECTIONS];
} eng;

static inline float sqrt_f(float x)
{
#if defined(__arm__)
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(x));    /* (no sqrtf in the firmware's libm) */
    return r;
#else
    return __builtin_sqrtf(x);
#endif
}

/* the cycles since the last mark go to section `s` */
static inline void mark(int s)
{
    uint32_t now = time_cycles();
    eng.sec_sum[s] += now - eng.sec_t;
    eng.sec_t = now;
}

uint32_t engine_sections(uint32_t mean[ENGINE_SECTIONS])
{
    uint32_t n = eng.sec_blocks;
    for (int s = 0; s < ENGINE_SECTIONS; s++)
        mean[s] = n ? (uint32_t)(eng.sec_sum[s] / n) : 0;      /* a block may land in between: harmless */
    return n;
}

void engine_sections_reset(void)
{
    eng.sec_reset = 1;
}

void engine_set_core_hz(uint32_t core_hz)
{
    if (core_hz)
        eng.cycles_to_ms = 1000.0f / (float)core_hz;
}

/* these are the main loop's: SDRAM (the ITCM is the audio path's) */
SDRAM_FUNC void engine_init(struct chain *chain, uint32_t core_hz)
{
    memset(&eng, 0, sizeof eng);
    eng.chain = chain;
    eng.cycles_to_ms = core_hz ? 1000.0f / (float)core_hz : 0.0f;
    eng.jacks[0] = (struct engine_jacks){ .master = 0.5f, .ret = 1.0f, .out = { 1.0f, 1.0f, 1.0f }, .knob = 3 };
    eng.jret = 1.0f;
    eng.out_s = FULL_SCALE;                 /* the send has no fade in: as it always went out */
    eng.preset_l = eng.preset_r = 1.0f;
    eng.in_target = eng.in_gain = 1.0f;
    eng.aux_target = eng.aux_gain = 0.5f;
    eng.aux_direct = 1.0f;
    eng.rec_target = eng.rec_gain = eng.mon_target = eng.mon_gain = 1.0f;
    for (int k = 0; k < EQ_PARAMS; k++)
        eng.eq_params[k] = eq_param_ranges[k].def;
    global_eq_init(&eng.eq);
    eng.eq_outs = GEQ_OUT_DEFAULT;
    eng.extra[0] = eng.fx_send;
    eng.extra[1] = eng.fx_return;
    eng.extra[2] = eng.aux_row;
    eng.spill_extra[0] = eng.spill_send;    /* a tail's FX send goes nowhere, its return is silent (a row fed by
                                               the return: it leaves as the guitar does) */
    eng.spill_extra[1] = eng.spill_ret;
    eng.spill_extra[2] = eng.spill_auxin;   /* AUX IN leaves a tail as the guitar does */
}

void engine_set_input_level(int db)
{
    eng.in_target = level_db[(db < -20 ? -20 : db > 20 ? 20 : db) + 20];
}

void engine_set_aux_level(int percent)
{
    eng.aux_target = (float)(percent < 0 ? 0 : percent > 100 ? 100 : percent) * 0.01f;
}

SDRAM_FUNC void engine_set_usb(int rec_db, int mon_db, int rec_aux, int wet_l, int wet_r)
{
    eng.rec_target = level_db[(rec_db < -20 ? -20 : rec_db > 20 ? 20 : rec_db) + 20];
    eng.mon_target = level_db[(mon_db < -20 ? -20 : mon_db > 20 ? 20 : mon_db) + 20];
    eng.usb_rec_aux = (uint8_t)(rec_aux != 0);
    eng.usb_rec_wet[0] = (uint8_t)(wet_l != 0);
    eng.usb_rec_wet[1] = (uint8_t)(wet_r != 0);
}

void engine_set_no_cab(int left, int right)
{
    eng.no_cab = (uint8_t)((left ? CAB_OFF_L : 0) | (right ? CAB_OFF_R : 0));
}

SDRAM_FUNC void engine_set_global_eq(int on, const float params[EQ_PARAMS])
{
    /* single floats: the interrupt may see a mix of old and new values for one block, which is harmless */
    for (int k = 0; k < EQ_PARAMS; k++)
        eng.eq_params[k] = params[k];
    eng.eq_on = (uint8_t)(on != 0);
}

void engine_set_global_eq_outs(unsigned outs)
{
    eng.eq_outs = (uint8_t)(outs & GEQ_OUT_ALL);
}

static inline float unit(float v)
{
    return v < 0 ? 0 : v > 1 ? 1 : v;
}

/* the jacks' copy the interrupt is not reading becomes `j`, then the one it reads (from its next block) */
SDRAM_FUNC static void jacks_put(const struct engine_jacks *j)
{
    int spare = !eng.jacks_at;
    struct engine_jacks *d = &eng.jacks[spare];
    d->master = unit(j->master);
    d->ret = unit(j->ret);
    for (int k = 0; k < 3; k++)
        d->out[k] = unit(j->out[k]);
    d->knob = (uint8_t)(j->knob & 7u);
    __asm__ volatile("" ::: "memory");      /* written before the flip */
    eng.jacks_at = (uint8_t)spare;
    if (!eng.stats.blocks)                  /* no block yet: the send starts at its level (it has no fade in), not
                                               ramping down from full scale over the first block */
        eng.out_s = (d->knob & 4u ? d->master * d->master : 1.0f) * d->out[2] * FULL_SCALE;
}

SDRAM_FUNC void engine_set_master(float linear)
{
    struct engine_jacks j = eng.jacks[eng.jacks_at];
    j.master = linear;
    jacks_put(&j);
}

SDRAM_FUNC void engine_set_jacks(const struct engine_jacks *j)
{
    jacks_put(j);
}

void engine_set_preset_level(uint8_t volume, int8_t pan)
{
    /* FUN_00026C7C: volume * 0.02 (50 = unity), pan attenuates the opposite side */
    float l = volume * 0.02f, r = l;
    if (pan > 0)
        l *= (100 - pan) * 0.01f;
    else if (pan < 0)
        r *= (pan + 100) * 0.01f;
    eng.preset_l = l;
    eng.preset_r = r;
}
static int tails(void)
{
    int n = 0;
    for (int i = 0; i < SPILL_TAILS; i++)
        n += eng.spill[i].chain != 0;
    return n;
}

void engine_suspend(void)
{
    eng.want_run = 0;
    if (eng.spill_on)
        eng.spill_stop = 1;
    if (audio_streaming()) {                /* let the interrupt finish its fade-out block */
        uint32_t t0 = time_ms();
        while ((eng.running || eng.spill_on) && time_ms() - t0 < SUSPEND_WAIT_MS) {}
    }
    eng.running = 0;
    if (eng.spill_on) {                     /* the interrupt is not running: nothing rings any more */
        for (int i = 0; i < SPILL_TAILS; i++)
            eng.spill[i].chain = 0;
        eng.spill_on = 0;
    }
    eng.spill_stop = 0;
}

void engine_set_spill(uint32_t ms)
{
    eng.spill_max = ms ? BLOCKS_OF_MS(ms) : 0;
}

int engine_spill(struct chain *tail)
{
    if (!eng.spill_max || !audio_streaming() || !eng.want_run || !eng.running || eng.mute || !eng.chain ||
        latency_preset())
        return 0;
    eng.spill_req = tail;
    uint32_t t0 = time_ms();
    while (eng.spill_req && time_ms() - t0 < SUSPEND_WAIT_MS) {}
    if (eng.spill_req) {                    /* the interrupt did not come: as engine_suspend */
        eng.spill_req = 0;
        return 0;
    }
    /* the tail cut by this change must be gone before its side of the pools is loaded again */
    t0 = time_ms();
    while (tails() > 1 && time_ms() - t0 < SUSPEND_WAIT_MS) {}
    return tails() <= 1;                    /* else the caller suspends, which cuts them all */
}

/* a block of `c` in ms, on silence; the blocks the interrupt plays meanwhile are not counted */
SDRAM_FUNC static float dry_run_ms(struct chain *c)
{
    uint32_t most = 0;
    for (int k = 0; k < SPILL_DRY_RUNS; k++) {
        uint32_t t0, a0, t1, a1;
        do {                                /* both from between the same two blocks */
            a0 = eng.irq_cycles;
            t0 = time_cycles();
        } while (a0 != eng.irq_cycles);
        chain_dry_run(c);
        do {
            a1 = eng.irq_cycles;
            t1 = time_cycles();
        } while (a1 != eng.irq_cycles);
        uint32_t t = (t1 - t0) - (a1 - a0);
        if (k && t > most)
            most = t;
    }
    c->profile_reset = 1;                   /* its slots' counts hold the interrupt's blocks */
    return (float)most * eng.cycles_to_ms;
}

/* the tail that rings, not one that is ending; 0 = none */
static struct spill *ringing(void)
{
    for (int i = 0; i < SPILL_TAILS; i++)
        if (eng.spill[i].chain && !eng.spill[i].step)
            return &eng.spill[i];
    return 0;
}

/* no tail runs (cut for the time a block took already while the next preset loaded, too) and the last one was sound */
static int left_whole(void)
{
    return !eng.spill_on && !eng.spill_wild;
}

SDRAM_FUNC int engine_spill_end(void)
{
    if (ringing())
        eng.spill_fit = SPILL_FIT_CUT;
    uint32_t t0 = time_ms();
    while (eng.spill_on && time_ms() - t0 < SUSPEND_WAIT_MS) {}
    return left_whole();
}

SDRAM_FUNC int engine_spill_fit(struct chain *next, int shared)
{
    float limit = shared ? SPILL_CPU_MS - SPILL_SPARE_MS : SPILL_CPU_MS;
    struct spill *s = ringing();
    if (!s)
        return engine_spill_end();
    float cost = dry_run_ms(next);
    struct chain *c = s->chain;
    if (!c || s->step > 0.0f)               /* over meanwhile, or ending by itself */
        return engine_spill_end();
    uint32_t now = 0, kept = 0;             /* the old chain's slots: those running, those its tail keeps */
    for (int i = 0; i < PRESET_SLOTS; i++) {
        uint32_t t = c->slot[i].cyc_last;
        now += c->skip >> i & 1u ? 0 : t;
        kept += s->skip >> i & 1u ? 0 : t;
    }
    float block = eng.stats.block_ms, rest = block - (float)now * eng.cycles_to_ms;
    if (block + cost <= limit)
        return 0;
    if (rest + (float)kept * eng.cycles_to_ms + cost > limit)
        return engine_spill_end();
    eng.spill_fit = SPILL_FIT_TAIL;
    uint32_t t0 = time_ms();
    while (s->chain && *(volatile uint16_t *)&c->skip != s->skip && time_ms() - t0 < SUSPEND_WAIT_MS) {}
    return 0;
}

int engine_spilling(void)
{
    return eng.spill_on;
}

void engine_resume(void)
{
    eng.fade = 0.0f;
    eng.runaway = 0;                        /* the chain was built again */
    eng.want_run = 1;
}

int engine_flash_begin(void)
{
    int reads = eng.chain && eng.chain->flash_data;
    for (int i = 0; i < SPILL_TAILS; i++)
        reads |= eng.spill[i].chain && eng.spill[i].chain->flash_data;
    if (!reads)
        return 0;
    engine_suspend();
    return 1;
}

void engine_flash_end(int suspended)
{
    if (suspended)
        engine_resume();
}

void engine_set_mute(int on)
{
    eng.mute = (uint8_t)(on != 0);
}

void engine_tuner_feed(int on)
{
    eng.tuner_tail = eng.tuner_head;
    eng.tuner_gap = 0;
    eng.tuner_feed = (uint8_t)(on != 0);
}

int engine_tuner_read(float *dst, int max)
{
    uint32_t head = eng.tuner_head;
    if (head - eng.tuner_tail > TUNER_RING) {               /* the reader fell behind: keep the newest */
        eng.tuner_tail = head - TUNER_RING;
        eng.tuner_gap = 1;
    }
    int n = 0;
    while (eng.tuner_tail != head && n < max)
        dst[n++] = eng.tuner_ring[eng.tuner_tail++ & (TUNER_RING - 1)];
    return n;
}

int engine_tuner_gap(void)
{
    int g = eng.tuner_gap;
    eng.tuner_gap = 0;
    return g;
}

/* what engine_stats took since the editor last asked (engine_meters_take) */
static struct { float in, out, preset, worst; } held;

static void hold(const struct engine_stats *st)
{
    held.in = st->in_peak > held.in ? st->in_peak : held.in;
    held.out = st->out_peak > held.out ? st->out_peak : held.out;
    held.preset = st->preset_rms > held.preset ? st->preset_rms : held.preset;
    held.worst = st->worst_ms > held.worst ? st->worst_ms : held.worst;
}

SDRAM_FUNC void engine_meters_take(float *in_peak, float *out_peak, float *preset_rms, float *worst_ms)
{
    struct engine_stats now = eng.stats;    /* and what the screen has not taken yet */
    hold(&now);
    *in_peak = held.in;
    *out_peak = held.out;
    *preset_rms = held.preset;
    *worst_ms = held.worst;
    held.in = held.out = held.preset = held.worst = 0;
}

void engine_stats(struct engine_stats *out)
{
    *out = eng.stats;
    hold(out);
    eng.stats.in_peak = eng.stats.out_peak = eng.stats.preset_rms = 0;
    eng.stats.worst_ms = 0;
}

void engine_stats_peek(struct engine_stats *out)
{
    *out = eng.stats;
}

int engine_overload_take(void)
{
    if (!eng.overloaded)
        return 0;
    eng.overloaded = 0;
    return 1;
}

int engine_runaway(void)
{
    return eng.runaway;
}

/* n words (a multiple of 8) from the DMA buffer (non-cacheable OCRAM) to the stack (DTCM), 32 bytes per LDM: one
   burst on the bus instead of a transaction per word (the block's words: 8.0k -> 3.2k cycles on the pedal; the
   other way, the stores to the transmit buffer staged and copied the same way were slower than straight: they
   are buffered) */
static void copy_words(int32_t *d, const int32_t *s, int n)
{
#if defined(__arm__) && !defined(WAVEOD_HOST)
    for (; n >= 8; n -= 8)
        __asm__ volatile("ldmia %1!, {r4-r6, r8-r12}\n\tstmia %0!, {r4-r6, r8-r12}"    /* not r7 (frame pointer) */
                         : "+r"(d), "+r"(s) : : "r4", "r5", "r6", "r8", "r9", "r10", "r11", "r12", "memory");
#else
    memcpy(d, s, sizeof(int32_t) * (unsigned)n);
#endif
}

/* v >= 2147483520 ? INT32_MAX : v <= -2147483520 ? INT32_MIN : (int32_t)v, without float compares (VCMP / VMRS
   stall the FPU around them): held in range by VMAXNM / VMINNM, converted, then the two ends as integers. The
   same word for every v but NaN. */
static inline int32_t to_dac(float v)
{
    int32_t w = (int32_t)__builtin_fminf(__builtin_fmaxf(v, -2147483648.0f), 2147483520.0f);
    w = w >= 2147483520 ? 2147483647 : w;
    return w <= -2147483520 ? -2147483647 - 1 : w;
}

static inline float fabs_(float v) { return v < 0 ? -v : v; }

/* one block's step of a gain towards its target (the original's input and AUX ramps) */
static float approach(float cur, float target, float step)
{
    if (cur < target)
        return cur + step > target ? target : cur + step;
    if (cur > target)
        return cur - step < target ? target : cur - step;
    return cur;
}

/* converters -> io (guitar on both sides), FX return, AUX IN; FUN_00031E18 up to the chain */
static float read_inputs(const int32_t *in, int frames, float ret_vol)
{
    eng.in_gain = approach(eng.in_gain, eng.in_target, GAIN_STEP);
    eng.aux_gain = approach(eng.aux_gain, eng.aux_target, GAIN_STEP);
    float gin = eng.in_gain * IN_SCALE, gaux = eng.aux_gain * IN_SCALE;
    /* the FX return's own volume (model/io_volume.h), ramped over the block; at 1 the words are the original's */
    float r0 = eng.jret, dr = (ret_vol - r0) / (float)frames;
    eng.jret = ret_vol;
    float pair[2 * AUDIO_FRAMES], *aux_in = eng.aux_in, *aux_row = eng.aux_row;
    int32_t words[AUDIO_FRAMES * AUDIO_IN_WORDS];
    if (frames == AUDIO_FRAMES) {                   /* the block's words in bursts to the stack, read from there */
        copy_words(words, in, AUDIO_FRAMES * AUDIO_IN_WORDS);
        in = words;
    }
    for (int f = 0; f < frames; f++) {
        const int32_t *p = in + f * AUDIO_IN_WORDS;
        int32_t w0 = p[0], w1 = p[1], w2 = p[2], w3 = p[3], w4 = p[4], w5 = p[5];   /* one pass over the DMA words */
        float vr = r0 + dr * (float)(f + 1);
        pair[2 * f] = (float)(w3 / 2 - w0 / 2) * gin;               /* guitar, differential */
        pair[2 * f + 1] = (float)(w4 / 2 - w1 / 2) * (IN_SCALE * vr);   /* FX return */
        aux_in[2 * f] = (float)-w2 * gaux;
        aux_in[2 * f + 1] = (float)-w5 * gaux;
        aux_row[2 * f] = (float)-w2 * IN_SCALE;     /* a row takes the jack whatever the AUX level, as the return */
        aux_row[2 * f + 1] = (float)-w5 * IN_SCALE;
    }
    mark(ESEC_CONVERT);
    biquad_stereo(eng.in_state, &io_filter_in, pair, frames);
    mark(ESEC_IN_FILTER);
    usb_audio_play(eng.usb_play, frames);
    mark(ESEC_USB_PLAY);

    float peak = 0, *io = eng.io, *ret = eng.fx_return, *send = eng.fx_send, *dry = eng.dry;
    const float *play = eng.usb_play;
    for (int f = 0; f < frames; f++) {
        float g = pair[2 * f], r = pair[2 * f + 1];
        dry[f] = g;
        /* USB playback channel 3 joins the guitar on its way into the chain (re-amping) */
        io[2 * f] = io[2 * f + 1] = g + play[USB_PLAY_CHANNELS * f + USB_PLAY_REAMP] * IN_SCALE;
        ret[2 * f] = ret[2 * f + 1] = r;
        send[2 * f] = send[2 * f + 1] = 0.0f;
        peak = __builtin_fmaxf(peak, __builtin_fabsf(g));           /* VMAXNM: no flags */
    }
    if (eng.tuner_feed) {                                           /* 2:1 decimation (pair average) */
        uint32_t head = eng.tuner_head;
        float odd = eng.tuner_odd;
        for (int f = 0; f < frames; f++) {
            float g = pair[2 * f];
            if (f & 1)
                eng.tuner_ring[head++ & (TUNER_RING - 1)] = 0.5f * (odd + g);
            else
                odd = g;
        }
        eng.tuner_odd = odd;
        eng.tuner_head = head;
    }
    return peak;
}

/* ---------------------------------------------------------------- spillover */

/* Block start: a tail handed over takes the chain's place (the chain stops at once: the tail runs its modules
   from this block on); a stop or the mute cuts every tail within the block. */
static void spill_take(void)
{
    struct chain *req = eng.spill_req;
    for (int i = 0; i < SPILL_TAILS; i++) {
        struct spill *s = &eng.spill[i];
        if (!s->chain)
            continue;
        if (eng.spill_stop || eng.mute || latency_preset() || latency_quiet())
            s->step = 1.0f;                         /* a latency test hears nothing but its chirp */
        else if ((req || eng.spill_fit == SPILL_FIT_CUT) && s->step < 1.0f / SPILL_CUT) {
            eng.stats.spill_cuts += !req && !s->step;
            s->step = 1.0f / SPILL_CUT;
        } else if (eng.spill_fit == SPILL_FIT_TAIL && s->chain->skip != s->skip && !s->ending)
            s->ending = SPILL_CUT;
    }
    eng.spill_fit = 0;
    if (req) {
        struct spill *f = 0;
        for (int i = 0; i < SPILL_TAILS && !f; i++)
            if (!eng.spill[i].chain)
                f = &eng.spill[i];
        if (!f)                                     /* the main loop waits for a free one; never here */
            f = &eng.spill[0];
        f->skip = req->skip;
        req->skip = 0;                              /* the whole chain until the drain is over */
        f->blocks = f->quiet = f->still = 0;
        f->ending = 0;
        f->level_l = eng.level_l;
        f->level_r = eng.level_r;
        f->gain = 1.0f;
        f->step = 0.0f;
        f->chain = req;
        eng.spill_wild = 0;
        eng.want_run = 0;
        eng.running = 0;
        eng.stats.spills++;
        eng.spill_req = 0;
    }
    eng.spill_on = (uint8_t)(tails() != 0);
}

/* a block's samples that are no sound: 120 dB over full scale, infinite or not a number (as words: a compare with a NaN
   is false, and these take no flags out of the FPU) */
__attribute__((noinline)) static int wild(const float *x, int n)
{
    typedef uint32_t __attribute__((may_alias)) word;
    const word *w = (const word *)x;
    uint32_t top = 0;
#pragma clang loop unroll_count(4)
    for (int i = 0; i < n; i++) {
        uint32_t a = w[i] << 1;                     /* without the sign */
        top = a > top ? a : top;
    }
    return top > 0x49742400u << 1;                  /* 1e6 */
}

/* One block of every tail into spill_mix (at its preset's level); 1 when there is something to add. The
   guitar leaves the old chain over SPILL_IN_FADE blocks; after the drain (above), and once the new chain runs,
   only the slots from the delays and reverbs on run. A tail ends after the time allowed (faded over
   SPILL_END_MS), after SPILL_QUIET_MS of silence, or faded out when cut. */
static int spill_run(int frames)
{
    int any = 0;
    uint32_t end = BLOCKS_OF_MS(SPILL_END_MS), quiet = BLOCKS_OF_MS(SPILL_QUIET_MS);
    if (end > eng.spill_max)
        end = eng.spill_max ? eng.spill_max : 1;
    for (int i = 0; i < SPILL_TAILS; i++) {
        struct spill *s = &eng.spill[i];
        struct chain *c = s->chain;
        if (!c)
            continue;
        float *io = eng.spill_io, *aux = eng.spill_tmp, *auxin = eng.spill_auxin;
        int aux_row = chain_uses(c, CSRC_AUX);      /* a row of its own on AUX IN, on the FX return */
        int ret_row = chain_uses(c, CSRC_RTN) && s->blocks < SPILL_IN_FADE;
        if (s->blocks < SPILL_IN_FADE) {
            float g = 1.0f - (float)s->blocks / SPILL_IN_FADE, dg = -1.0f / (SPILL_IN_FADE * (float)frames);
            for (int f = 0; f < frames; f++, g += dg) {
                io[2 * f] = eng.spill_in[2 * f] * g;
                io[2 * f + 1] = eng.spill_in[2 * f + 1] * g;
                aux[2 * f] = eng.spill_aux[2 * f] * g;
                aux[2 * f + 1] = eng.spill_aux[2 * f + 1] * g;
                if (aux_row) {
                    auxin[2 * f] = eng.aux_row[2 * f] * g;
                    auxin[2 * f + 1] = eng.aux_row[2 * f + 1] * g;
                }
                if (ret_row) {
                    eng.spill_ret[2 * f] = eng.fx_return[2 * f] * g;
                    eng.spill_ret[2 * f + 1] = eng.fx_return[2 * f + 1] * g;
                }
            }
        } else {
            memset(io, 0, sizeof(float) * 2 * (unsigned)frames);
            memset(aux, 0, sizeof(float) * 2 * (unsigned)frames);
            if (aux_row)
                memset(auxin, 0, sizeof(float) * 2 * (unsigned)frames);
        }
        memset(eng.spill_send, 0, sizeof eng.spill_send);
        if (!ret_row)                               /* an FX Loop block's return is silent in a tail */
            memset(eng.spill_ret, 0, sizeof eng.spill_ret);
        int draining = c->skip != s->skip;
        s->whole = (uint8_t)draining;
        int fading = draining && s->ending && s->blocks >= SPILL_IN_FADE;   /* once the guitar has left them */
        if (draining) {                             /* how loud the slots to leave out still are */
            c->watch = s->skip;
            c->watch_peak = 0.0f;
        }
        if (fading) {                               /* the drain ends early: they fade out, then stop */
            c->watch_from = (float)s->ending / SPILL_CUT;
            c->watch_to = (float)--s->ending / SPILL_CUT;
        }
        chain_process(c, io, aux, eng.spill_extra, frames, eng.no_cab);
        if (wild(io, 2 * frames)) {                 /* what ran away takes its tail with it */
            eng.stats.runaways++;
            eng.spill_wild = 1;
            s->chain = 0;
            continue;
        }
        if (draining) {
            s->still = c->watch_peak < SPILL_FLOOR ? s->still + 1 : 0;
            if ((fading && !s->ending) || (eng.running && !fading && s->blocks >= SPILL_IN_FADE &&
                (s->still >= SPILL_STILL || s->blocks >= BLOCKS_OF_MS(SPILL_DRAIN_MS)))) {
                c->skip = s->skip;                  /* from the next block */
                c->watch = 0;
            }
        }

        float g = s->gain, next = g - s->step;
        if (next < 0.0f)
            next = 0.0f;
        float dg = (next - g) / (float)frames, peak = 0.0f;
        for (int f = 0; f < frames; f++) {
            g += dg;
            float l = io[2 * f] * g * s->level_l, r = io[2 * f + 1] * g * s->level_r;
            eng.spill_mix[2 * f] = any ? eng.spill_mix[2 * f] + l : l;
            eng.spill_mix[2 * f + 1] = any ? eng.spill_mix[2 * f + 1] + r : r;
            float a = fabs_(l) > fabs_(r) ? fabs_(l) : fabs_(r);
            if (a > peak)
                peak = a;
        }
        any = 1;
        s->gain = next;
        s->blocks++;
        s->quiet = !draining && peak < SPILL_FLOOR ? s->quiet + 1 : 0;
        if (!s->step && s->quiet >= quiet)
            s->gain = 0.0f, s->step = 1.0f;         /* silent already: nothing to fade */
        else if (!s->step && s->blocks + end >= eng.spill_max)
            s->step = 1.0f / (float)end;
        if (s->step && s->gain <= 0.0f)
            s->chain = 0;
    }
    eng.spill_on = (uint8_t)(tails() != 0);
    return any;
}

/* An overload (`ms` 0), or a block that took `ms`, too long: the tails go first. On a slow block a tail still
   draining only stops the slots before its delays and reverbs (what they still give out is lost); it is cut if the
   blocks stay slow. Faded over SPILL_CUT blocks, but within the next block when they are so slow that the output waits
   for them. engine_spill_fit has made room before the new preset plays: this is for what it could not foresee. */
static void spill_cut_all(float ms)
{
    int hard = ms <= 0.0f || ms > OVERLOAD_MS;
    float step = hard ? 1.0f : 1.0f / SPILL_CUT;
    for (int i = 0; i < SPILL_TAILS; i++) {
        struct spill *s = &eng.spill[i];
        struct chain *c = s->chain;
        if (!c || s->step >= step)
            continue;
        if (ms > 0.0f && s->whole && eng.running) {     /* not the tail's time yet, also in the drain's last block */
            if (c->skip == s->skip)
                continue;
            if (hard) {
                c->skip = s->skip;
                c->watch = 0;
            } else if (!s->ending) {
                s->ending = SPILL_CUT;
            }
            continue;
        }
        eng.stats.spill_cuts += !s->step;
        s->step = step;
    }
}

/* The FX send through 1 / H(z). Without an FX Loop / Send block in the chain the send is silent: with the filter
   at rest too (its state all zeros) the output would be zeros (+-0, the same words on the converter), so it is
   skipped and the state set to +0, which the filter gives the same results from as from -0. */
static void send_filter(int frames)
{
    typedef uint32_t __attribute__((may_alias)) word;  /* the floats' bits */
    const word *x = (const word *)eng.fx_send, *st = (const word *)eng.send_state;
    uint32_t any = 0;
    for (int i = 0; i < 8; i++)                     /* the state first, then the block until a sample is not 0 */
        any |= st[i] << 1;                          /* every bit but the sign */
    for (int i = 0; i < 2 * frames && !any; i += 4)
        any = (x[i] | x[i + 1] | x[i + 2] | x[i + 3]) << 1;
    if (any) {
        biquad_stereo(eng.send_state, &io_filter_out, eng.fx_send, frames);
        return;
    }
    memset(eng.send_state, 0, sizeof eng.send_state);
    memset(eng.fx_send, 0, sizeof(float) * 2 * (unsigned)frames);
}

/* chain output -> preset level, global EQ, AUX IN, output filters (FUN_00031E18 after the chain) */
static void post_chain(int frames, int spill)
{
    float *io = eng.io;
    /* AUX IN that a row of the chain plays leaves the straight path to the outputs (and to the recording) */
    float ad = eng.aux_direct, at = approach(ad, eng.aux_chain ? 0.0f : 1.0f, AUX_STEP);
    if (ad != 1.0f || at != 1.0f) {
        float da = (at - ad) / (float)frames;
        for (int f = 0; f < frames; f++) {
            ad += da;
            eng.aux_in[2 * f] *= ad;
            eng.aux_in[2 * f + 1] *= ad;
        }
        eng.aux_direct = at;
    }
    const float *aux_in = eng.aux_in, *dry = eng.dry;
    float pl = eng.preset_l, pr = eng.preset_r, ll = eng.level_l, lr = eng.level_r;
    float sl = (pl - ll) / (float)frames, sr = (pr - lr) / (float)frames;
    for (int f = 0; f < frames; f++) {
        ll += sl;
        lr += sr;
        io[2 * f] *= ll;
        io[2 * f + 1] *= lr;
    }
    eng.level_l = pl;
    eng.level_r = pr;
    level_taps_preset(io, frames);                  /* the Levels screen: the preset at its own level */
    if (spill)                                      /* the tails, at their own preset's level */
        for (int i = 0; i < 2 * frames; i++)
            io[i] += eng.spill_mix[i];

    /* USB recording 1 / 2: dry guitar or processed (x record level), 3 / 4: processed; AUX IN on request */
    eng.rec_gain = approach(eng.rec_gain, eng.rec_target, GAIN_STEP);
    float gr = eng.rec_gain * FULL_SCALE, aux = eng.usb_rec_aux ? 1.0f : 0.0f;
    int wet_l = eng.usb_rec_wet[0], wet_r = eng.usb_rec_wet[1];
    float *rec = eng.usb_rec, sq = 0.0f;
    for (int f = 0; f < frames; f++) {
        float *r = rec + USB_REC_CHANNELS * f;
        float al = aux_in[2 * f] * aux, ar = aux_in[2 * f + 1] * aux;
        float xl = io[2 * f], xr = io[2 * f + 1], d = dry[f];
        float l = wet_l ? xl : d, rr = wet_r ? xr : d;
        r[0] = (al + l) * gr;
        r[1] = (ar + rr) * gr;
        r[2] = (al + xl) * FULL_SCALE;
        r[3] = (ar + xr) * FULL_SCALE;
        sq += xl * xl + xr * xr;                    /* the PRESET meter: the preset alone, at its own level */
    }
    /* its mean square over 300 ms, then the RMS on the DAC's scale with MASTER at 100 % (as the OUT meter's) */
    eng.preset_ms += (sq / (2.0f * (float)frames) - eng.preset_ms) * PRESET_RMS_K;
    if (eng.preset_ms < 1e-14f)                     /* -140 dB: 0, not a tail of subnormals stuck short of it */
        eng.preset_ms = 0.0f;
    float rms = sqrt_f(eng.preset_ms) * (FULL_SCALE / CONV_SCALE);
    if (rms > eng.stats.preset_rms)
        eng.stats.preset_rms = rms;
    mark(ESEC_LEVEL);

    looper_process(eng.io, frames, LOOP_POST);
    int eq_tap = scope_target() == SCOPE_EQ;        /* the analyser on the global EQ screen: its input and output */
    if (eq_tap)
        memcpy(eng.eq_in, eng.io, sizeof(float) * 2 * (unsigned)frames);
    global_eq_run(&eng.eq, eng.io, eng.fx_send, frames, eng.eq_params, eng.eq_on, eng.eq_outs);
    if (eq_tap)
        scope_push(eng.eq_in, 2, eng.io, 2, frames);
    mark(ESEC_EQ);
    drums_process(eng.io, frames);
    mark(ESEC_DRUMS);

    /* AUX IN and USB playback 1 / 2 (x monitor level) never go through the effects; recording 5 / 6 = the mix */
    eng.mon_gain = approach(eng.mon_gain, eng.mon_target, GAIN_STEP);
    float gm = eng.mon_gain * IN_SCALE;
    const float *play = eng.usb_play;
    for (int f = 0; f < frames; f++) {
        const float *p = play + USB_PLAY_CHANNELS * f;
        float xl = io[2 * f] + (aux_in[2 * f] + p[0] * gm), xr = io[2 * f + 1] + (aux_in[2 * f + 1] + p[1] * gm);
        io[2 * f] = xl;
        io[2 * f + 1] = xr;
        rec[USB_REC_CHANNELS * f + 4] = xl * FULL_SCALE;
        rec[USB_REC_CHANNELS * f + 5] = xr * FULL_SCALE;
    }
    usb_audio_record(rec, frames);
    mark(ESEC_MIX);
    biquad_stereo(eng.out_state, &io_filter_out, io, frames);
    mark(ESEC_OUT_FILTER);
    send_filter(frames);
    mark(ESEC_SEND_FILTER);
}

void engine_audio(const int32_t *in, int32_t *out, int frames)
{
    uint32_t t0 = time_cycles();
    if (eng.sec_reset) {
        memset(eng.sec_sum, 0, sizeof eng.sec_sum);
        eng.sec_blocks = 0;
        eng.sec_reset = 0;
    }
    eng.sec_t = t0;

    const struct engine_jacks jk = eng.jacks[eng.jacks_at];    /* MASTER and the volumes, one snapshot a block */
    float in_peak = read_inputs(in, frames, jk.ret);
    mark(ESEC_SPREAD);
    looper_block(eng.io, frames);
    looper_process(eng.io, frames, LOOP_PRE);  /* a PRE loop goes into the chain, and the side chain sees it */
    int lat_chain = latency_preset();           /* latency test through the chain: its chirp instead, and */
    if (lat_chain) {                            /* nothing from the other jacks a row may start at */
        latency_chain_in(eng.io, frames);
        memset(eng.fx_return, 0, sizeof eng.fx_return);
        memset(eng.aux_row, 0, sizeof eng.aux_row);
    }
    for (int i = 0; i < 2 * frames; i++)
        eng.aux[i] = eng.io[i] + eng.fx_return[i];

    spill_take();
    for (int i = 0; i < SPILL_TAILS; i++)
        if (eng.spill[i].chain && eng.spill[i].blocks < SPILL_IN_FADE) {    /* the old preset's input */
            memcpy(eng.spill_in, eng.io, sizeof(float) * 2 * (unsigned)frames);
            memcpy(eng.spill_aux, eng.aux, sizeof(float) * 2 * (unsigned)frames);
            break;
        }

    /* after a suspend request one more block is processed while the chain's output ramps to silence; after a
       resume it fades in over four blocks. The output follows, unless a tail is ringing. */
    int run = eng.running || eng.want_run;
    int mon = capmon_active();                  /* the capture screen's A/B plays instead (engine/capture_monitor.h) */
    int mon_in = mon && !eng.mon_was;           /* its first block: the chain plays one more, fading out */
    if (!mon && eng.mon_was)                    /* the A/B faded out: the chain comes back in as after a resume */
        eng.fade = 0.0f;
    eng.mon_was = (uint8_t)mon;
    int processed = run && eng.chain && !eng.mute && (!mon || mon_in);
    if (processed)                              /* kept between two presets: AUX IN stays off the outputs */
        eng.aux_chain = (uint8_t)chain_uses(eng.chain, CSRC_AUX);
    /* the modulators move their knobs only while the chain plays (not while it is being built) */
    mods_run(processed ? eng.chain : 0, eng.io, frames, eng.chain ? eng.chain->beat_ms : 500);
    mark(ESEC_PRE);
    if (processed) {
        chain_process(eng.chain, eng.io, eng.aux, eng.extra, frames, eng.no_cab);
        /* a block that ran away: silence before what no preset change resets (the output filters, the global EQ, the
           meters), where a single NaN would stay until the power goes; the chain starts again from the main loop */
        if (eng.runaway || wild(eng.io, 2 * frames) || wild(eng.fx_send, 2 * frames)) {
            if (!eng.runaway)
                eng.stats.runaways++;
            eng.runaway = 1;
            memset(eng.io, 0, sizeof eng.io);
            memset(eng.fx_send, 0, sizeof eng.fx_send);
        }
        if (mon_in) {
            float g = 1.0f, dg = -1.0f / (float)frames;
            for (int f = 0; f < frames; f++) {
                g += dg;
                eng.io[2 * f] *= g;
                eng.io[2 * f + 1] *= g;
            }
        }
    } else {
        memset(eng.io, 0, sizeof(float) * 2 * (unsigned)frames);
    }
    if (mon && run && !eng.mute)                /* off (its first block) it leaves the chain's fade-out */
        capmon_block(in, eng.dry, eng.io, frames);
    mark(ESEC_CHAIN);
    if (lat_chain)
        latency_chain_out(eng.io, frames);
    if (processed && scope_target() == SCOPE_PRESET)    /* the spectrum analyser: the guitar, the chain's output */
        scope_push(eng.dry, 1, eng.io, 2, frames);
    float fade_to = 0.0f;
    if (eng.want_run && !eng.mute)
        fade_to = eng.fade + 0.25f > 1.0f ? 1.0f : eng.fade + 0.25f;
    if (eng.fade != 1.0f || fade_to != 1.0f) {
        float g = eng.fade, dg = (fade_to - eng.fade) / (float)frames;
        for (int f = 0; f < frames; f++) {
            g += dg;
            eng.io[2 * f] *= g;
            eng.io[2 * f + 1] *= g;
        }
        if (processed && chain_sends(eng.chain)) {  /* rows that end on the FX send fade as the outputs do */
            g = eng.fade;
            for (int f = 0; f < frames; f++) {
                g += dg;
                eng.fx_send[2 * f] *= g;
                eng.fx_send[2 * f + 1] *= g;
            }
        }
    }
    eng.running = eng.want_run;
    int spill = spill_run(frames);
    mark(ESEC_MID);
    post_chain(frames, spill);

    float out_to = 0.0f;
    if ((eng.want_run || eng.spill_on || spill) && !eng.mute)
        out_to = eng.out_fade + 0.25f > 1.0f ? 1.0f : eng.out_fade + 0.25f;
    /* MASTER (the original squares the knob) on the outputs it turns, then each output's own volume; with the
       knob on L and R and both volumes at 1 these are the original's gains */
    float k = jk.master * jk.master;
    unsigned knob = jk.knob;
    float kb = k * out_to * FULL_SCALE, nb = out_to * FULL_SCALE;
    float tl = (knob & 1u ? kb : nb) * jk.out[0], tr = (knob & 2u ? kb : nb) * jk.out[1];
    float ts = (knob & 4u ? k : 1.0f) * jk.out[2] * FULL_SCALE;
    if (latency_quiet())
        tl = tr = 0.0f;
    float gl = eng.out_l, gr = eng.out_r, gs = eng.out_s, out_peak = 0;
    float sl = (tl - gl) / (float)frames, sr = (tr - gr) / (float)frames, ss = (ts - gs) / (float)frames;
    const float *io = eng.io, *send = eng.fx_send;
    for (int f = 0; f < frames; f++) {               /* straight to the DMA buffer: the stores are buffered */
        gl += sl;
        gr += sr;
        gs += ss;
        float l = io[2 * f] * gl, r = io[2 * f + 1] * gr;
        int32_t *o = out + f * AUDIO_OUT_WORDS;
        o[0] = to_dac(l);
        o[1] = to_dac(send[2 * f] * gs);
        o[2] = to_dac(r);
        o[3] = 0;
        /* after level, MASTER, mute (VMAXNM: no flags) */
        out_peak = __builtin_fmaxf(out_peak, __builtin_fmaxf(__builtin_fabsf(l), __builtin_fabsf(r)));
    }
    eng.out_l = tl;
    eng.out_r = tr;
    eng.out_s = ts;
    eng.fade = fade_to;
    eng.out_fade = out_to;
    mark(ESEC_DAC);
    if (mon)
        capmon_io(out, frames);
    latency_io(in, out, frames);

    struct engine_stats *st = &eng.stats;
    in_peak *= FULL_SCALE / CONV_SCALE;         /* the meters: dB of the converters' full scale */
    if (in_peak > st->in_peak)
        st->in_peak = in_peak;
    out_peak *= 1.0f / CONV_SCALE;
    if (out_peak > st->out_peak)
        st->out_peak = out_peak;
    st->blocks++;
    float ms = (float)(time_cycles() - t0) * eng.cycles_to_ms;
    st->block_ms = ms;
    if (ms > st->worst_ms)
        st->worst_ms = ms;
    if (ms > st->max_ms)
        st->max_ms = ms;
    if (ms > OVERLOAD_MS)
        st->overruns++;
    if (eng.spill_on && ms > (eng.running ? SPILL_CPU_MS : OVERLOAD_MS))    /* the old preset alone may take its time */
        spill_cut_all(ms);
    if (spill) {                                /* a tail ran in this block: its time is not the preset's, and a tail */
        eng.guard.slow = 0;                     /* that makes the blocks this slow is gone within three (spill_cut_all) */
    } else if (overload_block(&eng.guard, ms) && eng.chain) {
        chain_bypass_all(eng.chain);        /* here, not in the main loop: it may not get to run */
        spill_cut_all(0.0f);
        st->overloads++;
        eng.overloaded = 1;
    }
    mark(ESEC_STATS);
    eng.sec_blocks++;
    eng.irq_cycles += time_cycles() - t0;
}