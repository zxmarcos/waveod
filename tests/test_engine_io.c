/*
 * The audio path with the real engine (engine/audio_engine.c engine_audio, the converter words in and out), which
 * the unit tests (waveod-tests) replace with fakes: the jacks' volumes, MASTER on each of its targets, the words
 * with every volume at its default against the engine never told of the volumes, the MASTER hold from the
 * settings record through a power cycle (model/settings.c, model/io_volume.c), the PRESET meter and the CPU overload
 * guard over a spillover (engine/overload.h).
 *
 *   build/host/waveod-engine-tests
 *
 * The chain is a stand-in FX loop (chain_process below): the guitar goes out of the FX send and the FX return comes
 * back on L and R, so each jack's gain shows on a converter word of its own.
 */
#include "engine/audio_engine.h"
#include "engine/chain.h"
#include "fw/settings_record.h"
#include "model/io_volume.h"
#include "model/settings.h"
#include "ui/idle_plan.h"
#include "platform/audio.h"
#include "usb/usb_audio.h"
#include "test.h"
#include <math.h>
#include <string.h>

int test_failures, test_checks;
uint32_t test_now;

#define FRAMES AUDIO_FRAMES
#define GUITAR 268435456.0f                 /* the converters' words: 2^28, 18 dB under their full scale */
#define RETURN 134217728.0f

/* ---------------------------------------------------------------- what the engine and the settings call */

static struct chain chain;

/* the time the blocks take (test_spill_overload; 0 in the other tests): a chain's slot 0 is all that comes before
   its delay, slot 1 */
static uint32_t cycles;
static float amp_ms[2], tail_ms;            /* slot 0 of the running chain and of the tail; slot 1 of either */
static float gone[2];                       /* not 0: what the running chain and the tail give out instead of sound */
static int streaming, in_block;
#define CORE_HZ 600000000u

static uint32_t spend(float ms)
{
    uint32_t n = (uint32_t)(ms * (float)(CORE_HZ / 1000u));
    cycles += n;
    return n;
}

void chain_process(struct chain *c, float *io, float *aux, float **extra, int frames, int no_cab)
{
    (void)aux, (void)no_cab;
    if (!(c->skip & 1u)) {
        c->slot[0].cyc_last = spend(amp_ms[c != &chain]);
        if (c->watch & 1u)
            c->watch_peak = 0.01f;          /* the old preset's amp still sounds: it drains */
    }
    if (!(c->skip & 2u))
        c->slot[1].cyc_last = spend(tail_ms);
    for (int f = 0; f < frames; f++) {     /* an FX loop: the guitar to the send, the return to the outputs */
        extra[0][2 * f] = extra[0][2 * f + 1] = io[2 * f];
        io[2 * f] = io[2 * f + 1] = extra[1][2 * f];
        if (gone[c != &chain] != 0.0f)
            io[2 * f] = io[2 * f + 1] = extra[0][2 * f] = gone[c != &chain];
    }
}

static float dry_seen = 1.0f;               /* how much of the new preset's time a dry run takes */
void chain_dry_run(struct chain *c) { (void)c, spend((amp_ms[0] + tail_ms) * dry_seen); }

void chain_bypass_all(struct chain *c)
{
    for (int i = 0; i < PRESET_SLOTS; i++)
        c->slot[i].enabled = 0;
}

int audio_streaming(void) { return streaming; }     /* 0: the blocks run only when the test asks */
static void one_block(void);
uint32_t time_ms(void)
{
    if (streaming && !in_block) {           /* the main loop waits for the interrupt: a block comes */
        one_block();
        test_now++;
    }
    return test_now;
}
void time_delay_ms(uint32_t ms) { test_now += ms; }
uint32_t time_cycles(void) { return cycles; }
int usb_audio_play(float *frames, int n)
{
    memset(frames, 0, sizeof(float) * USB_PLAY_CHANNELS * (unsigned)n);
    return 0;
}
void usb_audio_record(const float *frames, int n) { (void)frames, (void)n; }
void display_backlight(unsigned percent) { (void)percent; }
void cabir_set_in_use(int on) { (void)on; }
void safety_note_clock(int choice) { (void)choice; }
uint32_t plat_set_core_mhz(uint32_t mhz, void (*running)(uint32_t hz))
{
    (void)running;
    return mhz * 1000000u;
}

/* the settings record (fw/settings_record.h) in RAM: the flash as settings_save leaves it */
static uint8_t record[SETTINGS_RECORD_MAX];
static int record_len = -1, record_writes;

int settings_record_read(const struct preset_source *src, void *out, unsigned len)
{
    (void)src;
    memset(out, 0, len);
    if (record_len < 0)
        return -1;
    memcpy(out, record, (unsigned)record_len < len ? (unsigned)record_len : len);
    return record_len;
}

int settings_record_write(struct preset_source *src, const void *data, unsigned len)
{
    (void)src;
    memcpy(record, data, len);
    record_len = (int)len;
    record_writes++;
    return 0;
}

/* ---------------------------------------------------------------- the audio */

