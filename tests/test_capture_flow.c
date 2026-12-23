/* The capture sessions, driven one audio block at a time without the audio engine: the CAB take, its IR in a user
   IR slot and the loopback calibration, then the simultaneous Stomp/Amp take (an amp in the source slot, the same
   performance through a shelf on the return), its real-coherence gate and its calibrated clone. */
#include "engine/capture.h"
#include "engine/latency.h"
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
#include "engine/looper.h"
#endif
#include "dsp/deconv.h"
#include "dsp/eqmatch.h"
#include "fw/bytes.h"
#include "fw/flash_map.h"
#include "fw/ir2k_format.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "platform/audio.h"
#include "platform/flash.h"
#include "test.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define FRAMES 64
#define DELAY 12
#define MAX_BLOCKS 1000
#define CAL_TILT 0.85f                          /* the loopback calibration's 1 - tilt z^-1 (the tests that use one) */

static float send[2 * FRAMES], pending[2 * FRAMES], ret[2 * FRAMES], ir[1024];
static float delayed[16];                       /* a ring longer than DELAY: x[n - 12] and x[n - 13] */
static float system_tilt;                       /* the loopback's converters: 0 = the plain cable of most tests */

/* y[n] = gain (x[n - 12] - tilt x[n - 13]), streamed in the same 64-frame blocks as the converters. */
static void system_block(const float *in, float gain, int *pos)
{
    for (int f = 0; f < FRAMES; f++) {
        float x = in[2 * f];
        float x12 = delayed[(*pos + 16 - DELAY) & 15];
        float x13 = delayed[(*pos + 16 - DELAY - 1) & 15];
        delayed[*pos] = x;
        *pos = (*pos + 1) & 15;
        ret[2 * f] = ret[2 * f + 1] = gain * (x12 - system_tilt * x13);
    }
}

/* Model the hardware order: the return read at the start of a block answers the send produced at the end of the
   previous block. The first return therefore precedes the first sweep block and must not enter the deconvolution. */
static int run_blocks(float gain, struct capture_info *info, int limit, int *owned)
{
    int pos = 0, blocks = 0;
    memset(delayed, 0, sizeof delayed);
    memset(pending, 0, sizeof pending);         /* the send before capture_begin: silence */
    capture_get(info);
    while (info->phase == CAP_RUN && blocks < limit) {
        system_block(pending, gain, &pos);
        capture_audio_return(ret, FRAMES);
        int owns = capture_sweep(send, FRAMES);
        if (!owns)
            memset(send, 0, sizeof send);       /* no chain in this test: an unowned send is silent */
        memcpy(pending, send, sizeof pending);
        capture_poll();
        capture_get(info);
        *owned &= info->phase == CAP_RUN ? owns : !owns;
        blocks++;
    }
    return blocks;
}

static void run_take(float gain, struct capture_info *info)
{
    int owned = 1;
    int blocks = run_blocks(gain, info, MAX_BLOCKS, &owned);
    CHECK(owned, "the CAB capture owns the send only while taking the sweep and its aligned tail");
    CHECK(blocks < MAX_BLOCKS, "the take ends after the sweep and the response's tail");
    capture_stop();
    capture_poll();
    capture_get(info);
}

/* |H| of `h[0..n)` at hz, in dB (a direct DFT: the test is not in a hurry). */
static double ir_power_at(const float *h, int n, double hz)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; i++) {
        double a = 2.0 * 3.14159265358979 * hz * (double)i / (double)AUDIO_RATE;
        re += h[i] * cos(-a);
        im += h[i] * sin(-a);
    }
    return re * re + im * im;
}

/* The mean power over a third of an octave around hz, in dB: five points across the band. */
static float third_octave_db(const float *h, int n, float hz)
{
    double p = 0.0;
    for (int j = 0; j < 5; j++) {
        double f = hz * pow(2.0, ((double)j / 4.0 - 0.5) / 3.0);
        p += ir_power_at(h, n, f);
    }
    return (float)(10.0 * log10(p / 5.0 + 1e-300));
}

/* The 22 third-octave bands from 100 Hz to 12.8 kHz: the worst deviation from their mean, in dB. */
static float third_octave_spread(const float *h, int n)
{
    float db[22], sum = 0.0f, worst = 0.0f;
    for (int k = 0; k < 22; k++) {
        db[k] = third_octave_db(h, n, 100.0f * powf(2.0f, (float)k / 3.0f));
        sum += db[k];
    }
    for (int k = 0; k < 22; k++) {
        float d = fabsf(db[k] - sum / 22.0f);
        if (d > worst)
            worst = d;
    }
    return worst;
}

/* The calibration payload in the bank, decoded as engine/capture.h documents it. */
static void decode_cal(const uint8_t *p, float *out)
{
    struct capture_cal h;
    memcpy(&h, p, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        const uint8_t *q = p + CAP_CAL_HEADER + 3 * i;
        uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
        int32_t v = (int32_t)(u << 8) >> 8;
        out[i] = (float)v * (1.0f / 8388608.0f) * h.scale;
    }
}

/* The same format, written by the test (so the persisted-bank path starts from a known payload). */
static void encode_cal(const float *ir, int peak_lag, uint8_t *out)
{
    float amax = 0.0f;
    for (int i = 0; i < CAP_CAL_TAPS; i++)
        amax = fabsf(ir[i]) > amax ? fabsf(ir[i]) : amax;
    float norm = amax > 1e-6f ? 0.95f / amax : 1.0f;
    struct capture_cal h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, CAP_CAL_MAGIC, 4);
    h.version = CAP_CAL_VERSION;
    h.taps_log2 = 10;
    h.sample_rate = AUDIO_RATE;
    h.peak = peak_lag;
    h.scale = 1.0f / norm;
    memcpy(out, &h, sizeof h);
    for (int i = 0; i < CAP_CAL_TAPS; i++) {
        long q = lrintf(ir[i] * norm * 8388608.0f);
        q = q > 0x7fffff ? 0x7fffff : q < -0x800000 ? -0x800000 : q;
        uint8_t *p = out + CAP_CAL_HEADER + 3 * i;
        p[0] = (uint8_t)q;
        p[1] = (uint8_t)((unsigned long)q >> 8);
        p[2] = (uint8_t)((unsigned long)q >> 16);
    }
}

