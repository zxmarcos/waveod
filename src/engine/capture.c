#include "engine/capture.h"
#include "engine/audio_engine.h"
#include "dsp/deconv.h"
#include "dsp/eqmatch.h"
#include "dsp/fmath.h"
#include "dsp/minphase.h"
#include "dsp/psd.h"
#include "dsp/sweep.h"
#include "fw/bytes.h"
#include "fw/ir2k_format.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "fw/wv_store.h"
#include "platform/audio.h"
#include "platform/sdram.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include <string.h>

/* sqrt and round-to-nearest (VSQRT and VCVTR in the firmware; no library call there, as nam_block.c's) */
static inline float sqrt_f(float x)
{
#if defined(__arm__)
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(x));
    return r;
#else
    return __builtin_sqrtf(x);
#endif
}

static inline long lrint_f(float x)
{
#if defined(__arm__)
    return (long)__builtin_rintf(x);        /* VRINTX + VCVT: to nearest, the FPSCR's default */
#else
    return lrintf(x);
#endif
}

#define SWEEP_SECONDS  0.5f
#define SWEEP_SAMPLES  22050                  /* 0.5 s at AUDIO_RATE; precomputed in the main loop */
#define TAIL_SECONDS   0.6f
#define RETURN_RING    16384                  /* 371 ms: the ISR writes, capture_poll deconvolves */
#define DB_PER_LOG     8.685889638f           /* 20 / ln(10): an amplitude in dB */
#define POW_DB_PER_LOG 4.342944819f           /* 10 / ln(10): a power ratio in dB */
#define LN10_F         2.302585093f
#define TAP_SCALE      32768.0f               /* the TCAP record's int16 taps: a 0.99 peak is 32440 */
#define EQ_LEVEL_LO    30.0f                  /* the level trim's band, as the correction's */
#define EQ_LEVEL_HI    18000.0f
#define EQ_SILENT_HI   8000.0f                /* the silent-source refusal's band's top */
#define EQ_SILENT_POWER 1e-7f                 /* its mean bin power: white noise about 99 dB below full scale */

/* The analysis lives in the looper's SDRAM buffer while that buffer is idle. Layout, in order: the PSD instance
   and its FFT tables, the minimum-phase working memory, the precomputed sweep, then the deconvolver and its
   FFT/work slabs. The EQ modes (Guitar / Stomp / Amp) add their two PSDs (the target and the source), the
   cross-spectrum the simultaneous take accumulates, the spectra the analysis pass reads and the 512-tap FIR it
   leaves for capture_result_fir. The rings are separate because the interrupt writes them while the main loop owns
   the analysis blocks. */
struct capture_analysis {
    struct psd psd;
    uint32_t psd_mem[RFFT_MEM_WORDS(PSD_N)];
    uint32_t minphase_mem[MINPHASE_MEM_WORDS(PSD_BINS)];
    float sweep_samples[SWEEP_SAMPLES];
    struct deconv deconv;
    uint32_t deconv_mem[DECONV_MEM_WORDS(DECONV_BLOCK)];
    struct psd psd_target, psd_source;        /* the EQ modes' target (return / instrument 2) and source; the Guitar
                                                 mode's current take's first and second half (the stability gate) */
    uint32_t psd_target_mem[RFFT_MEM_WORDS(PSD_N)];
    uint32_t psd_source_mem[RFFT_MEM_WORDS(PSD_N)];
    float eq_cross_re[PSD_BINS];              /* sum T conj(S) over the windows, psd_push_cross's ... */
    float eq_cross_im[PSD_BINS];              /* ... real and imaginary parts (the real coherence's input) */
    float eq_target[PSD_BINS];                /* psd_power's output for the target ... */
    float eq_source[PSD_BINS];                /* ... and for the source; the Guitar take's two halves' power */
    float guit_mid[PSD_BINS];                 /* the Guitar mode's target take, its halves combined: the second take
                                                 reuses psd_target / psd_source (and eq_target / eq_source) for
                                                 its own halves, so the target is kept here until the curve */
    float eq_mag[PSD_BINS];                   /* the correction in dB, then its linear magnitude */
    float eq_curve_db[CAP_CURVE_POINTS];      /* the same curve, log-spaced 30 Hz-18 kHz, for the result page */
    float eq_fir[MINPHASE_TAPS];              /* minphase_fir's output */
    int16_t eq_taps[TCAP_TAPS];               /* the same, quantised as the TCAP record stores it */
    float eq_level_db, eq_boost_db, eq_cut_db;
    float eq_coherence, eq_xcoherence;        /* the shape proxy (a diagnostic) and the real gate */
};

#define PSD_BYTES       (sizeof(struct psd) + sizeof(uint32_t) * RFFT_MEM_WORDS(PSD_N))
#define MINPHASE_BYTES  (sizeof(uint32_t) * MINPHASE_MEM_WORDS(PSD_BINS))
#define SWEEP_BYTES     (sizeof(float) * SWEEP_SAMPLES)
#define DECONV_BYTES    (sizeof(struct deconv) + sizeof(uint32_t) * DECONV_MEM_WORDS(DECONV_BLOCK))
#define EQ_BYTES        (2 * PSD_BYTES + sizeof(float) * (6 * PSD_BINS + CAP_CURVE_POINTS + MINPHASE_TAPS) + \
                         sizeof(int16_t) * TCAP_TAPS)
#define ANALYSIS_BYTES  (PSD_BYTES + MINPHASE_BYTES + SWEEP_BYTES + DECONV_BYTES + EQ_BYTES)

_Static_assert(sizeof(struct capture_analysis) >= ANALYSIS_BYTES,
               "the capture layout must hold the PSDs, minimum phase, precomputed sweep and deconvolution");