static int32_t in_words[FRAMES * AUDIO_IN_WORDS], out_words[FRAMES * AUDIO_OUT_WORDS];
static int blk;

/* one block of input: a 441 Hz sine on the guitar, 1 kHz on the FX return, AUX IN silent */
static void fill(void)
{
    for (int f = 0; f < FRAMES; f++) {
        float t = (float)(blk * FRAMES + f) / (float)AUDIO_RATE;
        int32_t g = (int32_t)(GUITAR * sinf(6.2831853f * 441.0f * t));
        int32_t r = (int32_t)(RETURN * sinf(6.2831853f * 1000.0f * t));
        int32_t *w = in_words + f * AUDIO_IN_WORDS;
        w[0] = -g, w[3] = g;                /* differential: ADC0 R - ADC0 L */
        w[1] = -r, w[4] = r;
        w[2] = w[5] = 0;
    }
    blk++;
}

static void one_block(void)
{
    in_block = 1;
    fill();
    engine_audio(in_words, out_words, FRAMES);
    in_block = 0;
}

/* a fresh engine, playing, at block 0 */
static void boot(void)
{
    engine_init(&chain, CORE_HZ);
    engine_resume();
    blk = 0;
}

/* the root mean square of output word `w` (0 L, 1 FX send, 2 R) over `n` blocks */
static double play_rms(int w, int n)
{
    double sum = 0;
    for (int b = 0; b < n; b++) {
        fill();
        engine_audio(in_words, out_words, FRAMES);
        for (int f = 0; f < FRAMES; f++) {
            double x = out_words[f * AUDIO_OUT_WORDS + w];
            sum += x * x;
        }
    }
    return sqrt(sum / (n * FRAMES));
}

/* the three outputs' RMS after the ramps and filters have settled (20 blocks in, then 40 blocks) */
static void settled(double rms[3])
{
    static const int word[3] = { 0, 2, 1 };
    play_rms(0, 20);
    double sum[3] = { 0, 0, 0 };
    for (int b = 0; b < 40; b++) {
        fill();
        engine_audio(in_words, out_words, FRAMES);
        for (int f = 0; f < FRAMES; f++)
            for (int k = 0; k < 3; k++) {
                double x = out_words[f * AUDIO_OUT_WORDS + word[k]];
                sum[k] += x * x;
            }
    }
    for (int k = 0; k < 3; k++)
        rms[k] = sqrt(sum[k] / (40 * FRAMES));
}

static struct settings fresh(void)
{
    struct settings s;
    record_len = -1;
    settings_load(&s, 0);                   /* nothing stored: the defaults */
    return s;
}

/* the outputs' gains (L, R, FX send) with settings s and the knob at m, against the reference ref (the defaults,
   MASTER at 1) */
static void gains(struct settings *s, float m, const double ref[3], double g[3])
{
    double rms[3];
    boot();
    io_volume_apply(s);
    io_volume_knob(s, m);
    settled(rms);
    for (int k = 0; k < 3; k++)
        g[k] = rms[k] / ref[k];
}

static int near(double a, double b)
{
    return fabs(a - b) <= 1e-3 * (b > 1e-3 ? b : 1e-3);
}

/* ---------------------------------------------------------------- the tests */

static void test_defaults(void)
{
    /* the engine as it starts, never told of the volumes (the knob only), against the defaults applied through
       the settings: the same words */
    static int32_t a[200 * FRAMES * AUDIO_OUT_WORDS], b[200 * FRAMES * AUDIO_OUT_WORDS];
    for (int run = 0; run < 2; run++) {
        int32_t *dst = run ? b : a;
        boot();
        if (run) {
            struct settings s = fresh();
            settings_apply(&s);
            io_volume_knob(&s, 0.7f);
        } else {
            engine_set_master(0.7f);
        }
        for (int n = 0; n < 200; n++) {
            fill();
            engine_audio(in_words, dst + n * FRAMES * AUDIO_OUT_WORDS, FRAMES);
        }
    }
    CHECK(memcmp(a, b, sizeof a) == 0, "the defaults change the converter words");
    int sound = 0;
    for (int i = 0; i < 200 * FRAMES * AUDIO_OUT_WORDS; i++)
        sound |= a[i] != 0;
    CHECK(sound, "no sound out of the engine");
}