/* A ready CAB capture goes to a user IR slot: 1024 int32 of 24 bits, scale 2^-23, peak 0.95, and the name. */
static void test_ir_slot(void)
{
    struct capture_info info;
    uint8_t *img = host_flash_image();
    memset(img + FLASH_USER_IR_FS, 0xff, FLASH_USER_IR_FS_SIZE);
    irfs_mount();
    char name[18];

    CHECK(capture_ir_to_slot(3, "Test IR") != 0, "an idle session writes no IR slot");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the take saved as a user IR");
    CHECK(capture_ir_to_slot(3, "Test IR") != 0, "a running take writes no IR slot");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the take saved as a user IR is ready");
    static float ref[DECONV_BLOCK];
    int peak = -1;
    CHECK(capture_result_ir(ref, DECONV_BLOCK, &peak) == 0, "the result of the take saved as a user IR");

    CHECK(capture_ir_to_slot(-1, "x") != 0 && capture_ir_to_slot(IR_USER_COUNT, "x") != 0 &&
          capture_ir_to_slot(3, 0) != 0, "a bad slot or a null name is refused");
    CHECK(capture_ir_to_slot(3, "Test IR") == 0, "the ready IR goes to user IR slot 4");
    uint32_t at = ir_user_data(3);
    CHECK(at != 0, "slot 4 holds data");
    const uint8_t *p = at ? flash_ptr(at, IRFS_USER_DATA) : 0;
    CHECK(p != 0, "the slot's data reads from the flash");
    CHECK(ir_fs_name(0, 3, name) == 0 && strcmp(name, "Test IR") == 0, "the slot's name reads back (%s)", name);

    /* the window saved starts CAP_IR_PRE taps before the direct sound (at 12), so the direct sound lands at 8 */
    int start = peak > CAP_IR_PRE ? peak - CAP_IR_PRE : 0;
    float amax = 0.0f;
    for (int i = 0; i < 1024; i++) {
        int k = start + i;
        float a = k < DECONV_BLOCK ? fabsf(ref[k]) : 0.0f;
        amax = a > amax ? a : amax;
    }
    float scale = 0.95f / amax;
    float qpeak = 0.0f;
    int arg = 0, bad = 0;
    for (int i = 0; p && i < 1024; i++) {
        int k = start + i;
        float want_f = k < DECONV_BLOCK ? ref[k] * scale : 0.0f;
        int32_t v = (int32_t)rd32(p + 4 * i), want = (int32_t)lrintf(want_f * 8388608.0f);
        if (abs((int)(v - want)) > 1)
            bad++;
        float f = (float)v * (1.0f / 8388608.0f);
        if (fabsf(f) > qpeak) {
            qpeak = fabsf(f);
            arg = i;
        }
        if (fabsf(f - want_f) > 1.0f / 8388608.0f)
            bad++;
    }
    CHECK(bad == 0, "the 1024 int32 are the windowed result within one LSB (%d outside)", bad);
    CHECK(arg == CAP_IR_PRE, "the saved direct sound is at tap %d, want %d", arg, CAP_IR_PRE);
    CHECK(fabsf(qpeak - 0.95f) < 1e-3f, "the stored IR peaks at 0.95, got %.6f", qpeak);

    capture_cancel();

    /* a silent take is no cabinet: the slot stays as it is */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a silent take");
    run_take(0.0f, &info);
    CHECK(info.phase == CAP_READY, "the silent take is ready");
    CHECK(capture_ir_to_slot(4, "Silent") != 0, "a silent result writes no slot");
    CHECK(ir_user_data(4) == 0, "the silent result left slot 5 empty");
    capture_cancel();

    CHECK(capture_ir_to_slot(3, "Again") != 0, "a cancelled take writes no IR slot");
}

/* A ready CAB capture saved as a 2048-tap IR in a Clone slot (IR2K, fw/ir2k_format.h): the same window as the user
   IR slots, 2048 taps of 24 bits at 0.95, the record's header and CRC, and the name. */
static void test_ir2k_slot(void)
{
    struct capture_info info;
    memset(host_flash_image() + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    irfs_mount();
    char name[18];

    CHECK(capture_ir2k_to_clone(3, "Room 2k") != 0, "an idle session writes no Clone slot");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the take saved as a 2048-tap IR");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the take saved as a 2048-tap IR is ready");
    static float ref[DECONV_BLOCK];
    int peak = -1;
    CHECK(capture_result_ir(ref, CAP_IR2K_TAPS, &peak) == 0, "the take has the 2048 taps");
    CHECK(capture_result_ir(ref, DECONV_BLOCK + 1, &peak) != 0, "and no more than the deconvolution's block");

    CHECK(capture_ir2k_to_clone(-1, "x") != 0 && capture_ir2k_to_clone(IR_CLONE_SLOTS, "x") != 0 &&
          capture_ir2k_to_clone(3, 0) != 0, "a bad slot or a null name is refused");
    CHECK(capture_ir2k_to_clone(3, "Room 2k") == 0, "the ready IR goes to Clone slot 4");
    struct ir_dir d;
    memset(&d, 0, sizeof d);
    uint32_t at = ir_clone_data(&d, 3);
    CHECK(at != 0, "Clone slot 4 holds data");
    const uint8_t *p = at ? flash_ptr(at, IRFS_CLONE_DATA) : 0;
    CHECK(p != 0, "the slot's data reads from the flash");
    CHECK(ir_fs_name(1, 3, name) == 0 && strcmp(name, "Room 2k") == 0, "the slot's name reads back (%s)", name);
    const struct ir2k_header *h = (const struct ir2k_header *)(const void *)p;
    CHECK(h && memcmp(h->magic, IR2K_MAGIC, 4) == 0 && h->version == IR2K_VERSION && h->taps == IR2K_TAPS &&
          h->sample_rate == AUDIO_RATE, "the record's header (%.4s, %u, %u, %u)", h ? h->magic : "", h ? h->version : 0,
          h ? h->taps : 0, h ? (unsigned)h->sample_rate : 0);
    CHECK(h && h->peak == peak, "the header keeps the direct sound's lag (%d)", h ? h->peak : -1);
    CHECK(ir2k_valid(p, IR2K_BYTES), "the header and the taps pass their CRC");
    int zero = 1;
    for (int i = 0x28; p && i < 0x88; i++)       /* the pad, the words at +0x7c and +0x84 among them */
        if (p[i])
            zero = 0;
    CHECK(zero, "the original's Clone module reads its IR lengths as 0: the stock firmware passes the signal");

    /* the taps are the same window the user IR slots would take, 2048 long */
    int start = peak > CAP_IR_PRE ? peak - CAP_IR_PRE : 0;
    float amax = 0.0f;
    for (int i = 0; i < CAP_IR2K_TAPS; i++) {
        int k = start + i;
        float a = k < DECONV_BLOCK ? fabsf(ref[k]) : 0.0f;
        amax = a > amax ? a : amax;
    }
    float scale = 0.95f / amax;
    const uint8_t *taps = p ? p + IR2K_HEADER : 0;
    float qpeak = 0.0f;
    int arg = 0, bad = 0;
    for (int i = 0; taps && i < CAP_IR2K_TAPS; i++) {
        int k = start + i;
        float want_f = k < DECONV_BLOCK ? ref[k] * scale : 0.0f;
        uint32_t u = (uint32_t)taps[3 * i] | (uint32_t)taps[3 * i + 1] << 8 | (uint32_t)taps[3 * i + 2] << 16;
        int32_t v = (int32_t)(u << 8) >> 8;
        float f = (float)v * (1.0f / 8388608.0f);
        if (fabsf(f - want_f) > 1.0f / 8388608.0f)
            bad++;
        if (fabsf(f) > qpeak) {
            qpeak = fabsf(f);
            arg = i;
        }
    }
    CHECK(bad == 0, "the 2048 taps are the windowed result within one LSB (%d outside)", bad);
    CHECK(arg == CAP_IR_PRE, "the saved direct sound is at tap %d, want %d", arg, CAP_IR_PRE);
    CHECK(fabsf(qpeak - 0.95f) < 1e-3f, "the stored IR peaks at 0.95, got %.6f", qpeak);
    capture_cancel();

    /* a silent take is no cabinet: the Clone slot keeps what it had */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a silent take for the Clone slot");
    run_take(0.0f, &info);
    CHECK(info.phase == CAP_READY, "the silent take is ready");
    CHECK(capture_ir2k_to_clone(4, "Silent") != 0, "a silent result writes no Clone slot");
    CHECK(ir_clone_data(&d, 4) == 0, "the silent result left Clone slot 5 empty");
    capture_cancel();
    CHECK(capture_ir2k_to_clone(3, "Again") != 0, "a cancelled take writes no Clone slot");
}