_Static_assert(TCAP_TAPS == MINPHASE_TAPS, "the EQ-match FIR is the TCAP record's 512 int16 taps");

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
_Static_assert(LOOPER_SAMPLES * sizeof(int16_t) >= sizeof(struct capture_analysis),
               "the looper scratch must hold the complete capture analysis");
#else
/* fw-lite has no looper, but its SDRAM area is still available. Never put this block in the OCRAM. */
_Alignas(32) static uint8_t scratch[sizeof(struct capture_analysis)] SDRAM_BSS;
_Static_assert(sizeof(scratch) >= ANALYSIS_BYTES, "the fw-lite capture scratch is too small");
#endif

static float return_ring[RETURN_RING] SDRAM_BSS;
static float source_ring[RETURN_RING] SDRAM_BSS;      /* the EQ modes' source slot / input, beside the return */

/* The loopback calibration (engine/capture.h): the IR as measured, its direct sound's lag, and whether a
   calibration is available and switched on. The correction reuses the deconvolver's slabs, so only the IR and
   the quantised record of the flash write are kept here, both main-loop only. */
static float cal_ir[CAP_CAL_TAPS] SDRAM_BSS;
static uint8_t cal_valid, cal_on;
static int32_t cal_peak;
static int32_t ir_q[CAP_IR_TAPS] SDRAM_BSS;
static uint8_t cal_rec[CAP_CAL_BYTES] SDRAM_BSS;
static uint8_t ir2k_rec[IR2K_BYTES] SDRAM_BSS;      /* an IR2K record on its way to a Clone slot */

_Static_assert(CAP_IR_TAPS * 4 == IRFS_USER_DATA, "a user IR slot is CAP_IR_TAPS int32");
_Static_assert(CAP_IR2K_TAPS == IR2K_TAPS, "the Clone slot's IR is the IR2K format's");
_Static_assert(IR2K_BYTES <= IRFS_CLONE_DATA, "an IR2K record fits one Clone slot");
_Static_assert(CAP_CAL_BYTES <= WVS_PAYLOAD_MAX, "the calibration must fit one record of its bank");
_Static_assert(sizeof(struct capture_cal) == CAP_CAL_HEADER, "struct capture_cal must keep its 20 bytes");

static struct {
    volatile uint8_t phase;                   /* main loop <-> interrupt (enum capture_phase) */
    struct capture_info info;
    int source_slot;
    struct sweep sweep;
    struct capture_analysis *analysis;
    volatile uint32_t head;                   /* return ring: written by the interrupt */
    volatile uint32_t tail;                   /* read by the main loop, read by the interrupt for overflow */
    volatile uint32_t src_head;               /* the EQ modes' source ring, the same two cursors */
    volatile uint32_t src_tail;
    uint32_t received;
    uint32_t take_samples;
    uint32_t send_pos;
    uint32_t in_samples;                      /* the Guitar mode's current take: samples received (the progress
                                                 and the halves' boundary) */
    uint32_t guit_pos;                        /* ... and the samples the two halves have taken (the drain's cursor) */
    uint8_t guit_take;                        /* the Guitar mode's current take: 0 = target, 1 = the player's own */
    uint8_t send_started;                     /* the first send block is out; the next return is aligned */
    uint8_t scratch_held;                     /* looper lease: held until cancel, READY/FAIL included */
    uint8_t cal_take;                         /* this take is the loopback calibration: never corrected */
} cap;

static inline void barrier(void) { __asm__ volatile("" ::: "memory"); }

static void calibrate(struct deconv *d);        /* defined with the calibration below */

static void set_phase(int phase)
{
    cap.info.phase = (uint8_t)phase;
    barrier();
    cap.phase = (uint8_t)phase;
}

static struct capture_analysis *analysis_mem(void)
{
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    unsigned bytes = 0;
    void *p = looper_scratch(&bytes);
    return p && bytes >= sizeof(struct capture_analysis) ? p : 0;
#else
    return (struct capture_analysis *)scratch;
#endif
}

static void release_analysis(void)
{
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    if (cap.scratch_held)
        looper_scratch_release();
#endif
    cap.scratch_held = 0;
    cap.analysis = 0;
}

static float absf_(float v) { return v < 0.0f ? -v : v; }

static void meter(const float *x, int frames, float *peak)
{
    float p = *peak;
    for (int i = 0; i < 2 * frames; i++) {
        float a = absf_(x[i]);
        if (a > p)
            p = a;
    }
    *peak = p;
}

