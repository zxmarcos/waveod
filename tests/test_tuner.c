/* Tuner pitch detection on synthetic strings, the tuner with its strummed reading on and off, and the settings record
   next to the original's records. */
#include "dsp/pitch.h"
#include "dsp/polytune.h"
#include "engine/audio_engine.h"
#include "fw/flash_map.h"
#include "model/tuner.h"
#include "fw/settings_record.h"
#include "host/host.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* a plucked-string-like tone at 44.1 kHz, decimated by pair averages like the engine does */
static void string_tone(float *out, float hz, float level, unsigned seed)
{
    srand(seed);
    for (int i = 0; i < PITCH_N; i++) {
        float v[2];
        for (int k = 0; k < 2; k++) {
            float t = (float)(2 * i + k) / 44100.0f, s = 0;
            for (int h = 1; h <= 8; h++)                  /* strong upper harmonics, the 2nd strongest */
                s += (h == 2 ? 1.2f : 1.0f / (float)h) * sinf(6.2831853f * hz * (float)h * t + 0.7f * (float)h);
            v[k] = level * s / 3.0f + level * 0.01f * ((float)rand() / RAND_MAX - 0.5f);
        }
        out[i] = 0.5f * (v[0] + v[1]);
    }
}

static float cents_off(float got, float want)
{
    return 1200.0f * pitch_log2(got / want);
}

static void test_pitch(void)
{
    static const float notes[] = { 55.0f, 61.74f, 82.41f, 110.0f, 146.83f, 196.0f, 246.94f, 329.63f, 440.0f,
                                   659.26f, 987.77f };
    static float buf[PITCH_N];
    float worst = 0;
    for (unsigned i = 0; i < sizeof notes / sizeof notes[0]; i++) {
        for (int detune = -30; detune <= 30; detune += 15) {
            float f = notes[i] * powf(2.0f, (float)detune / 1200.0f);
            string_tone(buf, f, 0.05f, i * 7 + (unsigned)detune + 100);
            struct pitch_result r;
            pitch_detect(buf, &r);
            float err = r.hz > 0 ? cents_off(r.hz, f) : 9999.0f;
            if (fabsf(err) > fabsf(worst))
                worst = err;
            CHECK(r.hz > 0 && fabsf(err) < 1.0f && r.clarity > 0.8f, "%.2f Hz read as %.2f Hz (%.2f cents, clarity %.2f)",
                  f, r.hz, err, r.clarity);
        }
    }
    printf("tuner: worst error %.3f cents over %d tones\n", worst, (int)(sizeof notes / sizeof notes[0]) * 5);

    memset(buf, 0, sizeof buf);
    struct pitch_result r;
    pitch_detect(buf, &r);
    CHECK(r.hz == 0, "silence gave %.2f Hz", r.hz);
    for (int i = 0; i < PITCH_N; i++)
        buf[i] = 0.05f * ((float)rand() / RAND_MAX - 0.5f);
    pitch_detect(buf, &r);
    CHECK(r.hz == 0 || r.clarity < 0.8f, "noise gave %.2f Hz with clarity %.2f", r.hz, r.clarity);

    for (float x = 0.01f; x < 1000.0f; x *= 1.37f)
        CHECK(fabsf(pitch_log2(x) - log2f(x)) < 2e-6f * (1.0f + fabsf(log2f(x))), "log2(%g)", x);
}

/* The strummed reading (dsp/polytune.h) on synthetic open strings: each with its own detune (cents[], NAN: not
   played), a little stiffness, twelve partials falling as 1 / h and decaying, 15 ms apart; decimated by pair
   averages and fed in chunks as the engine feeds the tuner. true_hz gets each string's pitch as the reading takes it:
   half its second partial. */
#define STRUM_N 28665                           /* 1.3 s at 22050 Hz: an integer constant (a static array's size) */