/* The loopback calibration: SEND -> RETURN, stored in the bank, divided out of the next capture. */
static void test_calibration(void)
{
    struct capture_info info;
    static float caldec[CAP_CAL_TAPS];
    static float synth[CAP_CAL_TAPS];
    static uint8_t enc[CAP_CAL_BYTES];
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    uint32_t len = 0xdeadbeefu;
    CHECK(!tcap_cal_get(&len) && len == 0, "no calibration in the bank: *len = 0, got %u", (unsigned)len);
    CHECK(capture_cal_save() != 0, "there is no calibration to save yet");
    CHECK(capture_apply_calibration(1) != 0, "a calibration that does not exist cannot be enabled");
    CHECK(capture_apply_calibration(0) == 0, "disabling one is always allowed");

    /* the cable the other tests use, as the calibration itself: 0.5 at 12 samples */
    memset(synth, 0, sizeof synth);
    synth[12] = 0.5f;

    /* a payload that fails its own header is refused, even though its record's CRC is fine */
    encode_cal(synth, 12, enc);
    enc[0] = 'X';
    CHECK(tcap_cal_put(enc, CAP_CAL_BYTES) == 0, "a corrupted calibration is put in the bank");
    CHECK(capture_apply_calibration(1) != 0, "a corrupted calibration is refused");
    CHECK(capture_apply_calibration(0) == 0, "the refused calibration stays off");

    /* a valid payload in the bank with no capture in RAM (as after a reboot): enabling decodes and uses it */
    encode_cal(synth, 12, enc);
    CHECK(tcap_cal_put(enc, CAP_CAL_BYTES) == 0, "a valid calibration is put in the bank");
    CHECK(capture_apply_calibration(1) == 0, "the bank's calibration is enabled without a capture in RAM");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the loopback corrected by the bank's calibration");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the persisted-calibration take is ready (phase %d)", info.phase);
    int peak = -1;
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the persisted-calibration take has an IR");
    float spread = third_octave_spread(ir, 1024);
    CHECK(spread <= 0.5f, "the bank's calibration flattens the loopback: worst %.2f dB", spread);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak] - 1.0f) < 0.1f,
          "the bank's calibration makes the loopback a unit impulse, got %.3f", peak >= 0 ? ir[peak] : 0.0f);
    capture_cancel();

    /* now the real loopback take: its IR goes to the bank */
    CHECK(capture_apply_calibration(0) == 0, "the bank's calibration is disabled");
    CHECK(capture_calibrate() == 0, "begin the loopback calibration");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the calibration take is ready (phase %d)", info.phase);
    CHECK(capture_cal_save() == 0, "the calibration goes to the bank");
    const uint8_t *p = tcap_cal_get(&len);
    CHECK(p && len == CAP_CAL_BYTES, "the bank holds the calibration: %u bytes, want %u", (unsigned)len,
          (unsigned)CAP_CAL_BYTES);
    if (!p || len != CAP_CAL_BYTES) {
        capture_cancel();
        return;
    }
    struct capture_cal h;
    memcpy(&h, p, sizeof h);
    CHECK(memcmp(h.magic, CAP_CAL_MAGIC, 4) == 0 && h.version == CAP_CAL_VERSION && h.taps_log2 == 10,
          "the calibration's header (%.4s, %u, %u)", h.magic, h.version, h.taps_log2);
    decode_cal(p, caldec);
    capture_cancel();                           /* the calibration take is done; the calibration stays available */
    CHECK(capture_cal_save() != 0, "an idle session saves no calibration");

    CHECK(capture_apply_calibration(1) == 0, "the stored calibration is enabled");

    /* a second loopback take, now corrected: the calibration divided by itself, a unit impulse */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the corrected loopback take");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the corrected loopback take is ready");
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the corrected loopback take has an IR");
    spread = third_octave_spread(ir, 1024);
    CHECK(spread <= 0.5f, "the corrected loopback is flat within 0.5 dB in 1/3 octave: worst %.2f dB", spread);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak]) > 0.95f,
          "the corrected loopback is a unit impulse, got %.3f at %d", peak >= 0 && peak < 1024 ? ir[peak] : 0.0f,
          peak);
    CHECK(capture_cal_save() != 0, "a capture that is not the calibration saves nothing");
    capture_cancel();

    /* with the calibration off the same take returns exactly the calibration's curve */
    CHECK(capture_apply_calibration(0) == 0, "the calibration is disabled");
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the uncorrected loopback take");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY, "the uncorrected loopback take is ready");
    static float raw[1024];
    CHECK(capture_result_ir(raw, 1024, &peak) == 0, "the uncorrected loopback take has an IR");
    float err = 0.0f;
    for (int i = 0; i < 1024; i++) {
        float e = fabsf(raw[i] - caldec[i]);
        if (e > err)
            err = e;
    }
    CHECK(err < 1e-4f, "uncorrected, the loopback is the calibration curve, worst %.2e", err);
    CHECK(peak >= 0 && peak < 1024 && fabsf(raw[peak] - 0.5f) < 0.02f,
          "uncorrected, the loopback keeps the cable's 0.5, got %.3f", peak >= 0 && peak < 1024 ? raw[peak] : 0.0f);
    capture_cancel();
}

