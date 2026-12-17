/* Tone-capture sessions. The audio hooks run in the converter interrupt; capture_poll does the analysis in the main
   loop. Audio blocks are interleaved stereo, as in the audio engine. */
#pragma once

#include <stdint.h>

enum capture_mode { CAP_GUIT, CAP_STOMP, CAP_AMP, CAP_CAB };
/* CAP_WAIT is the Guitar mode's pause between the two takes: the target take is measured and has passed its gate, and
   the player's own instrument has not started yet (capture_next). Every other mode goes from CAP_RUN through
   CAP_ANALYZE to CAP_READY or CAP_FAIL directly. */
enum capture_phase { CAP_IDLE, CAP_RUN, CAP_ANALYZE, CAP_READY, CAP_FAIL, CAP_WAIT };

struct capture_info {
    uint8_t phase;                  /* enum capture_phase */
    uint8_t mode;                   /* enum capture_mode */
    uint8_t progress;               /* 0..100, the sweep and its post-roll included */
    uint8_t clipped;                /* the measured signal reached full scale: the take was refused (the return for
                                       the cabinet and the Stomp/Amp modes, the guitar input for the Guitar mode) */
    uint8_t take;                   /* the Guitar mode's take: 0 = the target (first), 1 = the player's own (second) */
    uint8_t silent;                 /* the Guitar mode: the take (or the second half of it) had no signal at the input */
    float in_peak, ret_peak;        /* linear peaks since the take began */
    int peak;                       /* the direct sound's lag in the finished IR */
    float level_db;                 /* the CAB IR's peak level, dBFS; the EQ modes' trim (10 log10 of the power ratio) */
    float coherence;                /* the EQ modes' magnitude-shape proxy, 0..1 (a diagnostic) */
    float xcoherence;               /* the EQ modes' real coherence, 0..1: the Stomp/Amp take's gate */
    float stability;                /* the Guitar mode's worst take: the halves' worst 1/3-octave difference, dB */
    float max_boost_db, max_cut_db; /* the EQ modes' correction's extremes, dB (the TCAP header's diagnostics) */
};

int capture_begin(enum capture_mode mode, int source_slot);
void capture_stop(void);
void capture_cancel(void);
void capture_poll(void);
void capture_get(struct capture_info *out);

/* The Guitar mode's second take: after the target take has been accepted (CAP_WAIT) this starts the player's own
   instrument's take and returns to CAP_RUN. 0, or -1 when there is no such pause (another mode, another phase, no
   target measured). Nothing is measured during CAP_WAIT, so the player may swap the instrument or the cable first. */
int capture_next(void);

/* A finished capture. The EQ-match FIR belongs to the guitar/stomp/amp modes: `capture_result_fir` returns its first
   `n` (<= 512) taps as the TCAP record keeps them, the int16 values at the 2^-15 scale (a 0.99 peak is 32440) as
   floats, so `(int16_t)lrintf(tap * 32768)` round-trips; `level_db` is the measured level trim, 10 log10 of the
   target's power over the source's (30 Hz-18 kHz), the design's default for the LEVEL knob. The correction's shape
   is in the taps only: minphase_fir normalises their peak. The CAB result is its impulse response, up to
   DECONV_BLOCK samples. Both return 0 on success and -1 when that result is unavailable (not the mode's, not
   finished, a failed take).

   The Guitar mode (engine/capture.c): two sequential takes at the pedal's input, the target instrument first and the
   player's own second, the same phrase both times (the wizard's ten-second guide asks for one mixed phrase, so both
   halves of a take sound alike). A session starts on the target take (CAP_RUN, capture_info.take 0); each take ends by
   itself at the nominal ten seconds (or on capture_stop) and is analysed in two halves - the take's first five
   seconds and the rest - through dsp/eqmatch.h's eqmatch_stability, whose worst 1/3-octave difference over
   100 Hz-8 kHz must stay at or under EQMATCH_STABILITY_MAX (3 dB): a take that drifts (a level or tone change
   mid-phrase, a half with no sound) is CAP_FAIL and has no FIR. A take whose input clipped (peak >= 1 since the take
   began: capture_info.clipped) is refused too, because the input stage's distortion would sit in both spectra, and a
   take with no signal at all is refused as silent (capture_info.silent). An accepted target take waits in CAP_WAIT
   for capture_next, which starts the source take; an accepted source take runs the same gate and then the
   magnitude-only match eqmatch_curve(target, source) (there is no target/source coherence in this mode: two
   performances by definition). The loopback calibration is not applied: both takes are measured through the same
   input, so the calibration's converters and cable cancel out of the ratio and dividing them out would shape the
   clone with a path neither instrument went through.

   The Stomp/Amp take (engine/capture.c, dsp/psd.h): the interrupt copies the source slot's output and the FX return
   as a pair; the main loop accumulates their two PSDs and the cross-spectrum T conj(S), and a finished take must
   pass the real magnitude coherence's gate (dsp/eqmatch.h's eqmatch_xcoherence, EQMATCH_COHERENCE_MIN over
   100 Hz-8 kHz) and have a source that is not silent (30 Hz-8 kHz). A take that fails either is CAP_FAIL and has no
   FIR: "play again". `capture_info.coherence` keeps the shape proxy as a diagnostic; `capture_info.xcoherence` is
   the gate's value. */
int capture_result_fir(float *taps, int n, float *level_db);
int capture_result_ir(float *ir, int n, int *peak);