static void test_gains(void)
{
    double ref[3], g[3];
    struct settings s = fresh();
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    settled(ref);
    CHECK(ref[0] > 1e6 && ref[1] > 1e6 && ref[2] > 1e6, "the outputs silent (%g %g %g)", ref[0], ref[1], ref[2]);

    /* each jack's volume at 50: a quarter of the gain (-12 dB), the others untouched; MASTER at 1, L + R */
    static const struct { int jack; double l, r, send; } vols[] = {
        { JACK_RETURN, 0.25, 0.25, 1 },     /* the return comes back on L and R */
        { JACK_OUT_L, 0.25, 1, 1 },
        { JACK_OUT_R, 1, 0.25, 1 },
        { JACK_SEND, 1, 1, 0.25 },
    };
    for (unsigned i = 0; i < sizeof vols / sizeof vols[0]; i++) {
        s = fresh();
        s.master_out = MASTER_LR;
        s.io_vol[vols[i].jack] = 50;
        gains(&s, 1.0f, ref, g);
        CHECK(near(g[0], vols[i].l) && near(g[1], vols[i].r) && near(g[2], vols[i].send),
              "jack %d at 50: L %.4f R %.4f send %.4f", vols[i].jack, g[0], g[1], g[2]);
    }

    /* MASTER at 0.6 on each target, with L 80, R 60, FX send 40 */
    static const struct { int target; double l, r, send; } targets[] = {
        { MASTER_LR_SAME, 0.36, 0.36, 0.16 },               /* L and R at the knob's level only */
        { MASTER_LR, 0.36 * 0.64, 0.36 * 0.36, 0.16 },     /* each also at its volume */
        { MASTER_L, 0.36, 0.36, 0.16 },
        { MASTER_R, 0.64, 0.36, 0.16 },
        { MASTER_SEND, 0.64, 0.36, 0.36 },
    };
    for (unsigned i = 0; i < sizeof targets / sizeof targets[0]; i++) {
        s = fresh();
        s.master_out = (uint8_t)targets[i].target;
        s.io_vol[JACK_OUT_L] = 80;
        s.io_vol[JACK_OUT_R] = 60;
        s.io_vol[JACK_SEND] = 40;
        gains(&s, 0.6f, ref, g);
        CHECK(near(g[0], targets[i].l) && near(g[1], targets[i].r) && near(g[2], targets[i].send),
              "MASTER on target %d: L %.4f R %.4f send %.4f", targets[i].target, g[0], g[1], g[2]);
    }
}

/* the loudest output word of each output (L, R, send) over n blocks, in units of the reference's peak */
static void peaks(int n, const double ref[3], double out[3])
{
    static const int word[3] = { 0, 2, 1 };
    double p[3] = { 0, 0, 0 };
    for (int b = 0; b < n; b++) {
        fill();
        engine_audio(in_words, out_words, FRAMES);
        for (int f = 0; f < FRAMES; f++)
            for (int k = 0; k < 3; k++) {
                double x = fabs((double)out_words[f * AUDIO_OUT_WORDS + word[k]]);
                p[k] = x > p[k] ? x : p[k];
            }
    }
    for (int k = 0; k < 3; k++)
        out[k] = p[k] / ref[k];
}

/* power off and on: the stored record loaded, applied, the knob read at `knob`, as app_init does */
static int power_cycle(struct settings *s, float knob)
{
    boot();
    settings_load(s, 0);
    settings_apply(s);
    return io_volume_knob(s, knob);
}