/* The Stomp/Amp EQ match end to end: the source slot's noise and the return through y = x - 0.5 x[n-1] (a +6.4 dB
   tilt from 500 Hz to 10 kHz), 512 blocks through the hooks, then the correction and its 512-tap FIR. */
static float eq_noise(uint32_t *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}

static void eq_take(uint32_t s1, uint32_t s2, int same_side, struct capture_info *info)
{
    static float src[2 * FRAMES], tgt[2 * FRAMES];
    float prev = 0.0f;
    capture_get(info);
    for (int b = 0; b < 512 && info->phase == CAP_RUN; b++) {
        for (int f = 0; f < FRAMES; f++) {
            float x = 0.2f * eq_noise(&s1);
            src[2 * f] = src[2 * f + 1] = x;
            if (!same_side)
                x = 0.2f * eq_noise(&s2);
            float y = x - 0.5f * prev;
            prev = x;
            tgt[2 * f] = tgt[2 * f + 1] = y;
        }
        capture_audio_slot(3, src, FRAMES);
        capture_audio_return(tgt, FRAMES);
        capture_poll();
        capture_get(info);
    }
    capture_stop();
    capture_poll();
    capture_get(info);
}

static void test_eq_take(void)
{
    struct capture_info info;
    static float fir[512];
    float level = 0.0f;

    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin an amp take");
    eq_take(1, 0, 1, &info);
    CHECK(info.phase == CAP_READY, "the amp take is ready (phase %d)", info.phase);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the EQ-match FIR");
    CHECK(capture_result_fir(fir, 513, &level) != 0, "refuse more than the 512 taps");
    float lo = third_octave_db(fir, 512, 500.0f), hi = third_octave_db(fir, 512, 10000.0f);
    CHECK(fabsf((hi - lo) - 6.4f) < 1.5f, "the FIR carries the tilt: %+.2f dB from 500 Hz to 10 kHz, want 6.4",
          hi - lo);
    /* the Result page's curve is the same H(f), at its 113 log-spaced points: the same tilt, and inside the
       correction's +-24 dB band */
    static float curve[CAP_CURVE_POINTS];
    CHECK(capture_result_curve(curve, CAP_CURVE_POINTS) == 0, "the correction curve for the page");
    int at500 = 0, at10k = 0;                          /* the points nearest those two frequencies */
    float d500 = 1e9f, d10k = 1e9f;
    for (int i = 0; i < CAP_CURVE_POINTS; i++) {
        float hz = 30.0f * powf(18000.0f / 30.0f, (float)i / (float)(CAP_CURVE_POINTS - 1));
        if (fabsf(hz - 500.0f) < d500)
            d500 = fabsf(hz - 500.0f), at500 = i;
        if (fabsf(hz - 10000.0f) < d10k)
            d10k = fabsf(hz - 10000.0f), at10k = i;
    }
    CHECK(fabsf((curve[at10k] - curve[at500]) - 6.4f) < 1.5f,
          "the curve carries it too: %+.2f dB (%+.1f at 10 kHz, %+.1f at 500 Hz)", curve[at10k] - curve[at500],
          curve[at10k], curve[at500]);
    int inside = 1;
    for (int i = 0; i < CAP_CURVE_POINTS; i++)
        if (curve[i] > 24.5f || curve[i] < -24.5f)
            inside = 0;
    CHECK(inside, "and stays inside the correction's +-24 dB band");
    /* the trim is 10 log10 of the power ratio: y = x - 0.5 x[n-1] is 1.25x the source's power over the whole
       spectrum, but the band 30 Hz-18 kHz leaves out the top where the filter boosts it, so +0.135 dB */
    CHECK(fabsf(level - 0.135f) < 0.03f, "the level trim (10 log10 of power) over 30 Hz-18 kHz: %+.3f dB, "
          "want +0.135", level);
    CHECK(info.coherence >= 0.0f && info.coherence <= 1.0f, "the coherence proxy is a 0..1 diagnostic: %.3f",
          info.coherence);
    float coh_same = info.coherence;
    CHECK(info.max_boost_db > 0.5f && info.max_cut_db < -0.5f, "the correction's extremes: %+.1f / %+.1f dB",
          info.max_boost_db, info.max_cut_db);
    CHECK(info.max_boost_db <= 24.0f && info.max_cut_db >= -24.0f, "inside the +-24 dB limit");
    capture_cancel();

    /* two unrelated performances: the real coherence (the cross-spectrum's, Task 13) refuses the take */
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin an unrelated take");
    eq_take(7, 8, 0, &info);
    CHECK(info.phase == CAP_FAIL, "an unrelated take fails (phase %d)", info.phase);
    CHECK(info.coherence < coh_same, "its shape proxy is lower: %.3f vs %.3f", info.coherence, coh_same);
    CHECK(info.xcoherence < 0.5f, "its real coherence is %.3f, below the 0.5 gate", info.xcoherence);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a refused take has no FIR");
    capture_cancel();

    /* no complete window on either side: no take */
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin a silent take");
    capture_stop();
    capture_poll();
    capture_get(&info);
    CHECK(info.phase == CAP_FAIL, "a take with no windows fails");
    capture_cancel();
}

/* ---------------------------------------------------------------- the simultaneous Stomp/Amp take */

static const float amp_fir[4] = { 0.55f, 0.30f, 0.10f, 0.05f };   /* the synthetic amp's FIR */
#define AMP_BLOCKS 512

/* The synthetic amp: a four-tap FIR and a soft clip (its third harmonic ~33 dB down at this level), the source slot's
   block output. Both sides of the take go through it, so it cancels from the ratio; it makes the take nonlinear. */
static float amp_sample(float x, float *h)
{
    h[3] = h[2];
    h[2] = h[1];
    h[1] = h[0];
    h[0] = x;
    float v = 0.0f;
    for (int i = 0; i < 4; i++)
        v += amp_fir[i] * h[i];
    return tanhf(1.5f * v) / 1.5f;
}

/* The shelf being captured, y = x - 0.5 x[n - 1], at hz: its power (the same filter the return applies). */
static double shelf_power_at(double hz)
{
    double w = 2.0 * 3.14159265358979 * hz / (double)AUDIO_RATE;
    double re = 1.0 - 0.5 * cos(w), im = 0.5 * sin(w);
    return re * re + im * im;
}

/* The 20 third-octave bands from 100 Hz to 8 kHz: the RMS, in dB, of the FIR's deviation from the shelf, the FIR's
   overall gain (minphase_fir's peak normalisation) removed from each band. */