static void strum(float *out, const float *cents, float a4, float *true_hz, unsigned seed)
{
    static const int midi[POLYTUNE_STRINGS] = { 40, 45, 50, 55, 59, 64 };
    srand(seed);
    memset(out, 0, sizeof(float) * STRUM_N);
    int played = 0;
    for (int s = 0; s < POLYTUNE_STRINGS; s++) {
        if (isnan(cents[s]))
            continue;
        const double f0 = a4 * pow(2.0, (midi[s] - 69 + cents[s] / 100.0) / 12.0), B = 1e-4 * (1.0 + 0.3 * s);
        const double t0 = 0.05 + 0.015 * played++, level = 0.05 * (0.8 + 0.4 * rand() / RAND_MAX);
        double ph[12];
        for (int h = 0; h < 12; h++)
            ph[h] = 6.2831853 * rand() / RAND_MAX;
        true_hz[s] = (float)(f0 * sqrt(1.0 + 4.0 * B));
        for (int i = 0; i < STRUM_N; i++) {
            double v = 0;
            for (int k = 0; k < 2; k++) {
                const double t = (2 * i + k) / 44100.0 - t0;
                if (t < 0)
                    continue;
                for (int h = 1; h <= 12; h++)
                    v += 0.5 * level / h * exp(-t * (0.6 + 0.25 * h)) *
                         sin(6.2831853 * h * f0 * sqrt(1.0 + B * h * h) * t + ph[h - 1]);
            }
            out[i] += (float)v;
        }
    }
}

static int read_strings(const float *x, int n, float a4, int chunk, struct polytune_string *out)
{
    static struct polytune p;
    polytune_init(&p, a4);
    for (int i = 0; i < n; i += chunk)
        polytune_feed(&p, x + i, n - i < chunk ? n - i : chunk);
    return polytune_get(&p, out);
}