static void test_hold(void)
{
    double ref[3], p[3];
    struct settings s = fresh();

    /* the reference peaks: the defaults, MASTER at 1 */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    peaks(40, (const double[3]){ 1, 1, 1 }, ref);

    /* the record: older records (no hold byte) read as no hold; level 0 is a hold of its own */
    s = fresh();
    s.master_hold = 1;                      /* held at 0 */
    s.master_out = MASTER_SEND;
    settings_save(&s, 0);
    struct settings t;
    settings_load(&t, 0);
    CHECK(t.master_hold == 1 && t.master_out == MASTER_SEND, "the hold at 0 read back as %d", t.master_hold);
    int hold_at = 26;                       /* after the 26 bytes of the first builds (a pad byte follows) */
    CHECK(record[hold_at] == 1 && record_len == 30, "the hold not at byte 26 of %d", record_len);
    record_len = 26;                        /* a record of the first builds of the volumes */
    settings_load(&t, 0);
    CHECK(t.master_hold == 0 && t.master_out == MASTER_SEND, "an older record held at %d", t.master_hold);
    record[hold_at] = 102;                  /* out of range */
    record_len = 28;
    settings_load(&t, 0);
    CHECK(t.master_hold == 0, "a hold out of range read as %d", t.master_hold);

    /* the example: the knob at 90, the FX send at 20, MASTER moved to Send, then the power cycled without turning
       the knob: the send stays at 20 (it would jump to 90, about +26 dB, without the hold) */
    s = fresh();
    s.io_vol[JACK_SEND] = 20;
    boot();
    settings_apply(&s);
    io_volume_knob(&s, 0.9f);
    CHECK(io_volume_target(&s, MASTER_SEND) == 1 && s.master_hold == 21, "held at %d", s.master_hold - 1);
    settings_save(&s, 0);
    int writes = record_writes;
    CHECK(power_cycle(&s, 0.9f) == 0 && s.master_hold == 21, "the hold lost in the power cycle");
    peaks(1, ref, p);                       /* the very first block: no louder than the stored state */
    CHECK(p[2] <= 0.04 * 1.001, "the send's first block at %.4f (0.04 stored)", p[2]);
    peaks(30, ref, p);
    CHECK(p[2] <= 0.04 * 1.001 && p[2] > 0.035, "the send at %.4f after the power cycle (0.04 stored)", p[2]);
    int ends = 0;
    for (float k = 0.9f; k > 0.25f; k -= 0.01f)  /* turned down towards it: still held */
        ends += io_volume_knob(&s, k);
    CHECK(ends == 0 && s.master_hold == 21, "taken over at the wrong place");
    ends += io_volume_knob(&s, 0.21f);      /* within 2 %: taken over, once */
    for (int i = 0; i < 200; i++)           /* the knob's noise around there */
        ends += io_volume_knob(&s, 0.21f + 0.03f * (float)((i * 7919) % 11 - 5) / 5.0f);
    CHECK(ends == 1 && s.master_hold == 0, "the hold ended %d times", ends);
    CHECK(record_writes == writes, "written while the knob was read");

    /* a stored hold with the knob already at that level: taken over at the first reading */
    s.master_hold = 21;
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.205f) == 1 && s.master_hold == 0, "a hold the knob stands at kept");

    /* the knob below the hold at power on: held until turned up to it */
    s.master_hold = 51;
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.1f) == 0, "taken over below the hold");
    CHECK(io_volume_knob(&s, 0.3f) == 0 && io_volume_knob(&s, 0.6f) == 1, "not taken over turning up past it");

    /* quiet L + R to L = R, the default: held at the quieter, and still after a power cycle */
    s = fresh();
    s.master_out = MASTER_LR;
    s.io_vol[JACK_OUT_L] = 30;
    s.io_vol[JACK_OUT_R] = 40;
    boot();
    settings_apply(&s);
    io_volume_knob(&s, 0.9f);
    io_volume_target(&s, MASTER_LR_SAME);
    CHECK(s.master_hold == 28, "L = R held at %d (0.27)", s.master_hold - 1);
    settings_save(&s, 0);
    CHECK(power_cycle(&s, 0.9f) == 0, "L = R: the hold lost");
    double lr = 0.27 * 0.27 * 1.001;
    peaks(1, ref, p);
    CHECK(p[0] <= lr && p[1] <= lr, "L = R: the first block at %.4f / %.4f", p[0], p[1]);
    peaks(30, ref, p);
    CHECK(p[0] <= lr && p[1] <= lr && p[0] > 0.0729 * 0.9, "L = R after the power cycle: %.4f / %.4f", p[0], p[1]);

    /* held at 0: silent until the knob comes down to it */
    s.master_hold = 1;
    settings_save(&s, 0);
    power_cycle(&s, 0.5f);
    peaks(10, ref, p);
    CHECK(p[0] == 0 && p[1] == 0, "held at 0: L %.4f R %.4f", p[0], p[1]);
    CHECK(io_volume_knob(&s, 0.01f) == 1, "held at 0: not taken over at the bottom");
}

/* The blocks whose module's editor stopped the pedal (settings.editor_off): stored past the record's other bytes, and
   only when there is one, so the record of a pedal without one is the older firmwares' */
static void test_editors_off(void)
{
    struct settings s = fresh(), t;
    settings_editor_off(&s, 0);
    CHECK(settings_save(&s, 0) == 0 && record_len < 0 && !settings_editor_is_off(&s, 0), "block 0 taken for one");
    s.stomp_view = 2;
    settings_editor_off(&s, 0x57017e00u);
    settings_editor_off(&s, 0x57017e01u);
    settings_editor_off(&s, 0x57017e00u);       /* once is enough */
    settings_save(&s, 0);
    settings_load(&t, 0);
    CHECK(record_len > 30 && t.stomp_view == 2 && t.editor_off[2] == 0, "a record of %d", record_len);
    CHECK(settings_editor_is_off(&t, 0x57017e00u) && settings_editor_is_off(&t, 0x57017e01u) &&
          !settings_editor_is_off(&t, 0x57017e02u), "the two not read back");
    int writes = record_writes;
    settings_save(&t, 0);
    CHECK(record_writes == writes, "the same stored again");
    for (uint32_t i = 2; i < 2 + SETTINGS_EDITORS_OFF - 1; i++)
        settings_editor_off(&t, 0x57017e00u + i);
    CHECK(!settings_editor_is_off(&t, 0x57017e00u) && settings_editor_is_off(&t, 0x57017e01u),
          "a full list drops another than the oldest");
    settings_editors_on(&t);
    settings_save(&t, 0);
    CHECK(record_len == 30, "all on again: a record of %d", record_len);
    settings_load(&t, 0);
    CHECK(!settings_editor_is_off(&t, 0x57017e01u) && t.stomp_view == 2, "one still off, or more lost");
}

/* The start-up animation's switch (settings.boot_anim_off) is stored in the byte that padded the record: every record
   stored before it reads as the animation on, and the record is no longer */