int capture_begin(enum capture_mode mode, int source_slot)
{
    if (cap.phase != CAP_IDLE || mode < CAP_GUIT || mode > CAP_CAB)
        return -1;
    cap.phase = CAP_IDLE;                       /* the interrupt stays out while the scratch is initialised */
    barrier();
    memset(&cap.info, 0, sizeof cap.info);
    cap.info.mode = (uint8_t)mode;
    cap.info.peak = -1;
    cap.info.level_db = -120.0f;
    cap.source_slot = source_slot;
    cap.analysis = analysis_mem();
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    cap.scratch_held = cap.analysis != 0;
#endif
    cap.head = cap.tail = 0;
    cap.src_head = cap.src_tail = 0;
    cap.received = 0;
    cap.take_samples = 1;
    cap.send_pos = 0;
    cap.in_samples = 0;
    cap.guit_pos = 0;
    cap.guit_take = 0;
    cap.send_started = 0;
    cap.cal_take = 0;
    if (!cap.analysis)
        return -1;
    if (mode == CAP_CAB) {
        sweep_init(&cap.sweep, (float)AUDIO_RATE, 20.0f, 20000.0f, SWEEP_SECONDS);
        int sweep_samples = sweep_len(&cap.sweep);
        if (sweep_samples <= 0 || sweep_samples > SWEEP_SAMPLES) {
            release_analysis();
            return -1;
        }
        cap.take_samples = (uint32_t)sweep_samples + (uint32_t)(TAIL_SECONDS * AUDIO_RATE);
        if (deconv_init(&cap.analysis->deconv, &cap.sweep, DECONV_BLOCK, cap.analysis->deconv_mem,
                        DECONV_MEM_WORDS(DECONV_BLOCK)) != 0) {
            release_analysis();
            return -1;
        }
        for (int i = 0; i < sweep_samples; i++)
            cap.analysis->sweep_samples[i] = sweep_next(&cap.sweep);  /* main loop: sinf/double stay out of the ISR */
    } else {
        /* the EQ modes: the simultaneous take's two analysers and their cross-spectrum (the Stomp/Amp clone). The
           interrupt copies the source slot and the FX return into the rings, capture_poll pushes them as a pair.
           The Guitar mode reuses the pair as the current take's two halves, one after the other (no cross-spectrum:
           two performances have no common phase), and guit_mid keeps the target take between them. */
        struct capture_analysis *a = cap.analysis;
        memset(a->eq_cross_re, 0, sizeof a->eq_cross_re);
        memset(a->eq_cross_im, 0, sizeof a->eq_cross_im);
        memset(a->guit_mid, 0, sizeof a->guit_mid);
        a->eq_coherence = a->eq_xcoherence = 0.0f;
        a->eq_level_db = a->eq_boost_db = a->eq_cut_db = 0.0f;
        if (psd_init(&a->psd_target, a->psd_target_mem, RFFT_MEM_WORDS(PSD_N)) != 0 ||
            psd_init(&a->psd_source, a->psd_source_mem, RFFT_MEM_WORDS(PSD_N)) != 0) {
            release_analysis();
            return -1;
        }
    }
    set_phase(CAP_RUN);
    return 0;
}

void capture_stop(void)
{
    if (cap.phase != CAP_RUN)
        return;
    cap.info.progress = 100;
    set_phase(CAP_ANALYZE);
}

void capture_cancel(void)
{
    cap.phase = CAP_IDLE;                       /* stop the interrupt before touching its ring/session state */
    barrier();
    memset(&cap.info, 0, sizeof cap.info);
    cap.info.peak = -1;
    cap.info.level_db = -120.0f;
    cap.source_slot = -1;
    release_analysis();
    cap.tail = cap.head;
    cap.src_tail = cap.src_head;
    cap.received = 0;
    cap.in_samples = 0;
    cap.guit_pos = 0;
    cap.guit_take = 0;
}

/* The Guitar mode's second take, from the pause the first one's acceptance leaves: the analysers were reset there
   (reset_guit_take) and nothing was measured since, so starting the take is all this does. The return is -1 in every
   other state, so the wizard's button cannot skip or repeat a take. */
int capture_next(void)
{
    if (cap.phase != CAP_WAIT || cap.info.mode != CAP_GUIT || cap.guit_take != 1 || !cap.analysis)
        return -1;
    set_phase(CAP_RUN);
    return 0;
}

/* The EQ modes' rings into the pair of analysers and the cross-spectrum, one common chunk at a time. Both rings are
   written in the same audio block (the source slot inside the chain, the return by the engine), so their cursors
   advance together; the return stream is the previous block's send through the pedal plus the FX loop's round trip,
   a constant lag. The lag is a phase on every window's cross term, so the magnitude coherence tolerates it only while
   it is small against the 2048-sample window: with this pairing 0.976 at the documented 124 samples, 0.665 at ~500,
   under the gate from ~1024 (the Hann taper does not move with the content; dsp/psd.h's psd_push_cross). A longer lag
   is not aligned: the coherence gate fails the take and the wizard asks for another. Whichever ring is shorter sets the
   step; the other keeps its samples for the next poll. The FFTs stay here, in the main loop, as dsp/psd.h requires. */
static void eq_drain(void)
{
    struct capture_analysis *a = cap.analysis;
    for (;;) {
        uint32_t n = cap.head - cap.tail, src = cap.src_head - cap.src_tail;
        if (n > src)
            n = src;
        if (!n)
            break;
        uint32_t at = cap.tail & (RETURN_RING - 1), sat = cap.src_tail & (RETURN_RING - 1);
        if (n > RETURN_RING - at)
            n = RETURN_RING - at;
        if (n > RETURN_RING - sat)
            n = RETURN_RING - sat;
        psd_push_cross(&a->psd_target, &a->psd_source, return_ring + at, source_ring + sat, (int)n, a->eq_cross_re,
                       a->eq_cross_im);
        cap.tail += n;
        cap.src_tail += n;
    }
}

/* The Guitar mode's ring into the current take's two halves: the take's first CAP_TAKE_SECONDS / 2 seconds feed the
   first analyser (psd_target) and everything after them the second (psd_source), so the gate compares the phrase's
   beginning with its end. The take's own length is the nominal ten seconds the guide asks for; the interrupt stops
   the take there (or the player does, earlier), and the drain normally runs ahead of it. A block that straddles the
   five-second boundary is split: the halving is sample-exact, not block-exact. */
static void guit_drain(void)
{
    struct capture_analysis *a = cap.analysis;
    const uint32_t half = (uint32_t)(CAP_TAKE_SECONDS * 0.5f * (float)AUDIO_RATE);
    for (;;) {
        uint32_t n = cap.src_head - cap.src_tail;
        if (!n)
            break;
        uint32_t at = cap.src_tail & (RETURN_RING - 1);
        if (n > RETURN_RING - at)
            n = RETURN_RING - at;
        int first = cap.guit_pos < half;
        uint32_t m = (first && n > half - cap.guit_pos) ? half - cap.guit_pos : n;
        psd_push(first ? &a->psd_target : &a->psd_source, source_ring + at, (int)m);
        cap.src_tail += m;
        cap.guit_pos += m;
    }
}