static float shelf_rms_db(const float *h, int n)
{
    float d[20], mean = 0.0f;
    for (int k = 0; k < 20; k++) {
        double f = 100.0 * pow(2.0, (double)k / 3.0), p = 0.0, want = 0.0;
        for (int j = 0; j < 5; j++) {
            double g = f * pow(2.0, ((double)j / 4.0 - 0.5) / 3.0);
            p += (double)ir_power_at(h, n, g);
            want += shelf_power_at(g);
        }
        d[k] = (float)(10.0 * log10(p / want));
        mean += d[k];
    }
    mean /= 20.0f;
    float ss = 0.0f;
    for (int k = 0; k < 20; k++)
        ss += (d[k] - mean) * (d[k] - mean);
    return sqrtf(ss / 20.0f);
}

struct amp_opts {
    uint32_t s1, s2;                            /* the performance's seeds: s2 = 0 is the same performance */
    int converters;                             /* the return through the loopback's 0.5 at 12 and -0.425 at 13 */
    int silent;                                 /* the source slot's output is digital silence */
    int lag;                                    /* the return is this many samples behind the source (the FX loop) */
};

/* A simultaneous take through the real hooks: the source slot's synthetic amp, and the return, the same performance
   through the test's shelf, then the converters. 0.2 peak: the clip is engaged but mild. */
static void amp_take(const struct amp_opts *o, struct capture_info *info)
{
    static float src[2 * FRAMES], tgt[2 * FRAMES], late[1024];
    float h1[4] = { 0 }, h2[4] = { 0 }, x2prev = 0.0f, q[16] = { 0 };
    int qn = 0, ln = 0;
    uint32_t s1 = o->s1, s2 = o->s2;
    memset(late, 0, sizeof late);               /* the transport's lag, when the test asks for one */
    capture_get(info);
    for (int b = 0; b < AMP_BLOCKS && info->phase == CAP_RUN; b++) {
        for (int f = 0; f < FRAMES; f++) {
            float x1 = o->silent ? 0.0f : 0.2f * eq_noise(&s1);
            float x2 = s2 ? 0.2f * eq_noise(&s2) : x1;
            float sx = x2 - 0.5f * x2prev;      /* the shelf */
            x2prev = x2;
            src[2 * f] = src[2 * f + 1] = amp_sample(x1, h1);
            float y = amp_sample(sx, h2);
            if (o->converters) {                /* the loopback's tilt, the calibration's 12-sample lag */
                q[qn] = y;
                y = 0.5f * (q[(qn + 16 - 12) & 15] - CAL_TILT * q[(qn + 16 - 13) & 15]);
                qn = (qn + 1) & 15;
            }
            if (o->lag > 0) {                   /* the hardware's order: the return is the source's content later */
                late[ln] = y;
                y = late[(ln + 1024 - o->lag) & 1023];
                ln = (ln + 1) & 1023;
            }
            tgt[2 * f] = tgt[2 * f + 1] = y;
        }
        capture_audio_slot(3, src, FRAMES);
        capture_audio_return(tgt, FRAMES);
        capture_poll();
        capture_get(info);
    }
    capture_stop();
    capture_poll();
    capture_get(info);
}

/* The Stomp/Amp clone end to end: the shelf, the coherence gate, the silent source and the loopback calibration. */
static void test_eq_amp(void)
{
    struct capture_info info;
    static float fir[512];
    float level = 0.0f;

    /* the same performance on both sides, the return through the shelf: the clone is the shelf */
    struct amp_opts one = { 11, 0, 0, 0, 0 };
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the simultaneous amp take");
    amp_take(&one, &info);
    CHECK(info.phase == CAP_READY, "the shelf take is ready (phase %d)", info.phase);
    CHECK(info.xcoherence > 0.9f, "the same performance: real coherence %.3f, want > 0.9", info.xcoherence);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the shelf take's FIR");
    float rms = shelf_rms_db(fir, 512);
    CHECK(rms < 1.5f, "the FIR is the shelf: %.2f dB RMS in 1/3 octave, want < 1.5", rms);
    capture_cancel();

    /* the hardware's order: the converters read the return at the block's start, so the target ring is the source's
       content LAT_BUFFERS samples later (the FX loop's round trip). A constant lag is a phase on every window's cross
       term, and the take still measures the shelf - the fixed Hann taper only starts to cost coherence further out. */
    struct amp_opts late = { 11, 0, 0, 0, LAT_BUFFERS };
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the transport-lag take");
    amp_take(&late, &info);
    CHECK(info.phase == CAP_READY, "a %d-sample transport lag is ready (phase %d)", LAT_BUFFERS, info.phase);
    CHECK(info.xcoherence > 0.9f, "the documented %d-sample lag: coherence %.3f > 0.9", LAT_BUFFERS,
          info.xcoherence);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the lagged take's FIR");
    rms = shelf_rms_db(fir, 512);
    CHECK(rms < 1.5f, "the lag does not change the curve: %.2f dB RMS from the shelf, want < 1.5", rms);
    capture_cancel();

    /* 400 samples out the fixed taper costs real coherence (0.778 here), but the take still passes: the
       documented hardware lag is 124, and a loop this long needs the wizard to align the two streams */
    late.lag = 400;
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the 400-sample-lag take");
    amp_take(&late, &info);
    CHECK(info.phase == CAP_READY, "a 400-sample lag is still ready (phase %d)", info.phase);
    CHECK(info.xcoherence > 0.5f, "at 400 samples the fixed window costs coherence: %.3f, still over the gate",
          info.xcoherence);
    capture_cancel();

    /* two performances: the real coherence refuses the take with "play again" (CAP_FAIL) */
    struct amp_opts two = { 7, 8, 0, 0, 0 };
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the unrelated take");
    amp_take(&two, &info);
    CHECK(info.phase == CAP_FAIL, "two unrelated performances fail (phase %d)", info.phase);
    CHECK(info.xcoherence < 0.5f, "their real coherence %.3f is below the 0.5 gate", info.xcoherence);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a refused take has no FIR");
    capture_cancel();

    /* a silent source: nothing to match, whatever the return says */
    struct amp_opts none = { 11, 0, 0, 1, 0 };
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the silent-source take");
    amp_take(&none, &info);
    CHECK(info.phase == CAP_FAIL, "a silent source fails (phase %d)", info.phase);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "the silent-source take has no FIR");
    capture_cancel();

    /* the loopback's tilt as the calibration: a 0.5 cable and 1 - 0.85 z^-1 at the 12-sample lag. The return of
       the amp take then carries it, so the take with the calibration enabled corrects it and the one without leaves
       it. */
    system_tilt = CAL_TILT;
    CHECK(capture_calibrate() == 0, "begin the tilted loopback calibration");
    run_take(0.5f, &info);
    system_tilt = 0.0f;
    CHECK(info.phase == CAP_READY, "the tilted calibration take is ready (phase %d)", info.phase);
    CHECK(capture_cal_save() == 0, "the tilted calibration is stored");
    capture_cancel();                           /* a finished take drops its scratch; the calibration stays */
    CHECK(capture_apply_calibration(1) == 0, "the tilted calibration is enabled");

    struct amp_opts through = { 23, 0, 1, 0, 0 };
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the corrected take");
    amp_take(&through, &info);
    CHECK(info.phase == CAP_READY, "the corrected take is ready (phase %d)", info.phase);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the corrected take's FIR");
    rms = shelf_rms_db(fir, 512);
    CHECK(rms < 1.5f, "the calibration is divided out: %.2f dB RMS from the shelf, want < 1.5", rms);
    capture_cancel();

    CHECK(capture_apply_calibration(0) == 0, "the calibration is disabled");
    CHECK(capture_begin(CAP_AMP, 3) == 0, "begin the uncorrected take");
    amp_take(&through, &info);
    CHECK(info.phase == CAP_READY, "the uncorrected take is ready (phase %d)", info.phase);
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the uncorrected take's FIR");
    float raw = shelf_rms_db(fir, 512);
    CHECK(raw > 3.0f, "uncorrected, the calibration's tilt stays in the clone: %.2f dB RMS, want > 3", raw);
    capture_cancel();
}