static void test_boot_anim(void)
{
    struct settings s = fresh(), t;
    CHECK(s.boot_anim_off == 0, "the animation off as the pedal comes");
    CHECK(settings_save(&s, 0) == 0 && record_len < 0, "the defaults stored");
    s.boot_anim_off = 1;
    settings_save(&s, 0);
    settings_load(&t, 0);
    CHECK(t.boot_anim_off == 1, "the switch not read back");
    CHECK(record_len == 30 && record[27] == 1, "the switch not at byte 27 of %d", record_len);
    record[27] = 0;                         /* a record of the builds before it: the pad byte */
    settings_load(&t, 0);
    CHECK(t.boot_anim_off == 0, "an older record read as the animation off");
    record[27] = 7;                         /* anything but 1: on */
    settings_load(&t, 0);
    CHECK(t.boot_anim_off == 0, "a byte out of range read as the animation off");
    t.boot_anim_off = 1;                    /* the only difference from what is stored: written */
    int writes = record_writes;
    record[27] = 0;
    settings_save(&t, 0);
    CHECK(record_writes == writes + 1 && record[27] == 1, "the switch alone not stored");
}

/* SLEEP (settings.sleep_min) is stored after editor_off: every record stored before it reads as never sleeping */
static void test_sleep(void)
{
    struct settings s = fresh(), t;
    CHECK(s.sleep_min == 0, "sleep on as the pedal comes");
    CHECK(settings_save(&s, 0) == 0 && record_len < 0, "the defaults stored");
    s.sleep_min = 10;
    settings_save(&s, 0);                   /* the only difference from the defaults: written */
    settings_load(&t, 0);
    CHECK(t.sleep_min == 10, "the time not read back (%d)", t.sleep_min);
    CHECK(record_len == 56 && record[48] == 10, "the time not at byte 48 of %d", record_len);
    record_len = 28;                        /* a record of the builds before it */
    settings_load(&t, 0);
    CHECK(t.sleep_min == 0, "an older record read as sleeping (%d)", t.sleep_min);
    record_len = 56;
    record[48] = SETTINGS_SLEEP_MAX + 1;
    settings_load(&t, 0);
    CHECK(t.sleep_min == 0, "a byte out of range kept (%d)", t.sleep_min);
}

/* What an idle pedal turns off: the screen timeout the backlight, SLEEP the backlight and the LEDs */
static void test_idle_off(void)
{
    CHECK(idle_off(INT32_MAX, 0, 0) == 0, "both off: something went dark");
    CHECK(idle_off(299999, 300, 0) == 0 && idle_off(300000, 300, 0) == IDLE_SCREEN, "screen timeout");
    CHECK(idle_off(599999, 0, 10) == 0 && idle_off(600000, 0, 10) == (IDLE_SCREEN | IDLE_LEDS), "sleep alone");
    CHECK(idle_off(60000, 60, 10) == IDLE_SCREEN, "the screen first, the LEDs later");
    CHECK(idle_off(60000, 600, 1) == (IDLE_SCREEN | IDLE_LEDS), "sleep before the screen timeout");
    CHECK(idle_off(3600000, 0, SETTINGS_SLEEP_MAX) == (IDLE_SCREEN | IDLE_LEDS), "the longest time");
    CHECK(idle_off(-1, 60, 1) == 0, "a control stamped after the clock was read");
}

/* GLOBAL > POWER's standby and hold time, in the bytes after SLEEP's: an older record reads as no standby, muted,
   the light on, playing keeping it awake, 0.7 s */
static void test_power(void)
{
    struct settings s = fresh(), t;
    s.standby_min = 30;
    s.standby_sound = s.standby_dark = s.playing_off = 1;
    s.fs_hold = 15;
    settings_save(&s, 0);
    settings_load(&t, 0);
    CHECK(t.standby_min == 30 && t.standby_sound && t.standby_dark && t.playing_off && t.fs_hold == 15,
          "power settings not read back");
    /* a record of a build before protocol 34: 36 bytes, these fields right after stomp_view */
    static const uint8_t early[] = { 10, 30, 1, 1, 1, 15 };
    memcpy(record + 29, early, sizeof early);
    record_len = 36;
    settings_load(&t, 0);
    CHECK(t.sleep_min == 10 && t.standby_min == 30 && t.standby_sound && t.standby_dark && t.playing_off &&
          t.fs_hold == 15 && !t.editor_off[0], "an early record not converted");
    record_len = 30;                        /* a record of the build with SLEEP alone: its last byte was padding, 0 */
    record[29] = 10;
    settings_load(&t, 0);
    CHECK(t.sleep_min == 10, "SLEEP of that build lost (%d)", t.sleep_min);
    record[29] = 0;
    settings_load(&t, 0);
    CHECK(!t.standby_min && !t.standby_sound && !t.standby_dark && !t.playing_off && !t.fs_hold, "older record");
    record_len = 36;
    record[34] = 9;                         /* not a choice */
    settings_load(&t, 0);
    CHECK(t.fs_hold == 0, "hold time %d kept", t.fs_hold);
    CHECK(settings_hold_ms(0) == 700 && settings_hold_ms(3) == 300 && settings_hold_ms(15) == 1500, "hold in ms");

    CHECK(!idle_standby(INT32_MAX, 0) && !idle_standby(299999, 5) && idle_standby(300000, 5), "standby's time");
    CHECK(!idle_standby(-1, 1), "stamped after the clock was read");
    CHECK(!idle_pedal_moved(1, 192, 0.01f) && !idle_pedal_moved(1, -192, -0.09f), "standby: a noisy pedal sleeps on");
    CHECK(idle_pedal_moved(1, 900, 0.4f) && idle_pedal_moved(1, -900, -0.4f), "standby: a moved pedal wakes");
    CHECK(!idle_pedal_moved(0, 45, 0.02f) && idle_pedal_moved(0, 80, 0.03f), "awake: past the noise");
    for (uint32_t ms = 0; ms < 2 * BREATHE_MS; ms += 7) {
        unsigned l = breathe_level(ms);
        CHECK(l >= BREATHE_LOW && l <= BREATHE_HIGH, "level %u at %u", l, (unsigned)ms);
    }
    CHECK(breathe_level(0) == BREATHE_LOW && breathe_level(BREATHE_MS / 2) == BREATHE_HIGH, "the breath's ends");
    uint16_t acc = 0;
    int on = 0;
    for (int i = 0; i < 256; i++)
        on += breathe_on(64, &acc);
    CHECK(on == 64, "on %d of 256 at a quarter", on);
}