/* Whether a PSD has a performance in it over 30 Hz-8 kHz: some power, and at least EQ_SILENT_POWER per bin on
   average there (white noise about 99 dB below full scale). Without it the curve would fabricate a clone out of
   digital silence. */
static int band_has_signal(const float *p)
{
    float sband = 0.0f;
    int band = 0;
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * (float)AUDIO_RATE / (float)PSD_N;
        if (hz >= EQMATCH_LO_HZ && hz <= EQ_SILENT_HI) {
            sband += p[k];
            band++;
        }
    }
    return band >= 1 && sband > 0.0f && sband >= (float)band * EQ_SILENT_POWER;
}

/* The calibration's power response |C(f)|^2 on the PSD's own bins, divided out of the target's PSD. cal_ir is 1024
   taps at AUDIO_RATE and PSD_N is twice that, so the zero-padded 2048-point FFT evaluates the calibration's exact
   DTFT at the PSD's bin centres (21.5 Hz apart): the two grids coincide and no interpolation is needed (a different
   calibration length would, in log-magnitude across the bins; F1's record is fixed at 1024 taps). The target's power
   is |C|^2 |H|^2 |S|^2, so the division is by |C|^2 - the amplitude response's square, which is what dividing the
   measured response by |C| means in the power domain. A null stops at -60 dB below the calibration's peak amplitude,
   as the CAB correction's does, so nothing is boosted out of nothing. The finished target analyser's window and
   spectrum buffers carry the calibration's FFT: psd_power has already run and this take pushes no more windows. */
static void eq_calibrate(struct capture_analysis *a)
{
    memset(a->psd_target.x, 0, sizeof a->psd_target.x);
    memcpy(a->psd_target.x, cal_ir, sizeof cal_ir);
    rfft_forward(&a->psd_target.fft, a->psd_target.x, a->psd_target.re);
    const float *c = a->psd_target.re;
    float cmax = 0.0f;
    for (int k = 0; k < PSD_BINS; k++) {
        float m = c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1];
        if (m > cmax)
            cmax = m;
    }
    if (!(cmax > 0.0f))
        return;                                 /* a silent calibration corrects nothing */
    const float floor = cmax * 1e-6f;           /* (-60 dB amplitude)^2: the division's stop */
    for (int k = 0; k < PSD_BINS; k++) {
        float m = c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1];
        a->eq_target[k] /= m > floor ? m : floor;
    }
}

/* The Guitar mode's per-take analysis: the take's two halves' power into eq_target (first five seconds) and
   eq_source (the rest), the stability gate and the take's PSD - the halves' window-count-weighted mean, which is the
   take's Welch mean over all its windows - into `dst`. Three refusals, in the order the player can act on them:
   an input that reached full scale at any point of the take (capture_info.clipped: the input stage's distortion is
   in every bin of both halves, so the ratio would encode it), a take with no complete window in a half (too short:
   the phrase did not reach the five-second boundary or nothing followed it), and the gate itself, dsp/eqmatch.h's
   eqmatch_stability: the worst 1/3-octave difference over 100 Hz-8 kHz must stay at or under
   EQMATCH_STABILITY_MAX (3 dB), or the performance changed mid-take. A take with no signal at all (digital silence)
   is refused last, as silent (capture_info.silent): two silent halves are as "steady" as anything, so it cannot be
   left to the stability. cap.info.stability keeps the session's worst take, for the wizard to say why. 0, or -1. */
static int guit_gate(float *dst)
{
    struct capture_analysis *a = cap.analysis;
    if (!a || !dst)
        return -1;
    if (cap.info.in_peak >= 1.0f) {             /* the measured signal is the input: its clip is the take's */
        cap.info.clipped = 1;
        return -1;
    }
    const int w1 = psd_windows(&a->psd_target), w2 = psd_windows(&a->psd_source);
    psd_power(&a->psd_target, a->eq_target);
    psd_power(&a->psd_source, a->eq_source);
    float st = eqmatch_stability(a->eq_target, a->eq_source, PSD_BINS, (float)AUDIO_RATE);
    if (st > cap.info.stability)
        cap.info.stability = st;
    if (w1 < 1 || w2 < 1)
        return -1;                              /* a half with no complete window: no comparison to make */
    if (!(st <= EQMATCH_STABILITY_MAX))
        return -1;                              /* the take drifted: "play it again" */
    const float k1 = (float)w1, k2 = (float)w2, k = 1.0f / (k1 + k2);
    for (int i = 0; i < PSD_BINS; i++)
        dst[i] = (k1 * a->eq_target[i] + k2 * a->eq_source[i]) * k;
    if (!band_has_signal(dst)) {
        cap.info.silent = 1;                    /* nothing was played into this take: not "unsteady", "silent" */
        return -1;
    }
    return 0;
}

/* The EQ modes' analysis: the pair's two PSDs and cross-spectrum (Stomp/Amp), or the two takes the gates already
   combined (Guitar), then the gates, the calibrated correction (30 Hz-18 kHz, +-24 dB) and its 512-tap minimum-phase
   FIR, quantised as the TCAP record keeps it. 0, or -1 when the take cannot make a clone (no complete window, a
   silent source, two unrelated performances, a failed synthesis): the wizard asks again. The shape proxy is recorded
   as a diagnostic; the Stomp/Amp take's gate is the real coherence, which a common gain, a different EQ and the FX
   loop's constant delay all leave at 1 (dsp/eqmatch.h's eqmatch_xcoherence). The Guitar mode's two takes were gated
   one at a time as they ended (guit_gate), so this only builds their curve. */