/* ---------------------------------------------------------------- the Guitar mode's two takes */

/* Two synthetic instruments over the same excitation, one take each: a short FIR is the instrument's response and the
   noise the take is played with is the phrase. The correction is the ratio of the two responses, so the checks below
   compare the FIR and the trim with that analytic ratio. */
struct guitar {
    const float *h;
    int n;
    float z[8];
};

/* One take's settings: the instrument (and optionally the one its second half is played with - the unsteady take),
   the phrase's noise seed and its level (over 1.0 clips the input stage, as a too-loud instrument does). */
struct guit_opts {
    const float *h;
    int n;
    const float *change;
    int change_n;
    uint32_t seed;
    float level;
};

/* the target: a bright instrument (its response is +2.6 dB over the source's at 100 Hz, +6.6 dB at 8 kHz) */
static const float guit_target_h[6] = { 0.70f, 0.20f, 0.05f, 0.02f, 0.01f, 0.01f };
/* the source: the player's warmer instrument */
static const float guit_source_h[6] = { 0.40f, 0.10f, 0.05f, 0.08f, 0.06f, 0.04f };
#define GUIT_TAPS 6
#define GUIT_N    ((int)(CAP_TAKE_SECONDS * (float)AUDIO_RATE))    /* one take's ten seconds */

static float guitar_step(struct guitar *g, float x)
{
    for (int i = 7; i > 0; i--)
        g->z[i] = g->z[i - 1];
    g->z[0] = x;
    float v = 0.0f;
    for (int i = 0; i < g->n; i++)
        v += g->h[i] * g->z[i];
    return v;
}

/* One take through the real hook: the noisy phrase through o->h on the guitar input for `samples` samples, polled as
   the main loop would, then the manual stop (a no-op when the engine's ten seconds ended the take). o->change
   replaces the instrument at the take's own half boundary: the unsteady take the gate refuses. */
static void guit_take(const struct guit_opts *o, int samples, struct capture_info *info)
{
    static float in[2 * FRAMES];
    struct guitar a = { o->h, o->n, { 0 } },
                  b = { o->change ? o->change : o->h, o->change ? o->change_n : o->n, { 0 } };
    const int half = (int)(CAP_TAKE_SECONDS * 0.5f * (float)AUDIO_RATE);
    uint32_t seed = o->seed;
    capture_get(info);
    for (int at = 0; at < samples && info->phase == CAP_RUN; at += FRAMES) {
        for (int f = 0; f < FRAMES; f++) {
            struct guitar *g = at + f < half ? &a : &b;
            in[2 * f] = in[2 * f + 1] = guitar_step(g, o->level * eq_noise(&seed));
        }
        capture_audio_input(in, FRAMES);
        capture_poll();
        capture_get(info);
    }
    capture_stop();                             /* only a short take is still running here */
    capture_poll();
    capture_get(info);
}

/* The two takes of one Guitar session: the target, the pause, the player's own instrument. Returns with `info` at
   READY, or at FAIL when either take's refusal (a clipped input, silence, half a take, a drifted take) ended it. */
static void guit_session(const struct guit_opts *target, const struct guit_opts *source, struct capture_info *info)
{
    CHECK(capture_begin(CAP_GUIT, -1) == 0, "begin a guitar capture");
    guit_take(target, GUIT_N, info);
    if (info->phase != CAP_WAIT)
        return;
    CHECK(capture_next() == 0, "the second take starts after the first");
    guit_take(source, GUIT_N, info);
}

/* The 20 third-octave bands from 100 Hz to 8 kHz: the RMS, in dB, of the FIR's deviation from the two instruments'
   ratio, the FIR's own overall gain (minphase_fir's peak normalisation) removed from each band. */
static float guitar_rms_db(const float *fir, int nf, const float *t, int tn, const float *s, int sn)
{
    float d[20], mean = 0.0f;
    for (int k = 0; k < 20; k++) {
        double f = 100.0 * pow(2.0, (double)k / 3.0), p = 0.0, want = 0.0;
        for (int j = 0; j < 5; j++) {
            double g = f * pow(2.0, ((double)j / 4.0 - 0.5) / 3.0);
            p += (double)ir_power_at(fir, nf, g);
            want += (double)ir_power_at(t, tn, g) / (double)ir_power_at(s, sn, g);
        }
        d[k] = (float)(10.0 * log10(p / want));
        mean += d[k];
    }
    mean /= 20.0f;
    float ss = 0.0f;
    for (int k = 0; k < 20; k++)
        ss += (d[k] - mean) * (d[k] - mean);
    return sqrtf(ss / 20.0f);
}

/* 10 log10 of the two instruments' power ratio over 30 Hz-18 kHz, the same sums the engine takes of the PSD's bins
   (whose spacing is even), so this is what the level trim must measure. */
static float guitar_level_db(const float *t, int tn, const float *s, int sn)
{
    double sumt = 0.0, sums = 0.0;
    for (double f = 30.0; f <= 18000.0; f += 21.5) {
        sumt += (double)ir_power_at(t, tn, f);
        sums += (double)ir_power_at(s, sn, f);
    }
    return (float)(10.0 * log10(sumt / sums));
}