/* The PRESET meter (engine_stats.preset_rms): `n` blocks played, then the meter over 40 more blocks and the RMS of
   output L there (converter words / full scale) */
static void preset_meter(int n, double *meter, double *out_l)
{
    struct engine_stats st;
    play_rms(0, n);
    engine_stats(&st);
    *out_l = play_rms(0, 40) / 2147483648.0;
    engine_stats(&st);
    *meter = st.preset_rms;
}

static void test_preset_meter(void)
{
    double m1, o1, m2, o2, m3, o3, m4, o4;
    struct settings s = fresh();
    s.master_out = MASTER_LR;

    /* MASTER at 1: the preset's RMS is the output's, but for the output filter (io_filter_out: +0.578 dB at 1 kHz) */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    preset_meter(1500, &m1, &o1);
    CHECK(o1 > 1e-3 && fabs(20 * log10(o1 / m1) - 0.578) < 0.03, "MASTER 1: PRESET %.5f, L %.5f", m1, o1);

    /* MASTER at 0.5: the output 12 dB down, the PRESET meter where it was */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 0.5f);
    preset_meter(1500, &m2, &o2);
    CHECK(fabs(m2 / m1 - 1) < 1e-3 && fabs(o2 / o1 - 0.25) < 1e-2, "MASTER 0.5: PRESET %.5f (was %.5f), L x %.4f",
          m2, m1, o2 / o1);

    /* the preset's volume at 25 (x 0.5): the meter -6 dB with the output */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    engine_set_preset_level(25, 0);
    preset_meter(1500, &m3, &o3);
    CHECK(fabs(m3 / m1 - 0.5) < 2e-3 && fabs(o3 / o1 - 0.5) < 2e-3, "preset volume 25: PRESET x %.4f, L x %.4f",
          m3 / m1, o3 / o1);

    /* 300 ms: 0.3 s after the sound starts the mean square is at 1 - 1/e (the RMS at 0.795) */
    boot();
    io_volume_apply(&s);
    io_volume_knob(&s, 1.0f);
    int blocks = (int)(0.3 * AUDIO_RATE / FRAMES + 0.5) - 40;
    preset_meter(blocks, &m4, &o4);
    CHECK(fabs(m4 / m1 - 0.795) < 0.03, "after 300 ms the PRESET meter at x %.3f of its level", m4 / m1);
}

/* GLOBAL › DISPLAY › STOMP SCREEN (settings.stomp_view): stored in byte 28, after boot_anim_off */
static void test_stomp_view(void)
{
    enum { AT = 28 };
    struct settings s = fresh(), t;
    CHECK(s.stomp_view == 0 && SETTINGS_STOMP_VIEWS == 3, "the stomp view's default %d (cards), of %d",
          s.stomp_view, SETTINGS_STOMP_VIEWS);

    /* nothing stored and only the defaults: nothing written; the stomp view alone set: written */
    int writes = record_writes;
    settings_save(&s, 0);
    CHECK(record_writes == writes && record_len < 0, "the defaults written");
    s.stomp_view = 1;
    settings_save(&s, 0);
    CHECK(record_writes == writes + 1, "a stomp view other than the cards not written");

    /* each view read back, in its byte */
    for (int v = 0; v < SETTINGS_STOMP_VIEWS; v++) {
        s = fresh();
        s.stomp_view = (uint8_t)v;
        s.scene_view = 2;                   /* its neighbour among the views: kept apart */
        s.master_hold = 51;                 /* the byte before */
        settings_save(&s, 0);
        CHECK(record_len == 30 && record[AT] == v, "view %d stored as %d (record of %d)", v, record[AT], record_len);
        settings_load(&t, 0);
        CHECK(t.stomp_view == v && t.scene_view == 2 && t.master_hold == 51, "view %d read back as %d (scenes %d, "
              "hold %d)", v, t.stomp_view, t.scene_view, t.master_hold);
    }

    /* an older record, without the byte: the cards */
    record_len = 26;
    settings_load(&t, 0);
    CHECK(t.stomp_view == 0, "a record without the byte read as view %d", t.stomp_view);
    record_len = 28;
    settings_load(&t, 0);
    CHECK(t.stomp_view == 0 && t.master_hold == 51, "a record of 28 bytes read as view %d", t.stomp_view);

    /* anything out of range: the cards */
    record_len = 30;
    for (int v = SETTINGS_STOMP_VIEWS; v < 256; v++) {
        record[AT] = (uint8_t)v;
        settings_load(&t, 0);
        if (t.stomp_view != 0) {
            CHECK(0, "view %d out of range read as %d", v, t.stomp_view);
            break;
        }
    }
    CHECK(1, "views out of range read as the cards");
}