static int eq_finish(void)
{
    struct capture_analysis *a = cap.analysis;
    if (!a)
        return -1;
    const float *t, *s;
    if (cap.info.mode == CAP_GUIT) {
        t = a->guit_mid;                        /* the target take, kept while the second reused the pair */
        s = a->eq_target;                       /* the source take, combined in place by guit_gate */
    } else {
        const int windows = psd_windows(&a->psd_target);
        if (windows < 1 || psd_windows(&a->psd_source) != windows)
            return -1;                          /* the pair is pushed together: equal counts or nothing at all */
        psd_power(&a->psd_target, a->eq_target);
        psd_power(&a->psd_source, a->eq_source);
        if (!band_has_signal(a->eq_source))
            return -1;                          /* the source slot is silent: no clone out of nothing */
        a->eq_coherence = eqmatch_coherence(a->eq_target, a->eq_source, PSD_BINS, (float)AUDIO_RATE);
        a->eq_xcoherence = eqmatch_xcoherence(a->eq_cross_re, a->eq_cross_im, windows, a->eq_target, a->eq_source,
                                              PSD_BINS, (float)AUDIO_RATE);
        if (!(a->eq_xcoherence >= EQMATCH_COHERENCE_MIN))
            return -1;                          /* not the same performance: "play again" */
        if (cal_on && cal_valid)
            eq_calibrate(a);                    /* the converters and the cable out of the target's power */
        t = a->eq_target;
        s = a->eq_source;
    }
    if (eqmatch_curve(t, s, PSD_BINS, (float)AUDIO_RATE, a->eq_mag) != 0)
        return -1;
    float boost = 0.0f, cut = 0.0f, tsum = 0.0f, ssum = 0.0f;
    for (int k = 0; k < PSD_BINS; k++) {
        float hz = (float)k * (float)AUDIO_RATE / (float)PSD_N;
        if (a->eq_mag[k] > boost)
            boost = a->eq_mag[k];
        if (a->eq_mag[k] < cut)
            cut = a->eq_mag[k];
        if (hz >= EQ_LEVEL_LO && hz <= EQ_LEVEL_HI) {
            tsum += t[k];
            ssum += s[k];
        }
    }
    a->eq_boost_db = boost;
    a->eq_cut_db = cut;
    for (int i = 0; i < CAP_CURVE_POINTS; i++) {        /* the page's log-spaced view of the same curve */
        float hz = EQMATCH_LO_HZ * expf((float)i / (float)(CAP_CURVE_POINTS - 1) *
                                         logf(EQMATCH_HI_HZ / EQMATCH_LO_HZ));
        int k = (int)(hz * (float)PSD_N / (float)AUDIO_RATE + 0.5f);
        a->eq_curve_db[i] = a->eq_mag[k < PSD_BINS ? k : PSD_BINS - 1];
    }
    a->eq_level_db = tsum > 0.0f && ssum > 0.0f ? POW_DB_PER_LOG * logf(tsum / ssum) : 0.0f;
    for (int k = 0; k < PSD_BINS; k++)
        a->eq_mag[k] = expf(a->eq_mag[k] * (LN10_F / 20.0f));    /* dB -> the linear magnitude minphase_fir wants */
    if (minphase_fir(a->eq_mag, PSD_BINS, a->eq_fir, MINPHASE_TAPS, a->minphase_mem,
                     MINPHASE_MEM_WORDS(PSD_BINS)) != 0)
        return -1;
    for (int i = 0; i < MINPHASE_TAPS; i++) {
        long q = lrint_f(a->eq_fir[i] * TAP_SCALE);
        if (q > 32767)
            q = 32767;
        else if (q < -32768)
            q = -32768;
        a->eq_taps[i] = (int16_t)q;
    }
    return 0;
}

/* Begin a Guitar take: the analysers forget the previous one, the counters return to zero and the input ring drops
   whatever arrived between the takes (the player swapping the instrument). The target's PSD stays in guit_mid: only
   the pair of analysers is reused. The take's own diagnostics start at zero, so a clipped or silent target cannot
   mark the second take. */
static void reset_guit_take(int take)
{
    struct capture_analysis *a = cap.analysis;
    if (a) {
        psd_reset(&a->psd_target);
        psd_reset(&a->psd_source);
    }
    cap.guit_take = (uint8_t)take;
    cap.info.take = (uint8_t)take;
    cap.guit_pos = 0;
    cap.in_samples = 0;
    cap.src_tail = cap.src_head;
    cap.info.in_peak = 0.0f;
    cap.info.clipped = 0;
    cap.info.silent = 0;
    cap.info.progress = 0;
}

/* The analysis, main loop only (the hooks below - capture_audio_input, capture_audio_slot, capture_audio_return,
   capture_sweep and capture_owns_output - are the audio interrupt's and stay in the ITCM): in SDRAM like the screens,
   because the ITCM is kept for the audio path and the full firmware needs the room the Guitar mode takes. */
