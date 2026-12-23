#include "model/tuner.h"
#include "dsp/pitch.h"
#include "dsp/polytune.h"
#include "dsp/halfband.h"
#include "engine/audio_engine.h"
#include "platform/time.h"
#include <string.h>
#include "platform/sdram.h"
#include "ui/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define HOP          256                    /* new samples between estimates */
#define MIN_CLARITY  0.80f
#define HOLD_MS      400
#define SMOOTH       0.35f                  /* weight of a new estimate while the note holds */
#define STRUM_EVERY  4                      /* the strummed reading is given every so many estimates (46 ms) */
#define LOW_N        1024                   /* the input halved again, at 11.025 kHz (93 ms) */

/* Two analyses per estimate, both on the newest samples. The short one is pitch_detect on the input at 22.05 kHz
   (46 ms, 52 Hz to 1.1 kHz). The long one runs on the input halved again to 11.025 kHz and reaches 25 Hz (below a
   five-string bass's low B, 30.9 Hz) but needs 81 ms of the note; its top, 788 Hz, keeps it off the high notes, where
   11.025 kHz would cost precision. So every note from 52 Hz up reads as soon as with the short one alone. */
static const struct pitch_cfg long_cfg = { PITCH_RATE / 2, 890, 448, 14, 441 };
#define LONG_ONLY_HZ 54.0f                  /* under this only the long one is trusted (the short one stops at 52 Hz) */

static struct {
    int running;
    float a4;
    float buf[PITCH_N];                     /* the input at 22.05 kHz, oldest first */
    int fresh;                              /* samples received since the last estimate */
    int candidate, candidate_count;         /* a different note waiting for confirmation (midi number) */
    int shown_midi;
    uint32_t seen_at;
    struct tuner_reading r;
    struct polytune strings;
    struct tuner_view_state view;           /* the strummed / one-note view and its hysteresis */
    int strum_tick;
    int strummed_on;                        /* the six strings are analysed (tuner_start) */
    float low[LOW_N];                       /* the input at 11.025 kHz, oldest first */
    float hb[HALFBAND_STATE];               /* the 2:1 half-band's state */
    float even;                             /* a sample waiting for its pair */
    int has_even;
} t SDRAM_BSS;

static const char *const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

const char *tuner_note_name(int note)
{
    return note >= 0 && note < 12 ? names[note] : "-";
}

void tuner_start(uint16_t a4_hz, int mute, int strummed)
{
    memset(&t, 0, sizeof t);
    t.a4 = a4_hz ? (float)a4_hz : 440.0f;
    t.running = 1;
    t.strummed_on = strummed != 0;
    t.shown_midi = -1;
    polytune_init(&t.strings, t.a4);
    engine_set_mute(mute);
    engine_tuner_feed(1);
}

void tuner_stop(void)
{
    engine_tuner_feed(0);
    engine_set_mute(0);
    t.running = 0;
}

int tuner_running(void)
{
    return t.running;
}

static int analyse_note(const struct pitch_result *pr, uint32_t now);

static int round_int(float v)
{
    return (int)(v >= 0 ? v + 0.5f : v - 0.5f);
}

/* The strummed reading. clear: this estimate found one clear pitch (a string alone: the one-note reading is the
   one to show). Which view to show is tuner_view_step's (model/tuner.h): it trusts the four lower strings, not
   every string, so a lone string's harmonics on the B and the high E do not pass for a strum. */
static int analyse_strings(int clear)
{
    struct polytune_string s[POLYTUNE_STRINGS];
    int low = polytune_get(&t.strings, s);
    tuner_view_step(&t.view, clear, low);
    int strummed = t.view.strummed, changed = strummed != t.r.strummed;
    t.r.strummed = strummed;
    if (!strummed)
        return changed;
    if (!changed && ++t.strum_tick < STRUM_EVERY)
        return 0;
    t.strum_tick = 0;
    for (int i = 0; i < POLYTUNE_STRINGS; i++) {
        t.r.string[i].valid = s[i].valid;
        t.r.string[i].cents = s[i].cents;
    }
    return 1;
}

static int is_clear(const struct pitch_result *p)
{
    return p->hz > 0 && p->clarity >= MIN_CLARITY;
}