/* a preset in the chain: what comes before the delay in slot 0, the delay in slot 1 */
static void preset(void)
{
    memset(&chain, 0, sizeof chain);
    for (int i = 0; i < PRESET_SLOTS; i++)
        chain.slot[i].menu = -1;
    chain.slot[0].menu = MENU_AMP;
    chain.slot[1].menu = MENU_DLY;
    chain.slot[0].enabled = chain.slot[1].enabled = 1;
    chain.order[1] = 1;
    chain.count = 2;
}

struct change {
    int overload;                           /* blocks after the change until the guard switches the preset off, -1 never */
    int tail;                               /* the delay still rings 20 blocks after the change... */
    int whole;                              /* ...and the old preset ran whole beside the new one */
    unsigned cuts;
    float worst;                            /* ms, the slowest block from the change on */
};

/* A preset change with the delay ringing over (as model/rig.c rebuild_spill): the old preset takes old_ms before its
   delay, the new one new_ms, each delay `delay` ms; a dry run sees `seen` of the new one's time. */
static struct change change_preset(float old_ms, float new_ms, float delay, float seen)
{
    static struct chain tail;
    struct engine_stats st;
    struct change r = { -1, 0, 0, 0, 0.0f };
    amp_ms[0] = amp_ms[1] = old_ms;
    tail_ms = delay;
    preset();
    boot();
    engine_set_spill(10000);
    streaming = 1;
    for (int b = 0; b < 20; b++)
        one_block();
    engine_stats(&st);
    CHECK(!st.overloads, "the old preset overloads by itself");
    CHECK(chain_tail(&chain, &tail) && engine_spill(&tail), "no spillover");
    for (int b = 0; b < 5; b++)             /* the new preset loads */
        one_block();
    preset();
    amp_ms[0] = new_ms;
    dry_seen = seen;
    engine_spill_fit(&chain);
    engine_resume();
    for (int b = 0; b < 400 && r.overload < 0; b++) {
        r.whole |= b < 4 && engine_spilling() && !(tail.skip & 1u);
        one_block();
        if (b == 20)
            r.tail = engine_spilling();
        if (engine_overload_take())
            r.overload = b;
    }
    engine_stats(&st);
    r.cuts = st.spill_cuts;
    r.worst = st.worst_ms;
    CHECK(r.overload >= 0 || (chain.slot[0].enabled && chain.slot[1].enabled), "blocks switched off without an overload");
    streaming = 0;
    cycles = 0;
    amp_ms[0] = amp_ms[1] = tail_ms = 0;
    return r;
}

/* The room made for the new preset before it plays (engine_spill_fit): no block of the change longer than the two
   presets' own, so none late at the output. Times of 1.451 ms: 0.145 = 10 %. */
static void test_spill_fit(void)
{
    struct change c = change_preset(0.145f, 0.145f, 0.29f, 1.0f);   /* 30 % each: all of it fits */
    CHECK(c.whole && c.tail && !c.cuts && c.overload < 0, "30 %%: whole %d, tail %d, %u cut", c.whole, c.tail, c.cuts);

    c = change_preset(0.29f, 0.29f, 0.29f, 1.0f);       /* 40 % each, half of it the delay: the tail fits */
    CHECK(!c.whole && c.tail && !c.cuts && c.overload < 0, "40 %%: whole %d, tail %d, %u cut", c.whole, c.tail, c.cuts);
    CHECK(c.worst < 1.05f, "40 %%: a block of %.2f ms", c.worst);

    c = change_preset(0.435f, 0.435f, 0.435f, 1.0f);    /* 60 % each, half of it the delay: not even the tail */
    CHECK(!c.whole && !c.tail && c.cuts == 1 && c.overload < 0, "60 %%: whole %d, tail %d, %u cut", c.whole, c.tail, c.cuts);
    CHECK(c.worst < 0.9f, "60 %%: a block of %.2f ms", c.worst);

    c = change_preset(0.44f, 0.44f, 0.1f, 0.9f);        /* a little over what the dry run told: the old amp goes, not the tail */
    CHECK(c.whole && c.worst > 1.05f, "37 %%: whole %d, a block of %.2f ms", c.whole, c.worst);
    CHECK(c.tail && !c.cuts, "37 %%: tail %d, %u cut", c.tail, c.cuts);

    c = change_preset(0.87f, 0.0f, 0.2f, 1.0f);         /* an old preset of 74 % to a light one: its delay rings on */
    CHECK(c.tail && !c.cuts, "74 %% to 14 %%: tail %d, %u cut", c.tail, c.cuts);

    c = change_preset(0.29f, 1.015f, 0.29f, 1.0f);      /* the new one takes 90 % by itself: the guard's, at once */
    CHECK(c.overload == 2, "a preset over the limit by itself: overload at %d", c.overload);
}