SDRAM_FUNC void capture_poll(void)
{
    if (cap.info.mode == CAP_CAB && cap.analysis &&
        (cap.phase == CAP_RUN || cap.phase == CAP_ANALYZE)) {
        for (;;) {
            uint32_t head = cap.head;
            uint32_t at = cap.tail & (RETURN_RING - 1);
            uint32_t n = head - cap.tail;
            if (!n)
                break;
            if (n > RETURN_RING - at)
                n = RETURN_RING - at;
            deconv_push(&cap.analysis->deconv, return_ring + at, (int)n);
            cap.tail += n;
        }
    }
    if (cap.analysis && (cap.phase == CAP_RUN || cap.phase == CAP_ANALYZE)) {
        if (cap.info.mode == CAP_GUIT)
            guit_drain();
        else if (cap.info.mode != CAP_CAB)
            eq_drain();
    }
    if (cap.phase != CAP_ANALYZE)
        return;
    if (cap.info.mode == CAP_GUIT && cap.guit_take == 0) {
        /* the target take ended: gate it, then wait for the player's own instrument */
        if (guit_gate(cap.analysis ? cap.analysis->guit_mid : 0) != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        reset_guit_take(1);
        set_phase(CAP_WAIT);
        return;
    }
    if (cap.info.mode != CAP_CAB) {
        int ok;
        if (cap.info.mode == CAP_GUIT) {         /* the second take: its gate, then the two takes' curve */
            ok = cap.analysis ? guit_gate(cap.analysis->eq_target) : -1;
            if (ok == 0)
                ok = eq_finish();
        } else {
            ok = eq_finish();
        }
        if (cap.analysis) {                     /* the diagnostics survive a refused take: the wizard says why */
            cap.info.coherence = cap.analysis->eq_coherence;
            cap.info.xcoherence = cap.analysis->eq_xcoherence;
        }
        if (ok != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        cap.info.level_db = cap.analysis->eq_level_db;
        cap.info.coherence = cap.analysis->eq_coherence;
        cap.info.max_boost_db = cap.analysis->eq_boost_db;
        cap.info.max_cut_db = cap.analysis->eq_cut_db;
        cap.info.progress = 100;
        set_phase(CAP_READY);
        return;
    }
    struct deconv *d = &cap.analysis->deconv;
    int peak = -1;
    if (cap.cal_take) {                         /* the loopback: the calibration itself, never corrected */
        if (deconv_result(d, cal_ir, CAP_CAL_TAPS, &peak) != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        cal_valid = 1;
        cal_peak = peak;
    } else {
        if (deconv_result(d, d->blk, DECONV_BLOCK, &peak) != 0) {
            set_phase(CAP_FAIL);
            return;
        }
        if (cal_on && cal_valid)
            calibrate(d);                       /* the magnitude divided by the calibration's */
    }
    cap.info.peak = peak;
    float a = absf_(d->blk[peak]);
    cap.info.level_db = a > 1e-6f ? DB_PER_LOG * logf(a) : -120.0f;
    cap.info.progress = 100;
    set_phase(CAP_READY);
}

void capture_get(struct capture_info *out)
{
    if (!out)
        return;
    *out = cap.info;
    out->phase = cap.phase;
}

int capture_result_fir(float *taps, int n, float *level_db)
{
    if (!taps || n < 1 || n > MINPHASE_TAPS || cap.phase != CAP_READY || cap.info.mode == CAP_CAB || !cap.analysis)
        return -1;                              /* only a finished EQ take has one; a CAB result is an IR */
    for (int i = 0; i < n; i++)
        taps[i] = (float)cap.analysis->eq_taps[i] * (1.0f / TAP_SCALE);
    if (level_db)
        *level_db = cap.analysis->eq_level_db;
    return 0;
}

int capture_result_curve(float *db, int n)
{
    if (!db || n < 1 || n > CAP_CURVE_POINTS || cap.phase != CAP_READY || cap.info.mode == CAP_CAB || !cap.analysis)
        return -1;
    for (int i = 0; i < n; i++)                         /* n == CAP_CURVE_POINTS in practice: the page's points */
        db[i] = cap.analysis->eq_curve_db[i * (CAP_CURVE_POINTS - 1) / (n > 1 ? n - 1 : 1)];
    return 0;
}

int capture_result_ir(float *ir, int n, int *peak)
{
    if (!ir || n < 1 || n > DECONV_BLOCK || cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis)
        return -1;
    memcpy(ir, cap.analysis->deconv.blk, sizeof(float) * (unsigned)n);
    if (peak)
        *peak = cap.info.peak;
    return 0;
}

/* ---------------------------------------------------------------- audio interrupt */

/* The mono copy of a block (interleaved stereo) into an EQ ring: 0 when the main loop has not caught up, so the take
   fails rather than overwriting a sample nothing has analysed. */
static int ring_push(float *ring, volatile uint32_t *head, uint32_t tail, const float *x, int frames)
{
    if (*head - tail + (uint32_t)frames > RETURN_RING)
        return 0;
    uint32_t h = *head;
    for (int f = 0; f < frames; f++)
        ring[h++ & (RETURN_RING - 1)] = 0.5f * (x[2 * f] + x[2 * f + 1]);
    *head = h;
    return 1;
}

void capture_audio_input(const float *guitar, int frames)
{
    if (cap.phase != CAP_RUN)
        return;
    meter(guitar, frames, &cap.info.in_peak);
    if (cap.info.mode != CAP_GUIT)
        return;                                 /* the Stomp/Amp take listens to the source slot, not the input */
    if (!ring_push(source_ring, &cap.src_head, cap.src_tail, guitar, frames)) {
        set_phase(CAP_FAIL);                    /* the main loop is not keeping up: no take rather than a hole */
        return;
    }
    cap.in_samples += (uint32_t)frames;
    const uint32_t window = (uint32_t)(CAP_TAKE_SECONDS * (float)AUDIO_RATE);
    uint32_t progress = cap.in_samples * 100u / window;
    cap.info.progress = (uint8_t)(progress > 100u ? 100u : progress);
    if (cap.in_samples >= window)
        set_phase(CAP_ANALYZE);                 /* the guide's ten seconds: the take ends by itself */
}

void capture_audio_slot(int slot, const float *io, int frames)
{
    if (cap.phase != CAP_RUN || slot != cap.source_slot)
        return;
    meter(io, frames, &cap.info.in_peak);
    if (cap.info.mode != CAP_STOMP && cap.info.mode != CAP_AMP)
        return;                                 /* the source model: the Stomp/Amp clone's other side */
    if (!ring_push(source_ring, &cap.src_head, cap.src_tail, io, frames))
        set_phase(CAP_FAIL);
}

void capture_audio_return(const float *ret, int frames)
{
    if (cap.phase != CAP_RUN || cap.info.mode == CAP_GUIT)
        return;                                 /* the Guitar take has no FX loop: its return is somebody else's */
    if (cap.info.mode == CAP_CAB && !cap.send_started)
        return;                                 /* this return predates the first sweep block later in engine_audio */
    float peak = cap.info.ret_peak;
    for (int i = 0; i < 2 * frames; i++) {
        float a = absf_(ret[i]);
        if (a > peak)
            peak = a;
    }
    cap.info.ret_peak = peak;
    if (peak >= 1.0f) {
        cap.info.clipped = 1;
        set_phase(CAP_FAIL);
        return;
    }
    if (!ring_push(return_ring, &cap.head, cap.tail, ret, frames)) {
        set_phase(CAP_FAIL);                    /* never overwrite a sample the main loop has not analysed */
        return;
    }
    cap.received += (uint32_t)frames;
    if (cap.info.mode == CAP_CAB) {
        uint32_t progress = cap.received * 100u / cap.take_samples;
        cap.info.progress = (uint8_t)(progress > 100u ? 100u : progress);
        if (cap.received >= cap.take_samples)
            set_phase(CAP_ANALYZE);             /* the whole sweep and 0.6 s of its response are in the ring */
    } else {
        /* the player decides when to stop; the bar shows how much of the nominal window is in */
        uint32_t progress = (uint32_t)(cap.received * 100u / (uint32_t)(CAP_TAKE_SECONDS * AUDIO_RATE));
        cap.info.progress = (uint8_t)(progress > 100u ? 100u : progress);
    }
}

int capture_sweep(float *out, int frames)
{
    if (cap.phase != CAP_RUN || cap.info.mode != CAP_CAB)
        return 0;
    uint32_t pos = cap.send_pos;
    for (int f = 0; f < frames; f++, pos++) {
        float v = pos < (uint32_t)cap.sweep.len ? cap.analysis->sweep_samples[pos] : 0.0f;
        out[2 * f] = out[2 * f + 1] = v;        /* only a copy during the sweep, then zeros through the post-roll */
    }
    cap.send_pos = pos;
    cap.send_started = 1;                       /* the return read at the next block's start belongs to this send */
    return 1;
}

int capture_owns_output(void)
{
    return cap.phase == CAP_RUN || cap.phase == CAP_ANALYZE;
}

/* ---------------------------------------------------------------- the IR slot and the loopback calibration */

/* The 24-bit two's complement value of a tap (clamped to the format). */
static int32_t q24(float v)
{
    long q = lrint_f(v * CAP_IR_SCALE);
    if (q > 0x7fffff)
        q = 0x7fffff;
    else if (q < -0x800000)
        q = -0x800000;
    return (int32_t)q;
}

static float peak_of(const float *x, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; i++) {
        float a = absf_(x[i]);
        if (a > p)
            p = a;
    }
    return p;
}

/* H(f) -> H(f) / |C(f)| on the deconvolution's own grid, keeping H's phase: the converters and the cable of the
   calibration are divided out of the capture's magnitude. The deconvolver's accumulations are consumed by
   deconv_result, so its slabs hold the raw response (blk) and three free spectra (corr, kern, spec). */
static void calibrate(struct deconv *d)
{
    float *pad = d->corr, *c = d->kern, *h = d->spec, *out = d->blk;
    memset(pad, 0, sizeof(float) * DECONV_BLOCK);
    memcpy(pad, cal_ir, sizeof cal_ir);
    rfft_forward(&d->fft, pad, c);              /* the calibration, zero-padded to the window */
    rfft_forward(&d->fft, out, h);              /* the raw response */
    float cmax = 0.0f;
    for (int k = 0; k < DECONV_BINS; k++) {
        float m = sqrt_f(c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1]);
        if (m > cmax)
            cmax = m;
    }
    if (!(cmax > 0.0f))
        return;                                 /* a silent calibration corrects nothing */
    const float floor = cmax * 1e-3f;           /* no boost past -60 dB where the calibration has a null */
    for (int k = 0; k < DECONV_BINS; k++) {
        float m = sqrt_f(c[2 * k] * c[2 * k] + c[2 * k + 1] * c[2 * k + 1]);
        float g = 1.0f / (m > floor ? m : floor);
        h[2 * k] *= g;
        h[2 * k + 1] *= g;
    }
    rfft_inverse(&d->fft, h, out);
}

/* The bank's payload back into cal_ir: 0, or -1 when its magic, version, tap count or sample rate is not ours.
   cal_valid is set only once the whole payload has been read: a caller's success means a calibration to use. */
static int cal_decode(const uint8_t *p, uint32_t len)
{
    struct capture_cal h;
    if (!p || len < CAP_CAL_BYTES)
        return -1;
    memcpy(&h, p, sizeof h);
    if (memcmp(h.magic, CAP_CAL_MAGIC, 4) != 0 || h.version != CAP_CAL_VERSION || h.taps_log2 != 10 ||
        h.sample_rate != AUDIO_RATE || !(h.scale > 0.0f))
        return -1;
    const float k = (1.0f / CAP_IR_SCALE) * h.scale;
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        const uint8_t *q = p + CAP_CAL_HEADER + 3 * i;
        uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
        cal_ir[i] = (float)((int32_t)(u << 8) >> 8) * k;
    }
    cal_peak = h.peak;
    cal_valid = 1;                              /* loaded from the bank: as usable as a captured one */
    return 0;
}