/* The Guitar clone end to end: the target and the source takes through the input hook, the two halves' gates, the
   ratio, the 512-tap FIR and the trim. */
static void test_guit_two_takes(void)
{
    struct capture_info info;
    static float fir[512], curve[CAP_CURVE_POINTS];
    float level = 0.0f;
    const struct guit_opts target = { guit_target_h, GUIT_TAPS, 0, 0, 21, 0.05f };
    const struct guit_opts source = { guit_source_h, GUIT_TAPS, 0, 0, 22, 0.05f };

    CHECK(capture_next() != 0, "no second take without a session");
    guit_session(&target, &source, &info);
    CHECK(info.phase == CAP_READY, "the two-take guitar capture is ready (phase %d, %.2f dB)", info.phase,
          info.stability);
    CHECK(info.take == 1, "the finished session was on its second take (take %d)", info.take);
    CHECK(info.stability >= 0.0f && info.stability < EQMATCH_STABILITY_MAX, "both halves agree: worst %.2f dB",
          info.stability);
    CHECK(!info.clipped && !info.silent, "a healthy take is neither clipped nor silent");
    CHECK(capture_next() != 0, "a finished session has no next take");
    CHECK(capture_result_fir(fir, 512, &level) == 0, "the guitar clone's 512 taps");
    CHECK(capture_result_fir(fir, 513, &level) != 0, "refuse more than the 512 taps");
    float rms = guitar_rms_db(fir, 512, guit_target_h, GUIT_TAPS, guit_source_h, GUIT_TAPS);
    CHECK(rms < 1.5f, "the clone corrects the source to the target: %.2f dB RMS in 1/3 octave, want < 1.5", rms);

    /* the Result page's curve is the same ratio: the point at 1 kHz */
    CHECK(capture_result_curve(curve, CAP_CURVE_POINTS) == 0, "the guitar clone's correction curve");
    int at1k = 0;
    float d1k = 1e9f;
    for (int i = 0; i < CAP_CURVE_POINTS; i++) {
        float hz = 30.0f * powf(18000.0f / 30.0f, (float)i / (float)(CAP_CURVE_POINTS - 1));
        if (fabsf(hz - 1000.0f) < d1k) {
            d1k = fabsf(hz - 1000.0f);
            at1k = i;
        }
    }
    float want1k = (float)(10.0 * log10(ir_power_at(guit_target_h, GUIT_TAPS, 1000.0) /
                                       ir_power_at(guit_source_h, GUIT_TAPS, 1000.0)));
    CHECK(fabsf(curve[at1k] - want1k) < 1.5f, "the curve at 1 kHz: %+.2f dB, want %+.2f", curve[at1k], want1k);
    int inside = 1;
    for (int i = 0; i < CAP_CURVE_POINTS; i++)
        if (curve[i] > 24.5f || curve[i] < -24.5f)
            inside = 0;
    CHECK(inside, "and inside the correction's +-24 dB band");

    /* the trim is the two instruments' power ratio, the same number the screen shows */
    float want = guitar_level_db(guit_target_h, GUIT_TAPS, guit_source_h, GUIT_TAPS);
    CHECK(fabsf(level - want) < 0.5f, "the level trim: %+.2f dB, want %+.2f", level, want);
    CHECK(fabsf(info.level_db - level) < 1e-3f, "the result's trim is the page's (%.3f vs %.3f)", info.level_db,
          level);
    CHECK(info.max_boost_db > 0.5f && info.max_cut_db > -24.5f && info.max_boost_db < 24.5f,
          "the correction's extremes: %+.1f / %+.1f dB", info.max_boost_db, info.max_cut_db);

    capture_cancel();
    capture_get(&info);
    CHECK(info.phase == CAP_IDLE, "cancel restores the idle state");
    CHECK(capture_result_fir(fir, 512, &level) != 0, "an idle session has no FIR");
}

/* The Guitar mode's refusals and its two-take state machine: the second take needs the first, a cancel in the middle
   leaves the idle session, and a clipped input, silence, half a take or a drifted take is refused with its own reason
   (capture_info.clipped / silent / stability), never a take with no FIR answered. */