/* Issue #35: a new preset that takes more than its dry run told. The tail is cut while both play, and the blocks it still
   takes (the old chain whole, its delay, its last block fading) are three slow ones in a row: they must not switch the
   new preset off. */
static void test_spill_overload(void)
{
    struct change c = change_preset(0.435f, 0.435f, 0.435f, 0.0f);  /* 60 % each, half of it the delay */
    CHECK(c.worst > 1.25f, "the change was not slow (%.2f ms)", c.worst);
    CHECK(c.overload < 0, "two presets of 60 %%: overload %d blocks after the change", c.overload);
    CHECK(!c.tail && c.cuts == 1, "two presets of 60 %%: tail %d, %u cut", c.tail, c.cuts);

    c = change_preset(0.3f, 0.5f, 0.32f, 0.0f);         /* slow, not late: faded over some blocks, then gone */
    CHECK(!c.tail && c.cuts == 1 && c.overload < 0, "1.14 ms: tail %d, %u cut, overload %d", c.tail, c.cuts, c.overload);

    c = change_preset(0.29f, 1.015f, 0.29f, 0.0f);      /* 90 % by itself: three blocks after the tail's */
    CHECK(c.overload == 5, "a preset over the limit by itself: overload at %d", c.overload);
}

/* Issue #35: a block whose sound runs away (huge, infinite or no number at all) is silenced before it reaches what no preset
   change resets (the output filters, the meters, the global EQ), so the next preset sounds. */
static void test_runaway(void)
{
    static const float what[] = { NAN, INFINITY, -INFINITY, 1e30f, -1e12f };
    boot();
    play_rms(0, 40);
    double l = play_rms(0, 40), s = play_rms(1, 40);
    for (unsigned i = 0; i < sizeof what / sizeof what[0]; i++) {
        struct engine_stats st;
        boot();
        play_rms(0, 40);
        CHECK(!engine_runaway(), "%g: told before it happened", what[i]);
        gone[0] = what[i];
        double r = play_rms(0, 20);
        CHECK(r < l * 0.5, "%g: RMS %g on the outputs while it lasts (%g before)", what[i], r, l);
        play_rms(0, 200);
        r = play_rms(0, 40);
        CHECK(r < l * 1e-3, "%g: RMS %g on the outputs, not silence", what[i], r);
        CHECK(engine_runaway(), "%g: not told", what[i]);
        gone[0] = 0;                            /* another preset, or this one started again */
        engine_suspend();
        engine_resume();
        CHECK(!engine_runaway(), "%g: still told after a restart", what[i]);
        engine_stats(&st);
        blk = 0;
        play_rms(0, 40);
        double l2 = play_rms(0, 40), s2 = play_rms(1, 40);
        CHECK(near(l2 / l, 1), "%g: L at %g of its level afterwards", what[i], l2 / l);
        CHECK(near(s2 / s, 1), "%g: the FX send at %g of its level afterwards", what[i], s2 / s);
        engine_stats(&st);
        CHECK(isfinite(st.preset_rms) && st.preset_rms < 1, "%g: the PRESET meter at %g afterwards", what[i], st.preset_rms);
        CHECK(st.runaways == 1, "%g: counted %u times", what[i], st.runaways);

        static struct chain tail;               /* the preset left behind runs away while it rings over the next one */
        preset();
        boot();
        engine_set_spill(10000);
        streaming = 1;                          /* engine_spill hands over only then */
        play_rms(0, 40);
        CHECK(chain_tail(&chain, &tail) && engine_spill(&tail), "no spillover");
        play_rms(0, 5);
        preset();
        engine_resume();
        play_rms(0, 5);
        CHECK(engine_spilling(), "%g: the tail does not ring", what[i]);
        gone[1] = what[i];
        play_rms(0, 1);
        CHECK(!engine_spilling(), "%g: the tail still rings", what[i]);
        CHECK(!engine_runaway(), "%g: the tail silenced the new preset", what[i]);
        play_rms(0, 40);
        blk = 0;
        play_rms(0, 40);
        l2 = play_rms(0, 40);
        CHECK(near(l2 / l, 1), "%g in the tail: L at %g of its level afterwards", what[i], l2 / l);
        gone[1] = 0;
        streaming = 0;
        engine_set_spill(0);
    }
}

int main(void)
{
    test_defaults();
    test_gains();
    test_hold();
    test_stomp_view();
    test_boot_anim();
    test_sleep();
    test_idle_off();
    test_power();
    test_editors_off();
    test_preset_meter();
    test_spill_fit();
    test_spill_overload();
    test_runaway();
    printf("%d checks, %d failed\n", test_checks, test_failures);
    return test_failures ? 1 : 0;
}