static void test_polytune(void)
{
    static float x[STRUM_N];
    struct polytune_string r[POLYTUNE_STRINGS], r2[POLYTUNE_STRINGS];
    float f[POLYTUNE_STRINGS], worst_low = 0, worst_high = 0;
    /* strums: the four lower strings anywhere within 30 cents, the two higher ones too; the low E and the A within
       10 (their harmonics pull the B and the high E by a fifth of how far off they are) */
    for (unsigned seed = 1; seed <= 12; seed++) {
        float cents[POLYTUNE_STRINGS];
        srand(seed * 77);
        for (int s = 0; s < POLYTUNE_STRINGS; s++)
            cents[s] = ((float)rand() / RAND_MAX - 0.5f) * (s < 2 ? 20.0f : 60.0f);
        strum(x, cents, 440.0f, f, seed);
        int low = read_strings(x, STRUM_N, 440.0f, 256, r);
        CHECK(low == 4, "strum %u: %d of the four lower strings sound", seed, low);
        for (int s = 0; s < POLYTUNE_STRINGS; s++) {
            float err = r[s].valid ? cents_off(r[s].hz, f[s]) : 9999.0f;
            float *w = s < 4 ? &worst_low : &worst_high;
            if (fabsf(err) > fabsf(*w))
                *w = err;
            CHECK(r[s].valid && fabsf(err) < (s < 4 ? 1.5f : 12.0f), "strum %u, string %d: %.2f Hz read as %.2f (%.2f cents)",
                  seed, s, f[s], r[s].hz, err);
            CHECK(fabsf(r[s].cents - (cents[s] + cents_off(f[s], 440.0f * powf(2.0f, ((float)(s < 4 ? 40 + 5 * s : s == 4 ? 59 : 64) -
                  69.0f + cents[s] / 100.0f) / 12.0f)) + err)) < 0.05f, "strum %u, string %d: cents %.2f", seed, s, r[s].cents);
        }
    }
    printf("tuner, strummed: worst error %.2f cents on the four lower strings, %.2f on the B and the high E (12 strums)\n",
           worst_low, worst_high);

    /* chunks of any size read the same as chunks of 256 */
    float cents[POLYTUNE_STRINGS] = { 3, -4, 12, -20, 8, -6 };
    strum(x, cents, 440.0f, f, 99);
    read_strings(x, STRUM_N, 440.0f, 256, r);
    read_strings(x, STRUM_N / 100 * 100 >= STRUM_N - 255 ? STRUM_N : STRUM_N, 440.0f, 100, r2);
    for (int s = 0; s < POLYTUNE_STRINGS; s++)
        CHECK(r[s].valid == r2[s].valid && fabsf(r[s].hz - r2[s].hz) < 0.02f, "string %d: %.3f Hz in chunks of 256, %.3f of 100",
              s, r[s].hz, r2[s].hz);

    /* another reference: the cents are against it */
    for (float a4 = 430.0f; a4 <= 450.0f; a4 += 20.0f) {
        float flat[POLYTUNE_STRINGS] = { 0, 0, 0, 0, 0, 0 };
        strum(x, flat, a4, f, 5);
        read_strings(x, STRUM_N, a4, 256, r);
        for (int s = 0; s < 4; s++)
            CHECK(r[s].valid && fabsf(r[s].cents - cents_off(f[s], f[s] / sqrtf(1.0f + 4e-4f * (1.0f + 0.3f * (float)s)))) < 1.0f,
                  "A4 %.0f, string %d: %.2f cents", a4, s, r[s].cents);
    }

    /* the low E alone: its harmonics land on the B and the high E, but one lower string is no strum */
    float lone[POLYTUNE_STRINGS] = { -12, NAN, NAN, NAN, NAN, NAN };
    strum(x, lone, 440.0f, f, 3);
    int low = read_strings(x, STRUM_N, 440.0f, 256, r);
    CHECK(low == 1 && r[0].valid && fabsf(cents_off(r[0].hz, f[0])) < 1.0f, "a lone low E: %d lower strings, %.2f Hz for %.2f",
          low, r[0].hz, f[0]);
    CHECK(!r[1].valid && !r[2].valid && !r[3].valid, "a lone low E lit the A, the D or the G");

    /* silence and noise: nothing */
    memset(x, 0, sizeof x);
    CHECK(read_strings(x, STRUM_N, 440.0f, 256, r) == 0, "silence");
    for (int s = 0; s < POLYTUNE_STRINGS; s++)
        CHECK(!r[s].valid, "silence lit string %d", s);
    srand(1);
    for (int i = 0; i < STRUM_N; i++)
        x[i] = 0.2f * ((float)rand() / RAND_MAX - 0.5f);
    read_strings(x, STRUM_N, 440.0f, 256, r);
    for (int s = 0; s < POLYTUNE_STRINGS; s++)
        CHECK(!r[s].valid, "noise lit string %d (%.2f Hz)", s, r[s].hz);
}

/* The tuner (model/tuner.c) with the strummed reading on and off (Settings > Tuner > Six-string view, settings.tuner_mono):
   the engine's tuner input is played from a buffer, 256 samples per poll, about 12 ms apart. */
static struct {
    const float *x;
    int n, at, budget;                      /* budget: what the engine collected since the last poll */
} feed;
extern uint32_t test_now;                   /* tests/test_midi.c: time_ms */

void engine_set_mute(int on) { (void)on; }
void engine_tuner_feed(int on) { (void)on; }
int engine_tuner_gap(void) { return 0; }
int engine_tuner_read(float *dst, int max)
{
    int n = feed.n - feed.at < max ? feed.n - feed.at : max;
    if (n > feed.budget)
        n = feed.budget;
    feed.budget -= n > 0 ? n : 0;
    memcpy(dst, feed.x + feed.at, sizeof(float) * (n > 0 ? n : 0));
    feed.at += n > 0 ? n : 0;
    return n;
}