/* The EQ modes' correction curve, |H(f)| in dB: `n` (<= CAP_CURVE_POINTS) values log-spaced from 30 Hz to 18 kHz,
   the curve dsp/eqmatch.h's eqmatch_curve measured and minphase turned into the taps — what the Result page draws
   (a band of +-24 dB). It carries the shape only: the level trim is `level_db`, separate. 0, or -1 when there is no
   finished EQ take (the Guitar mode included). */
#define CAP_CURVE_POINTS 113                /* the Result page's columns */
int capture_result_curve(float *db, int n);

/* A take's nominal length, in seconds: the Guitar mode's two takes end by themselves after this (the wizard's guide
   asks for a ten-second phrase, and the take's stability gate compares its first half with the rest), and it is the
   Stomp/Amp progress clock's full bar. The player's Stop ends a take earlier, which the gate may then refuse. */
#define CAP_TAKE_SECONDS 10.0f

/* --- the CAB result in a user IR slot (F1) --- */

#define CAP_IR_TAPS     1024                /* the user IR's samples (ir_fs.h IRFS_USER_DATA is 4 bytes each) */
#define CAP_IR_PEAK     0.95f               /* the stored IR's peak, the original's headroom */
#define CAP_IR_SCALE    8388608.0f          /* 24-bit values, 2^23 */
#define CAP_IR_PRE      8                   /* the saved window starts this many taps before the direct sound */

/* Store the ready CAB result in user IR slot (0..IR_USER_COUNT-1): the 1024 taps from max(peak - CAP_IR_PRE, 0),
   zero-padded past the deconvolution's block, normalised to a 0.95 peak and quantised to 24 bits (scale 2^-23).
   The transport lag is therefore not in the slot (its direct sound is at tap CAP_IR_PRE, or earlier when the peak
   was closer than CAP_IR_PRE). The flash is written with the audio suspended (engine_flash_begin); the caller then
   refreshes the catalog, as the editor's store does (rig_rebuild). 0, or -1 outside CAP_READY / CAP_CAB, for a bad
   slot or name, a silent result, or a flash failure. */
int capture_ir_to_slot(int slot, const char *name);

/* --- the same take as a 2048-tap IR in a Clone slot (IR2K, docs/tone_capture.md) --- */

#define CAP_IR2K_TAPS   2048                /* the IR2K record's taps: 46 ms, twice a user IR slot's 1024 */

/* Store the ready CAB result in Clone slot (0..IR_CLONE_SLOTS-1) as an IR2K record (fw/ir2k_format.h): the same
   window and the same 24-bit quantisation as capture_ir_to_slot, 2048 taps long, with the record's header and its
   CRC. The Clone slots are the original's file system: the record is 6280 bytes of the slot's 8192, and the slot
   loses whatever capture it held (a NAM capture or the original's). The original firmware does not play it (its IR
   lengths are zero); engine/ir2k_block.c does. The caller refreshes the catalog (rig_rebuild). 0, or -1 outside
   CAP_READY / CAP_CAB, for a bad slot or name, a silent result, or a flash failure. */
int capture_ir2k_to_clone(int slot, const char *name);

/* The loopback calibration (cable SEND -> RETURN): capture_calibrate begins that take as any other CAB session;
   when it is CAP_READY, capture_cal_save stores its IR in the tone capture bank (fw/tcap_store.h, type 1, key 0).
   capture_cal_save works only on that finished calibration take (CAP_READY, CAP_CAB), not on a later capture or an
   idle session. capture_apply_calibration(on) divides the next captures' magnitude by it (the measured phase
   stays): the CAB deconvolution by |C(f)| on its grid, the Stomp/Amp target PSD by |C(f)|^2 on the PSD's own bins
   (the calibration's 1024 taps zero-padded to the 2048-point window, so the two grids coincide). Without a
   calibration the captures go uncorrected. apply returns -1 when switching on and there is none in RAM or bank. */
int capture_calibrate(void);
int capture_cal_save(void);
int capture_apply_calibration(int on);

/* The calibration's payload in the bank: this 20-byte header, then 1024 taps of 3 bytes, little-endian, two's
   complement, value = the tap x 2^23 x 0.95 / peak; decode as (value x 2^-23) x scale. 3092 bytes in all, well
   under WVS_PAYLOAD_MAX (4048). All fields little-endian. */
#define CAP_CAL_MAGIC      "TCAL"
#define CAP_CAL_VERSION    1
#define CAP_CAL_TAPS       1024
#define CAP_CAL_HEADER     20u
#define CAP_CAL_BYTES      (CAP_CAL_HEADER + 3u * CAP_CAL_TAPS)

struct __attribute__((packed)) capture_cal {
    char magic[4];                      /* "TCAL" */
    uint8_t version;                    /* CAP_CAL_VERSION */
    uint8_t taps_log2;                  /* 10 */
    uint8_t reserved[2];
    uint32_t sample_rate;               /* AUDIO_RATE at the capture */
    int32_t peak;                       /* the direct sound's lag in the calibration IR */
    float scale;                        /* the gain of the normalised taps: tap = value x 2^-23 x scale */
};

/* --- audio interrupt: no allocation, flash access or analysis here ---
   The Guitar mode's take is the guitar input itself: capture_audio_input copies it into one ring and the main loop
   splits it into the take's two halves. capture_audio_return is ignored in that mode (there is no FX loop in the
   path), so the RETURN's samples neither advance the progress nor reach a ring. */
void capture_audio_input(const float *guitar, int frames);
void capture_audio_slot(int slot, const float *io, int frames);
void capture_audio_return(const float *ret, int frames);
int capture_sweep(float *out, int frames);      /* fills the send; 1 = the CAB capture owns it */
int capture_owns_output(void);                  /* the main outputs are muted while a take/analysis runs */