/* The saved window of the ready take: `n` taps from CAP_IR_PRE before the direct sound, zero-padded past the
   deconvolution's block, and the gain that puts its peak at CAP_IR_PEAK. -1 when the take is not a ready CAB
   capture with a cabinet in it (a silent result is no IR). */
static int ir_window(int n, int *start, float *scale)
{
    if (cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis || n < 1 || n > DECONV_BLOCK)
        return -1;
    const float *ir = cap.analysis->deconv.blk;
    *start = cap.info.peak > CAP_IR_PRE ? cap.info.peak - CAP_IR_PRE : 0;
    float peak = 0.0f;
    for (int i = 0; i < n; i++) {
        int k = *start + i;
        float a = k < DECONV_BLOCK ? absf_(ir[k]) : 0.0f;   /* past the block: the window is zero padded */
        if (a > peak)
            peak = a;
    }
    if (peak < 1e-6f)
        return -1;
    *scale = CAP_IR_PEAK / peak;
    return 0;
}

int capture_ir_to_slot(int slot, const char *name)
{
    int start;
    float scale;
    if (slot < 0 || slot >= IR_USER_COUNT || !name || ir_window(CAP_IR_TAPS, &start, &scale) != 0)
        return -1;
    const float *ir = cap.analysis->deconv.blk;
    for (int i = 0; i < CAP_IR_TAPS; i++) {
        int k = start + i;
        put32le((uint8_t *)ir_q + 4 * i, (uint32_t)q24(k < DECONV_BLOCK ? ir[k] * scale : 0.0f));
    }
    int flash = engine_flash_begin();           /* the audio plays on unless the chain reads the flash */
    int err = irfs_write(IRFS_USER, slot, name, (const uint8_t *)ir_q, sizeof ir_q);
    engine_flash_end(flash);
    return err == 0 ? 0 : -1;
}