/* plays x through the tuner; returns how many polls showed the six strings, and the last one-note reading */
static int play_mode(const float *x, int n, int strummed, struct tuner_reading *note, int *first)
{
    feed.x = x;
    feed.n = n;
    feed.at = 0;
    test_now = 1000;
    tuner_start(440, 1, strummed);
    if (first)
        *first = -1;
    int shown = 0;
    memset(note, 0, sizeof *note);
    while (feed.at < feed.n) {
        feed.budget = 256;
        tuner_poll();
        test_now += 12;
        struct tuner_reading r;
        tuner_get(&r);
        shown += r.strummed;
        if (r.valid) {
            if (first && *first < 0)
                *first = feed.at;
            *note = r;
        }
    }
    tuner_stop();
    test_now = 0;
    return shown;
}

static int play(const float *x, int n, int strummed, struct tuner_reading *note)
{
    return play_mode(x, n, strummed, note, NULL);
}

static void test_strum_setting(void)
{
    static float x[STRUM_N];
    float f[POLYTUNE_STRINGS];
    struct tuner_reading note;
    float cents[POLYTUNE_STRINGS] = { 3, -4, 12, -20, 8, -6 };
    strum(x, cents, 440.0f, f, 99);
    CHECK(play(x, STRUM_N, 1, &note) > 0, "six-string view on: a strum shows the six strings");
    CHECK(play(x, STRUM_N, 0, &note) == 0, "six-string view off: a strum showed the six strings");

    /* off, one string still reads as its note: the A, 10 cents sharp */
    float lone[POLYTUNE_STRINGS] = { NAN, 10, NAN, NAN, NAN, NAN };
    strum(x, lone, 440.0f, f, 4);
    CHECK(play(x, STRUM_N, 0, &note) == 0 && note.valid && note.note == 9 && note.octave == 2 && fabsf(note.cents - 10.0f) < 3.0f,
          "six-string view off: the A read as %d / %d, %.1f cents (valid %d)", note.note, note.octave, note.cents, note.valid);
}

/* A plucked string at 44.1 kHz, decimated by pair averages like the engine does: 30 ms of silence, then the note
   with its partials falling as 1 / h and decaying (the fundamental at `fund` of that: a bass pickup far from the
   bridge gives a weak one). */
#define LOW_LEN 26460                       /* 1.2 s */
#define LOW_ONSET 662                       /* 30 ms */

static void pluck(float *out, float hz, float fund, unsigned seed)
{
    srand(seed);
    for (int i = 0; i < LOW_LEN; i++) {
        float v[2];
        for (int k = 0; k < 2; k++) {
            float t = (float)(2 * i + k) / 44100.0f - (float)LOW_ONSET / 22050.0f, s = 0;
            if (t >= 0)
                for (int h = 1; h <= 10 && hz * (float)h < 10000.0f; h++)
                    s += (h == 1 ? fund : 1.0f / (float)h) * expf(-t * (0.8f + 0.4f * (float)h)) *
                         sinf(6.2831853f * hz * (float)h * t + 0.9f * (float)h);
            v[k] = 0.03f * s + 0.0003f * ((float)rand() / RAND_MAX - 0.5f);
        }
        out[i] = 0.5f * (v[0] + v[1]);
    }
}

/* The sample at which the tuner's earlier analysis (pitch_detect alone: the newest 1024 samples at 22.05 kHz, down to
   52 Hz) first found a clear pitch, polled as the tuner polls; -1 never. */
static int first_clear_before(const float *x, int n)
{
    static float buf[PITCH_N];
    memset(buf, 0, sizeof buf);
    for (int at = 256; at <= n; at += 256) {
        memmove(buf, buf + 256, sizeof(float) * (PITCH_N - 256));
        memcpy(buf + PITCH_N - 256, x + at - 256, sizeof(float) * 256);
        struct pitch_result r;
        pitch_detect(buf, &r);
        if (r.hz > 0 && r.clarity >= 0.8f)
            return at;
    }
    return -1;
}