/* The estimate: the short analysis when it is clear, as before the long one existed, but not at the bottom of its
   range (under LONG_ONLY_HZ: a lower note's dip runs into the end of its search there and reads a few cents to a
   semitone high), and not when the long one is clear there and the short one found its octave above (a low note with a
   weak fundamental: the short one reads the second partial). The long one otherwise (a note under 54 Hz). */
static void estimate(struct pitch_result *out)
{
    struct pitch_result l, s;
    pitch_detect_cfg(t.low + LOW_N - long_cfg.n, &long_cfg, &l);
    pitch_detect(t.buf, &s);
    int lc = is_clear(&l), sc = is_clear(&s) && s.hz >= LONG_ONLY_HZ;
    if (sc && lc && l.hz < LONG_ONLY_HZ) {
        float r = s.hz / l.hz;
        *out = r > 1.94f && r < 2.06f ? l : s;
    } else {
        *out = sc ? s : l;
    }
}

/* the input halved to 11.025 kHz into t.low */
static void feed_low(const float *in, int n)
{
    float half[HOP / 2 + 1];
    int m = 0;
    for (int i = 0; i < n; i++) {
        if (t.has_even)
            half[m++] = halfband_pair(t.hb, t.even, in[i]);
        else
            t.even = in[i];
        t.has_even = !t.has_even;
    }
    memmove(t.low, t.low + m, sizeof(float) * (LOW_N - m));
    memcpy(t.low + LOW_N - m, half, sizeof(float) * m);
}

static int analyse(void)
{
    struct pitch_result p;
    estimate(&p);
    uint32_t now = time_ms();
    int clear = is_clear(&p);
    if (t.strummed_on && analyse_strings(clear))
        return 1 | analyse_note(&p, now);
    return analyse_note(&p, now);
}

static int analyse_note(const struct pitch_result *pr, uint32_t now)
{
    struct pitch_result p = *pr;
    if (p.hz <= 0 || p.clarity < MIN_CLARITY) {
        if (t.r.valid && now - t.seen_at > HOLD_MS) {
            t.r.valid = 0;
            t.shown_midi = -1;
            return 1;
        }
        return 0;
    }
    float midi = 69.0f + 12.0f * pitch_log2(p.hz / t.a4);
    int n = round_int(midi);
    float cents = (midi - (float)n) * 100.0f;
    if (n != t.shown_midi) {
        /* a new note: show it once it is seen twice in a row (or at once when nothing is shown) */
        if (t.shown_midi >= 0 && (n != t.candidate || ++t.candidate_count < 2)) {
            if (n != t.candidate) {
                t.candidate = n;
                t.candidate_count = 1;
            }
            return 0;
        }
        t.shown_midi = n;
        t.r.cents = cents;
        t.r.hz = p.hz;
    } else {
        t.r.cents += SMOOTH * (cents - t.r.cents);
        t.r.hz += SMOOTH * (p.hz - t.r.hz);
    }
    t.candidate_count = 0;
    t.seen_at = now;
    t.r.valid = 1;
    t.r.note = ((n % 12) + 12) % 12;
    t.r.octave = n / 12 - 1;
    return 1;
}

int tuner_poll(void)
{
    if (!t.running)
        return 0;
    float in[HOP];
    int changed = 0, n;
    while ((n = engine_tuner_read(in, HOP)) > 0) {
        if (engine_tuner_gap() && t.strummed_on)
            polytune_reset(&t.strings);         /* samples were lost: the frames before them do not go on */
        if (t.strummed_on)
            polytune_feed(&t.strings, in, n);   /* off: the strings cost nothing */
        feed_low(in, n);
        memmove(t.buf, t.buf + n, sizeof(float) * (PITCH_N - n));
        memcpy(t.buf + PITCH_N - n, in, sizeof(float) * n);
        t.fresh += n;
        if (t.fresh >= HOP) {
            t.fresh = 0;
            changed |= analyse();
        }
    }
    if (t.r.valid && time_ms() - t.seen_at > HOLD_MS) {
        t.r.valid = 0;
        t.shown_midi = -1;
        changed = 1;
    }
    return changed;
}

void tuner_get(struct tuner_reading *out)
{
    *out = t.r;
}