int capture_ir2k_to_clone(int slot, const char *name)
{
    int start;
    float scale;
    if (slot < 0 || slot >= IR_CLONE_SLOTS || !name || ir_window(CAP_IR2K_TAPS, &start, &scale) != 0)
        return -1;
    const float *ir = cap.analysis->deconv.blk;
    struct ir2k_header *h = (struct ir2k_header *)(void *)ir2k_rec;
    memset(ir2k_rec, 0, sizeof ir2k_rec);       /* the header's reserved zeros included */
    memcpy(h->magic, IR2K_MAGIC, 4);
    h->version = IR2K_VERSION;
    h->taps = IR2K_TAPS;
    h->sample_rate = AUDIO_RATE;
    for (unsigned i = 0; i < sizeof h->name && name[i]; i++)
        h->name[i] = name[i];
    h->peak = cap.info.peak;
    uint8_t *taps = ir2k_rec + IR2K_HEADER;
    for (int i = 0; i < CAP_IR2K_TAPS; i++) {
        int k = start + i;
        int32_t q = q24(k < DECONV_BLOCK ? ir[k] * scale : 0.0f);
        taps[3 * i] = (uint8_t)q;
        taps[3 * i + 1] = (uint8_t)((uint32_t)q >> 8);
        taps[3 * i + 2] = (uint8_t)((uint32_t)q >> 16);
    }
    h->crc32 = ir2k_crc(h);
    int flash = engine_flash_begin();
    int err = irfs_write(IRFS_CLONE, slot, name, ir2k_rec, IR2K_BYTES);
    engine_flash_end(flash);
    return err == 0 ? 0 : -1;
}

int capture_calibrate(void)
{
    if (capture_begin(CAP_CAB, -1) != 0)
        return -1;
    cap.cal_take = 1;
    return 0;
}

int capture_cal_save(void)
{
    if (cap.phase != CAP_READY || cap.info.mode != CAP_CAB || !cap.analysis || !cap.cal_take || !cal_valid)
        return -1;                              /* only the calibration take that just finished */
    float peak = peak_of(cal_ir, CAP_CAL_TAPS);
    if (peak < 1e-6f)
        return -1;
    float norm = CAP_IR_PEAK / peak;            /* the normalising gain; the header keeps its inverse */
    struct capture_cal h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, CAP_CAL_MAGIC, 4);
    h.version = CAP_CAL_VERSION;
    h.taps_log2 = 10;
    h.sample_rate = AUDIO_RATE;
    h.peak = cal_peak;
    h.scale = 1.0f / norm;
    memcpy(cal_rec, &h, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        int32_t q = q24(cal_ir[i] * norm);
        uint8_t *p = cal_rec + CAP_CAL_HEADER + 3 * i;
        p[0] = (uint8_t)q;
        p[1] = (uint8_t)((uint32_t)q >> 8);
        p[2] = (uint8_t)((uint32_t)q >> 16);
    }
    int flash = engine_flash_begin();
    int err = tcap_cal_put(cal_rec, CAP_CAL_BYTES);
    engine_flash_end(flash);
    return err == 0 ? 0 : -1;
}

int capture_apply_calibration(int on)
{
    if (!on) {
        cal_on = 0;
        return 0;
    }
    if (!cal_valid) {
        uint32_t len = 0;
        const uint8_t *p = tcap_cal_get(&len);
        if (cal_decode(p, len) != 0)
            return -1;                          /* without one, the wizard proceeds uncorrected */
    }
    cal_on = 1;
    return 0;
}