/* The tuner reads one note from 25 Hz (a five-string bass's low B, a four-string tuned down to A, a bass's low E that
   the 52 Hz range never reached) to a guitar's high notes, with the six-string view on: the right note and octave,
   with a weak fundamental too, no six strings for one string, and the wait for a first reading (after the onset)
   longer only under 52 Hz, against the earlier analysis on the same notes. */
static void test_low(void)
{
    static float x[LOW_LEN];
    static const struct { int midi; float fund; } notes[] = {
        { 21, 1.0f }, { 23, 1.0f }, { 23, 0.25f }, { 26, 1.0f }, { 28, 1.0f }, { 28, 0.25f }, { 33, 1.0f },
        { 29, 1.0f }, { 31, 1.0f }, { 33, 0.25f }, { 38, 1.0f }, { 40, 1.0f }, { 43, 1.0f }, { 45, 1.0f }, { 48, 1.0f }, { 52, 1.0f },
        { 55, 1.0f }, { 64, 1.0f }, { 67, 1.0f }, { 76, 1.0f }, { 83, 1.0f },
    };
    struct tuner_reading note;
    float worst = 0, wait_low = 0, wait_high = 0, wait_before = 0;
    for (unsigned i = 0; i < sizeof notes / sizeof notes[0]; i++) {
        for (int detune = -20; detune <= 20; detune += 20) {
            int midi = notes[i].midi;
            float hz = 440.0f * powf(2.0f, ((float)(midi - 69) + (float)detune / 100.0f) / 12.0f);
            pluck(x, hz, notes[i].fund, i * 5 + (unsigned)detune + 300);
            int first, strummed = play_mode(x, LOW_LEN, 1, &note, &first);
            int got = note.valid ? (note.octave + 1) * 12 + note.note : -1;
            float err = note.cents - (float)detune;
            if (got == midi && fabsf(err) > fabsf(worst))
                worst = err;
            CHECK(strummed == 0 && got == midi && fabsf(err) < 2.0f,
                  "tuner: %.2f Hz (midi %d, fundamental %.2f) read as midi %d, %.1f cents, strummed %d", hz, midi,
                  notes[i].fund, got, note.cents, strummed);
            float ms = (float)(first - LOW_ONSET) * 1000.0f / 22050.0f;
            if (detune == 0 && notes[i].fund == 1.0f) {
                if (midi < 32 && ms > wait_low)
                    wait_low = ms;
                if (midi >= 33) {
                    if (ms > wait_high)
                        wait_high = ms;
                    float b = (float)(first_clear_before(x, LOW_LEN) - LOW_ONSET) * 1000.0f / 22050.0f;
                    if (b > wait_before)
                        wait_before = b;
                }
            }
        }
    }
    printf("tuner, 25 Hz up: worst error %.2f cents; first reading after %.0f ms below 52 Hz, %.0f ms above "
           "(the 52 Hz analysis: %.0f ms)\n", worst, wait_low, wait_high, wait_before);
    CHECK(wait_low < 130.0f, "tuner: the notes under 52 Hz took %.0f ms to show", wait_low);
    CHECK(wait_high <= wait_before + 15.0f, "tuner: the notes from 52 Hz took %.0f ms, the 52 Hz analysis %.0f ms",
          wait_high, wait_before);
}

/* The in-tune light (green) must not blink while the reading jitters around 3 cents: it enters green
   under 3 and only leaves it at 6 or more. */