static void test_guit_gates(void)
{
    struct capture_info info;
    static float fir[512], loud[2 * FRAMES], zero[2 * FRAMES];
    float level = 0.0f;
    for (int i = 0; i < 2 * FRAMES; i++)
        loud[i] = 4.0f;

    /* the first take runs, the FX return is not in this path, and the second take cannot start yet */
    const struct guit_opts t31 = { guit_target_h, GUIT_TAPS, 0, 0, 31, 0.05f };
    CHECK(capture_begin(CAP_GUIT, -1) == 0, "begin a guitar take to cancel");
    CHECK(capture_next() != 0, "the second take cannot start while the first runs");
    capture_get(&info);
    CHECK(info.phase == CAP_RUN && info.take == 0, "the session starts on the target take");
    capture_audio_return(loud, FRAMES);
    capture_get(&info);
    CHECK(info.phase == CAP_RUN && !info.clipped, "the Guitar take ignores the FX return");
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a running take has no result");
    guit_take(&t31, GUIT_N, &info);
    CHECK(info.phase == CAP_WAIT, "the target take waits for the second (phase %d)", info.phase);
    CHECK(info.take == 1, "the pause announces the second take (take %d)", info.take);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "the pause has no result");
    capture_cancel();
    capture_get(&info);
    CHECK(info.phase == CAP_IDLE, "a cancel in the pause leaves the idle state");

    /* an unsteady target: the instrument changes at the take's half boundary */
    const struct guit_opts tu = { guit_target_h, GUIT_TAPS, guit_source_h, GUIT_TAPS, 41, 0.05f };
    const struct guit_opts s42 = { guit_source_h, GUIT_TAPS, 0, 0, 42, 0.05f };
    guit_session(&tu, &s42, &info);
    CHECK(info.phase == CAP_FAIL, "a target take that changes mid-phrase fails (phase %d, %.1f dB)", info.phase,
          info.stability);
    CHECK(info.take == 0 && info.stability > EQMATCH_STABILITY_MAX, "the target's gate: take %d, %.1f dB, want > 3",
          info.take, info.stability);
    CHECK(!info.clipped && !info.silent, "the drift is neither a clip nor silence");
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a failed target has no FIR");
    capture_cancel();

    /* an unsteady source: the target was accepted, the second take is not */
    const struct guit_opts t51 = { guit_target_h, GUIT_TAPS, 0, 0, 51, 0.05f };
    const struct guit_opts su = { guit_source_h, GUIT_TAPS, guit_target_h, GUIT_TAPS, 52, 0.05f };
    guit_session(&t51, &su, &info);
    CHECK(info.phase == CAP_FAIL, "a source take that changes mid-phrase fails (phase %d)", info.phase);
    CHECK(info.take == 1 && info.stability > EQMATCH_STABILITY_MAX, "the source's gate: take %d, %.1f dB, want > 3",
          info.take, info.stability);
    CHECK(!info.clipped && !info.silent, "the drift is neither a clip nor silence");
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a failed source has no FIR");
    capture_cancel();

    /* a take that stops before its half boundary: the second half has no window to compare */
    const struct guit_opts t61 = { guit_target_h, GUIT_TAPS, 0, 0, 61, 0.05f };
    CHECK(capture_begin(CAP_GUIT, -1) == 0, "begin a short guitar take");
    guit_take(&t61, GUIT_N / 2 - 1000, &info);
    CHECK(info.phase == CAP_FAIL && info.stability >= EQMATCH_SILENT_DB, "half a take fails (phase %d, %.1f dB)",
          info.phase, info.stability);
    CHECK(!info.silent && !info.clipped, "a short take is not a silent or clipped one");
    capture_cancel();

    /* silence: two silent halves are as steady as anything, but there is no instrument in them. This is the field's
       most common mistake (instrument off, cable out, volume at zero): the reason must be "silent", not "unsteady". */
    CHECK(capture_begin(CAP_GUIT, -1) == 0, "begin a silent guitar take");
    for (int at = 0; at < GUIT_N; at += FRAMES) {
        capture_audio_input(zero, FRAMES);
        capture_poll();
    }
    capture_get(&info);
    CHECK(info.phase == CAP_FAIL && info.silent && !info.clipped,
          "a silent take is refused as silent (phase %d, %.2f dB)", info.phase, info.stability);
    CHECK(info.stability < 1.0f, "two silent halves are steady: %.2f dB", info.stability);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a silent take has no FIR");
    capture_cancel();

    /* a clipped input: the measured signal is the input, so its full scale is the take's, as the return is for a
       cabinet. The target take and the source take are each refused. */
    const struct guit_opts tc = { guit_target_h, GUIT_TAPS, 0, 0, 71, 2.5f };
    const struct guit_opts s72 = { guit_source_h, GUIT_TAPS, 0, 0, 72, 0.05f };
    guit_session(&tc, &s72, &info);
    CHECK(info.phase == CAP_FAIL && info.clipped && !info.silent,
          "a clipped target take is refused as clipped (phase %d)", info.phase);
    CHECK(info.take == 0, "the clipped take was the target (take %d)", info.take);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "a clipped take has no FIR");
    capture_cancel();

    const struct guit_opts t73 = { guit_target_h, GUIT_TAPS, 0, 0, 73, 0.05f };
    const struct guit_opts sc = { guit_source_h, GUIT_TAPS, 0, 0, 74, 2.5f };
    guit_session(&t73, &sc, &info);
    CHECK(info.phase == CAP_FAIL && info.clipped && info.take == 1,
          "a clipped source take is refused as clipped (phase %d, take %d)", info.phase, info.take);
    CHECK(capture_result_fir(fir, 512, &level) != 0, "the clipped source's take has no FIR");
    capture_cancel();
}

void test_capture_flow(void)
{
    struct capture_info info;
    int peak = -1, owned = 1;
#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    looper_init();                              /* an empty scratch owner for the first capture */
#endif

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a CAB capture");
    run_take(0.5f, &info);
    CHECK(info.phase == CAP_READY && !info.clipped, "a clean take is ready (phase %d)", info.phase);
    CHECK(info.progress == 100, "a finished take reports 100%%, got %u", info.progress);
    CHECK(capture_result_ir(ir, 1024, &peak) == 0, "the CAB result is an IR");
    CHECK(abs(peak - DELAY) <= 1, "transport alignment: the direct sound is at 12 samples, got %d", peak);
    CHECK(peak >= 0 && peak < 1024 && fabsf(ir[peak] - 0.5f) < 0.02f,
          "the IR keeps the system's 0.5 gain, got %.5f at %d", peak >= 0 && peak < 1024 ? ir[peak] : 0.0f,
          peak);
    capture_cancel();
    capture_get(&info);
    CHECK(info.phase == CAP_IDLE, "cancel restores the idle state");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "an idle session has no result");

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin the clipping capture");
    run_take(4.0f, &info);
    CHECK(info.phase == CAP_FAIL && info.clipped, "a return over full scale fails and is marked clipped");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "a clipped take has no IR");
    capture_cancel();

    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin a take to stop manually");
    run_blocks(0.5f, &info, 8, &owned);         /* much less than the 0.5 s sweep */
    CHECK(info.phase == CAP_RUN, "the short take is still running");
    capture_stop();
    capture_get(&info);
    CHECK(info.phase == CAP_ANALYZE, "manual stop enters analysis");
    capture_poll();
    capture_get(&info);
    CHECK(info.phase == CAP_FAIL, "a take shorter than the sweep is refused");
    CHECK(capture_result_ir(ir, 1024, &peak) != 0, "the short take has no IR");
    capture_cancel();

#ifdef WAVEOD_ENABLE_LOOPER_DRUM
    /* A stopped recording still owns its samples: capture must not silently erase it. */
    float io[2 * FRAMES] = { 0 };
    struct looper_status ls;
    looper_command(LOOP_CMD_REC);
    looper_block(io, FRAMES);
    looper_process(io, FRAMES, LOOP_PRE);
    looper_command(LOOP_CMD_STOP);
    looper_block(io, FRAMES);
    looper_status(&ls);
    CHECK(ls.state == LOOP_STOPPED && ls.len != 0, "test fixture: the looper holds a stopped recording");
    CHECK(capture_begin(CAP_CAB, -1) != 0, "capture refuses to overwrite a recorded loop");
    capture_cancel();
    looper_command(LOOP_CMD_CLEAR);
    looper_block(io, FRAMES);

    /* The scratch stays leased for the whole session, so a later footswitch/command cannot start the looper. */
    CHECK(capture_begin(CAP_CAB, -1) == 0, "begin with an empty looper");
    looper_command(LOOP_CMD_REC);
    looper_block(io, FRAMES);
    looper_status(&ls);
    CHECK(ls.state == LOOP_EMPTY && ls.len == 0, "the looper cannot start while capture owns its scratch");
    capture_cancel();
    looper_command(LOOP_CMD_CLEAR);
    looper_block(io, FRAMES);
#endif

    test_ir_slot();
    test_ir2k_slot();
    test_calibration();
    test_eq_take();
    test_eq_amp();
    test_guit_two_takes();
    test_guit_gates();
}