static void test_tuned(void)
{
    CHECK(tuner_tuned(0, 2.9f) == 1, "2.9 cents is in tune");
    CHECK(tuner_tuned(0, -2.9f) == 1, "-2.9 cents is in tune");
    CHECK(tuner_tuned(0, 3.1f) == 0, "3.1 cents is not in tune");
    CHECK(tuner_tuned(0, -3.1f) == 0, "-3.1 cents is not in tune");
    CHECK(tuner_tuned(1, 3.1f) == 1, "3.1 cents stays green once in tune");
    CHECK(tuner_tuned(1, -5.9f) == 1, "-5.9 cents stays green once in tune");
    CHECK(tuner_tuned(1, 6.1f) == 0, "6.1 cents leaves green");
    CHECK(tuner_tuned(1, -6.1f) == 0, "-6.1 cents leaves green");
    /* a reading jittering around the threshold enters green once and never blinks again */
    int tuned = 0, toggles = 0, prev = tuned;
    static const float jitter[] = { 3.4f, 2.9f, 3.6f, 2.6f, 4.4f, 3.1f, 2.8f, 3.9f };
    for (unsigned i = 0; i < sizeof jitter / sizeof jitter[0]; i++) {
        tuned = tuner_tuned(tuned, jitter[i]);
        toggles += tuned != prev;
        prev = tuned;
    }
    CHECK(toggles == 1, "the light blinked %d times over a jittering reading", toggles);
    /* a real excursion (7 cents) still leaves green, and coming back under 3 returns it */
    tuned = 1;
    CHECK(tuner_tuned(tuned, 7.0f) == 0, "7 cents leaves green");
    CHECK(tuner_tuned(0, 2.5f) == 1, "back under 3 cents returns to green");
}

/* The strummed view must not flip back to one note while several strings still ring: a strum decays
   unevenly, so one string can read clearly for a moment while the others sound. Only when fewer than
   two of the four lower strings sound does the one-note view come back. */
static void test_view(void)
{
    struct tuner_view_state v = { 0 };
    /* a strum: no clear pitch, three lower strings */
    for (int i = 0; i < 3; i++)
        tuner_view_step(&v, 0, 3);
    CHECK(v.strummed == 1, "a strum shows the six strings");
    /* a string momentarily clear while the others still ring: no flip */
    for (int i = 0; i < 6; i++)
        tuner_view_step(&v, 1, 3);
    CHECK(v.strummed == 1, "a momentarily clear string flipped the strummed view");
    /* one lower string alone goes back to the note */
    for (int i = 0; i < 3; i++)
        tuner_view_step(&v, 0, 1);
    CHECK(v.strummed == 0, "one lower string stays in the strummed view");
    /* and a string whose harmonics light the high strings is still one string, not a strum */
    for (int i = 0; i < 6; i++)
        tuner_view_step(&v, 0, 1);
    CHECK(v.strummed == 0, "one string alone re-entered the strummed view");
    /* two lower strings are a strum again */
    for (int i = 0; i < 3; i++)
        tuner_view_step(&v, 0, 2);
    CHECK(v.strummed == 1, "two lower strings do not show the strum");
}

static void test_settings_record(void)
{
    memset(host_flash_image() + FLASH_RECORD_STORE, 0xff, FLASH_RECORD_STORE_SIZE);
    struct preset_source src;
    presets_open(&src);
    uint8_t in[6] = { 70, 1, 0, 0, 0xb6, 0x01 }, out[6];
    CHECK(settings_record_read(&src, out, sizeof out) < 0, "no settings on a blank store");
    CHECK(settings_record_write(&src, in, sizeof in) == 0, "write settings");
    CHECK(settings_record_read(&src, out, sizeof out) == 6 && memcmp(in, out, 6) == 0, "read back");
    CHECK(store_record(&src.store, 299) != 0, "kept in record 299");
    for (int i = 0; i < PRESET_COUNT; i++)
        CHECK(src.map[i] != 299, "a preset uses record 299");

    /* a pedal whose preset map points at 299: the settings move to 298, the preset is not touched */
    src.map[7] = 299;
    CHECK(settings_record_read(&src, out, sizeof out) < 0, "299 belongs to a preset now");
    CHECK(settings_record_write(&src, in, sizeof in) == 0 && store_record(&src.store, 298), "moved to 298");
    memset(host_flash_image() + FLASH_RECORD_STORE, 0xff, FLASH_RECORD_STORE_SIZE);
}

void test_tuner(void)
{
    test_pitch();
    test_polytune();
    test_tuned();
    test_view();
    test_strum_setting();
    test_low();
    test_settings_record();
}
