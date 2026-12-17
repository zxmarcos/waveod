/*
 * The tone capture block (engine/tonecap_block.c, docs/blocks.md): a TCAP record (fw/tcap_format.h) as a Clone
 * item's engine. A 512-tap FIR and the Clone entry's five knobs remapped (Gain = MIX, Volume = LEVEL, Bass = LOW,
 * Middle = MID, Treble = HIGH). Host only: no firmware fixture (the record is built here); the chain test at the end
 * needs one (test_main runs it with the firmware's library).
 */
#include "engine/blocks.h"
#include "engine/cabir.h"
#include "engine/chain.h"
#include "fw/catalog.h"
#include "fw/flash_map.h"
#include "fw/ir_fs.h"
#include "fw/ir_store.h"
#include "fw/preset_format.h"
#include "fw/tcap_format.h"
#include "fw/tcap_store.h"
#include "host/host.h"
#include "model/rig.h"
#include "nam/a2.h"
#include "nam/capture.h"
#include "sdk/wvfx.h"
#include "test.h"
#include <math.h>
#include <string.h>

extern const struct wvfx_desc tonecap_block;    /* engine/tonecap_block.c */
extern const struct wvfx_desc nam_block;        /* engine/nam_block.c */

#define FRAMES 64
#define NSEC   1024                              /* the FIR test's signal: 16 blocks */

static int32_t blob_raw[IRFS_CLONE_DATA / 4];   /* a Clone slot, as the chain hands it (4-byte aligned) */
static uint8_t *const blob = (uint8_t *)blob_raw;
static float state[2048];                        /* 8 KB, more than the block's state, 4-byte aligned */

/* the record in `blob`: this header and these taps, its CRC */
static void make_tcap(const int16_t *taps)
{
    struct tcap_header h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, TCAP_MAGIC, 4);
    h.version = TCAP_VERSION;
    h.mode = TCAP_AMP;
    h.taps_log2 = TCAP_TAPS_LOG2;
    h.sample_rate = 44100;
    memcpy(h.name, "Test amp", 8);
    memset(blob, 0, IRFS_CLONE_DATA);
    memcpy(blob, &h, sizeof h);
    memcpy(blob + TCAP_HEADER_SIZE, taps, TCAP_TAP_BYTES);
    struct tcap_header *p = (struct tcap_header *)(void *)blob;
    p->crc32 = tcap_crc(p, (const int16_t *)(const void *)(blob + TCAP_HEADER_SIZE));
}

static void knobs_of(float *k, float gain, float volume, float bass, float middle, float treble)
{
    for (int i = 0; i < WVFX_KNOBS; i++)
        k[i] = 50.0f;
    k[0] = gain, k[1] = volume, k[2] = bass, k[3] = middle, k[4] = treble;
}

static int init_block(const struct wvfx_desc *d, uint32_t size, const float *k)
{
    struct wvfx_env env = { WVFX_ABI, 44100.0f, FRAMES, 0, 0, blob, size };
    return d->init(state, 0, &env, k);
}

static void run(const struct wvfx_desc *d, float *io, const float *k)
{
    struct wvfx_io b = { io, io, 0, 0, k, 500, FRAMES, 1, 0 };
    d->process(state, &b);
}

/* the block against the direct convolution in double, over NSEC frames */
static void test_fir(void)
{
    static int16_t taps[TCAP_TAPS];
    static float in[NSEC], io[2 * NSEC];
    static double ref[NSEC];
    float k[WVFX_KNOBS];
    for (int i = 0; i < TCAP_TAPS; i++)          /* every tap carries something, of both signs */
        taps[i] = (int16_t)((i & 1 ? -1 : 1) * (3000 / (1 + i / 8)));
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    CHECK(d && d->id == WVFX_ID(WVFX_CLONE, 1) && d->menu == WVFX_CLONE && (d->flags & WVFX_ENGINE) &&
          d->nparams == 0 && !strcmp(d->name, "Tone Capture"), "a TCAP record runs on the tone capture block");
    if (!d)
        return;
    CHECK(d->state_size > 2 * TCAP_TAPS * sizeof(float) && d->state_size <= sizeof state &&
          d->buffer_size == 0, "its state: the taps and the delay line in the pool, no buffer");
    knobs_of(k, 100, 50, 50, 50, 50);            /* the clone alone, 0 dB, no tone */
    CHECK(init_block(d, IRFS_CLONE_DATA, k) == 0, "the capture loads");
    for (int n = 0; n < NSEC; n++) {
        in[n] = 0.1f * sinf(2.0f * (float)M_PI * 220.0f * n / 44100.0f) +
                0.05f * sinf(2.0f * (float)M_PI * 3170.0f * n / 44100.0f);
        io[2 * n] = in[n];
        io[2 * n + 1] = 0.5f * in[n];           /* the mono sum is 0.75 in */
    }
    for (int n = 0; n < NSEC; n += FRAMES)
        run(d, io + 2 * n, k);
    for (int n = 0; n < NSEC; n++) {
        double acc = 0.0;
        for (int i = 0; i < TCAP_TAPS && i <= n; i++)
            acc += (double)taps[i] / 32768.0 * (double)in[n - i];
        ref[n] = acc * 0.75;
    }
    double err = 0.0;
    for (int n = 0; n < NSEC; n++) {
        double e = fabs((double)io[2 * n] - ref[n]);
        if (fabs((double)io[2 * n + 1] - ref[n]) > e)
            e = fabs((double)io[2 * n + 1] - ref[n]);
        if (e > err)
            err = e;
    }
    CHECK(err < 1e-4, "512 taps against the direct convolution in double: %.2e at most", err);
}

/* a damaged or short record does not run: the slot passes the signal (the chain's init failure) */
static void test_refused(void)
{
    static int16_t taps[TCAP_TAPS];
    float k[WVFX_KNOBS];
    taps[0] = 2000;
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    if (!d)
        return;
    knobs_of(k, 100, 50, 50, 50, 50);
    blob[TCAP_HEADER_SIZE + 3] ^= 1;            /* a tap changed */
    CHECK(init_block(d, IRFS_CLONE_DATA, k) != 0, "a broken CRC does not run");
    blob[TCAP_HEADER_SIZE + 3] ^= 1;
    CHECK(init_block(d, IRFS_CLONE_DATA, k) == 0, "the record as stored does");
    CHECK(init_block(d, TCAP_RECORD_SIZE, k) == 0, "the record and nothing more is enough");
    CHECK(init_block(d, TCAP_RECORD_SIZE - 1, k) != 0, "half a tap short: refused");
    CHECK(init_block(d, TCAP_HEADER_SIZE, k) != 0, "the header alone: refused");
    struct wvfx_env env = { WVFX_ABI, 44100.0f, FRAMES, 0, 0, 0, 0 };
    CHECK(d->init(state, 0, &env, k) != 0, "no data: refused");
    blob[4] = 2;                                /* another version */
    CHECK(init_block(d, IRFS_CLONE_DATA, k) != 0, "another version: refused");
    blob[4] = TCAP_VERSION;
    blob[6] = 8;                                /* another tap count */
    CHECK(init_block(d, IRFS_CLONE_DATA, k) != 0, "another tap count: refused");
}

/* blocks_clone_engine: a TCAP record, a NAM capture, anything else */
static void test_engine(void)
{
    static int16_t taps[TCAP_TAPS];
    taps[0] = 1;
    make_tcap(taps);
    CHECK(blocks_clone_engine(blob, IRFS_CLONE_DATA) == &tonecap_block, "the TCAP record: the tone capture block");
    CHECK(!blocks_clone_engine(blob, TCAP_RECORD_SIZE - 1), "short of a record: no engine");
    blob[0] = 'X';
    CHECK(!blocks_clone_engine(blob, IRFS_CLONE_DATA), "other data: the original's Clone module");
    make_tcap(taps);

    static uint8_t nam[NAM_CAPTURE_BYTES];
    memset(nam, 0, sizeof nam);
    struct nam_capture h = {0};
    h.magic = NAM_CAPTURE_MAGIC;
    h.version = NAM_CAPTURE_VERSION;
    h.nweights = A2_NUM_WEIGHTS;
    memcpy(nam, &h, sizeof h);
    CHECK(blocks_clone_engine(nam, sizeof nam) == &nam_block, "a NAM capture: the NAM block, as before");
    static const uint8_t junk[64] = {1, 2, 3, 4};
    CHECK(!blocks_clone_engine(junk, sizeof junk), "neither: no engine");
}

/* MIX and LEVEL move over one block, not at once: from the dry signal to the capture, frame by frame */
static void test_ramp(void)
{
    static int16_t taps[TCAP_TAPS];
    float k[WVFX_KNOBS], io[2 * FRAMES];
    memset(taps, 0, sizeof taps);
    taps[0] = taps[1] = taps[2] = 16384;        /* 0.5 each: the clone of a steady input is 1.5 x the dry */
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    if (!d)
        return;
    knobs_of(k, 0, 50, 50, 50, 50);             /* MIX 0: the dry signal */
    if (init_block(d, IRFS_CLONE_DATA, k) != 0)
        return;
    for (int f = 0; f < FRAMES; f++)
        io[2 * f] = io[2 * f + 1] = 0.4f;
    run(d, io, k);
    CHECK(fabsf(io[2 * FRAMES - 1] - 0.4f) < 1e-6f, "MIX 0: the dry signal (%g)", io[2 * FRAMES - 1]);

    const float dry = 0.4f, clone = 0.6f, inv = 1.0f / (float)FRAMES;
    knobs_of(k, 100, 50, 50, 50, 50);           /* MIX 100: the capture alone */
    for (int f = 0; f < FRAMES; f++)
        io[2 * f] = io[2 * f + 1] = dry;
    run(d, io, k);
    float prev = -1.0f;
    int mono = 1, exact = 1;
    for (int f = 0; f < FRAMES; f++) {
        const float mix = (float)(f + 1) * inv;  /* mix += (1 - 0) / 64, before the frame */
        mono &= io[2 * f] > prev;                /* towards the louder clone, never back */
        exact &= fabsf(io[2 * f] - (clone * mix + dry * (1.0f - mix))) < 1e-6f;
        prev = io[2 * f];
    }
    CHECK(mono, "the mix ramps monotonically over the block");
    CHECK(exact, "one 64-frame block: mix (f + 1) / 64, the blend at every frame");
    CHECK(fabsf(io[2 * FRAMES - 1] - clone) < 1e-6f, "it reaches the capture at the block's end (%g)",
          io[2 * FRAMES - 1]);

    for (int f = 0; f < FRAMES; f++)            /* the next block is at the target: no second ramp */
        io[2 * f] = io[2 * f + 1] = dry;
    run(d, io, k);
    CHECK(fabsf(io[0] - clone) < 1e-6f && fabsf(io[2 * FRAMES - 1] - clone) < 1e-6f,
          "the block after it: the capture from the first frame (%g %g)", io[0], io[2 * FRAMES - 1]);

    /* LEVEL ramps the same way: 0 dB to +12 dB */
    knobs_of(k, 100, 50, 50, 50, 50);
    if (init_block(d, IRFS_CLONE_DATA, k) != 0)
        return;
    for (int f = 0; f < FRAMES; f++)            /* a block at 0 dB to fill the FIR's line */
        io[2 * f] = io[2 * f + 1] = dry;
    run(d, io, k);
    knobs_of(k, 100, 100, 50, 50, 50);
    for (int f = 0; f < FRAMES; f++)
        io[2 * f] = io[2 * f + 1] = dry;
    run(d, io, k);
    const float target = wvfx_db(12.0f);         /* what the block's own 10^(db/20) is, not the test's approximation */
    int level_exact = 1, level_mono = 1;
    prev = -1.0f;
    for (int f = 0; f < FRAMES; f++) {
        const float lev = 1.0f + (target - 1.0f) * (float)(f + 1) * inv;
        level_exact &= fabsf(io[2 * f] - clone * lev) < 1e-5f;
        level_mono &= io[2 * f] > prev;
        prev = io[2 * f];
    }
    CHECK(level_exact, "the level ramps 0 dB to +12 dB over the block");
    CHECK(level_mono && fabsf(io[2 * FRAMES - 1] - clone * target) < 1e-5f,
          "and reaches +12 dB at the end (%g, want %g)", io[2 * FRAMES - 1], clone * target);
}

/* MIX, LEVEL and the three bands, on a capture of 0.5 (the clone is half the dry signal) */
static void test_knobs(void)
{
    static int16_t taps[TCAP_TAPS];
    float k[WVFX_KNOBS];
    float io[2 * FRAMES];
    taps[0] = 16384;                            /* 0.5: the clone alone is half the input */
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    if (!d)
        return;
    static const struct { float gain, volume, want; const char *what; } cases[] = {
        { 0.0f, 50.0f, 0.4f, "MIX 0: the dry signal" },
        { 50.0f, 50.0f, 0.3f, "MIX 50: half way" },
        { 100.0f, 50.0f, 0.2f, "MIX 100: the clone alone" },
        { 100.0f, 100.0f, 0.2f * 3.981f, "LEVEL 100: +12 dB" },
        { 100.0f, 0.0f, 0.2f * 0.0631f, "LEVEL 0: -24 dB" },
        { 100.0f, 75.0f, 0.2f * 1.995f, "LEVEL 75: +6 dB" },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        knobs_of(k, cases[i].gain, cases[i].volume, 50, 50, 50);
        if (init_block(d, IRFS_CLONE_DATA, k) != 0)
            return;
        for (int f = 0; f < FRAMES; f++)        /* a steady input (process is in place) */
            io[2 * f] = io[2 * f + 1] = 0.4f;
        run(d, io, k);
        CHECK(fabsf(io[2 * FRAMES - 1] - cases[i].want) < 1e-3f * fabsf(cases[i].want) + 1e-6f,
              "%s: %g (want %g)", cases[i].what, io[2 * FRAMES - 1], cases[i].want);
    }
}

/* 36 blocks of a steady sine through the state as it is: the RMS gain, measured over the last 16 (1024 samples),
   against the 0.25 / sqrt(2) of the input. The bands settle in the first 20. */
static double run_sine(const struct wvfx_desc *d, const float *k, double hz)
{
    double sum = 0.0;
    for (int b = 0; b < 36; b++) {
        float io[2 * FRAMES];
        for (int f = 0; f < FRAMES; f++) {
            float v = 0.25f * sinf((float)(2.0 * M_PI * hz * (b * FRAMES + f) / 44100.0));
            io[2 * f] = io[2 * f + 1] = v;
        }
        run(d, io, k);
        if (b >= 20)
            for (int f = 0; f < FRAMES; f++)
                sum += (double)io[2 * f] * io[2 * f];
    }
    return sqrt(sum / (16.0 * FRAMES)) / (0.25 / sqrt(2.0));
}

/* the RMS gain of a steady sine through a capture of one (an impulse), for these three knobs */
static double band_gain(float bass, float middle, float treble, double hz)
{
    static int16_t taps[TCAP_TAPS];
    float k[WVFX_KNOBS];
    memset(taps, 0, sizeof taps);
    taps[0] = 32767;                            /* an impulse: the clone is the dry signal */
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    if (!d)
        return 0.0;
    knobs_of(k, 100, 50, bass, middle, treble);
    if (init_block(d, IRFS_CLONE_DATA, k) != 0)
        return 0.0;
    return run_sine(d, k, hz);
}

static void test_tone(void)
{
    const double low = 44100.0 * 1.0 / 1024.0, mid = 44100.0 * 16.0 / 1024.0, high = 44100.0 * 200.0 / 1024.0;
    double b = band_gain(100, 50, 50, low), m = band_gain(50, 100, 50, mid), t = band_gain(50, 50, 100, high);
    double bn = band_gain(50, 50, 50, low), mn = band_gain(50, 50, 50, mid), tn = band_gain(50, 50, 50, high);
    CHECK(bn > 0.999 && bn < 1.001 && mn > 0.999 && mn < 1.001 && tn > 0.999 && tn < 1.001,
          "the knobs at 50: unity (%.4f %.4f %.4f)", bn, mn, tn);
    CHECK(b > 2.0, "Bass up lifts the lows: %.2f", b);
    CHECK(m > 1.6, "Middle up lifts the mids: %.2f", m);
    CHECK(t > 2.0, "Treble up lifts the highs: %.2f", t);
    CHECK(band_gain(100, 50, 50, high) < 1.2, "and leaves the highs: %.2f", band_gain(100, 50, 50, high));
    CHECK(band_gain(50, 50, 100, low) < 1.2, "Treble leaves the lows: %.2f", band_gain(50, 50, 100, low));
    CHECK(band_gain(50, 50, 100, mid) < 1.2, "and the mids: %.2f", band_gain(50, 50, 100, mid));
    CHECK(band_gain(50, 100, 50, low) < 1.2 && band_gain(50, 100, 50, high) < 1.2,
          "Middle leaves the lows and highs: %.2f %.2f", band_gain(50, 100, 50, low), band_gain(50, 100, 50, high));
}

/* poll designs the three tone bands for the main loop (mix and level are the block's own), and says when it did */
static void test_poll(void)
{
    static int16_t taps[TCAP_TAPS];
    float k[WVFX_KNOBS];
    memset(taps, 0, sizeof taps);
    taps[0] = 32767;                            /* an impulse: the clone is the dry signal */
    make_tcap(taps);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IRFS_CLONE_DATA);
    if (!d || !d->poll)
        return;
    knobs_of(k, 100, 50, 50, 50, 50);
    if (init_block(d, IRFS_CLONE_DATA, k) != 0)
        return;
    CHECK(d->poll(state, k) == 0, "poll: the knobs the block was initialised with change nothing");
    k[0] = 30.0f, k[1] = 70.0f;                 /* MIX and LEVEL: not the poll's */
    CHECK(d->poll(state, k) == 0, "mix and level are not the poll's");
    CHECK(d->poll(state, k) == 0, "and it stays quiet");
    k[0] = 100.0f, k[1] = 50.0f;                /* back to the capture alone, at 0 dB */
    k[2] = 100.0f;                              /* Bass: the LOW band */
    CHECK(d->poll(state, k) == 1, "a tone knob: designed in the poll");
    CHECK(d->poll(state, k) == 0, "only once");
    const double low = 44100.0 * 1.0 / 1024.0;
    double g = run_sine(d, k, low);
    CHECK(g > 2.0, "and the lows are lifted by the poll's design: %.2f", g);
    k[2] = 50.0f;
    CHECK(d->poll(state, k) == 1, "back to 0 dB");
    g = run_sine(d, k, low);
    CHECK(g > 0.99 && g < 1.01, "the band is bypassed and has started from rest: %.4f", g);
    k[4] = 100.0f;                              /* Treble: the HIGH band */
    CHECK(d->poll(state, k) == 1, "and the high shelf");
    CHECK(run_sine(d, k, 44100.0 * 200.0 / 1024.0) > 2.0, "the highs are lifted by it");
}

void test_tonecap(void)
{
    test_fir();
    test_refused();
    test_engine();
    test_knobs();
    test_ramp();
    test_tone();
    test_poll();
}

/* From the bank to the chain: the catalog's Clone item of a bank slot picks the tone capture block, and a preset
   that names it gets that block in its chain slot (fw/catalog.c catalog_item, engine/chain.c load_slot). test_main
   runs it with the firmware's library, which catalog_open needs. */
void test_tonecap_chain(void)
{
    static int16_t taps[TCAP_TAPS];
    for (int i = 0; i < TCAP_TAPS; i++)
        taps[i] = (int16_t)((i & 1 ? -1 : 1) * (3000 / (1 + i / 8)));
    const int bank = 3;                             /* bank slot 4: Clone item 24 */
    memset(host_flash_image() + FLASH_TCAP, 0xff, FLASH_TCAP_SIZE);
    tcap_open();
    struct tcap_header h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, TCAP_MAGIC, 4);
    h.version = TCAP_VERSION;
    h.mode = TCAP_STOMP;
    h.taps_log2 = TCAP_TAPS_LOG2;
    h.sample_rate = 44100;
    memcpy(h.name, "Chain amp", 10);
    h.crc32 = tcap_crc(&h, taps);
    CHECK(tcap_put(bank, &h, taps) == 0, "a capture in tone capture slot %d", bank + 1);

    static struct catalog cat;
    if (catalog_open(&cat) != 0) {
        CHECK(0, "catalog_open");
        return;
    }
    const int index = IR_CLONE_SLOTS + bank;
    struct catalog_item it;
    CHECK(catalog_item(&cat, MENU_CLONE, index, &it) == 0, "Clone item %d", index + 1);
    CHECK(it.id == IR_TCAP_ID(bank) && it.block == &tonecap_block && it.nparams == 5,
          "the bank slot's item runs on the tone capture block, with the entry's five knobs");
    CHECK(catalog_clone_kind(&cat, index) == CLONE_TCAP, "the catalog calls the slot a tone capture");

    static struct preset p;
    preset_clear(&p, "TCAP CHAIN");
    p.slot[0].on = 1;
    p.slot[0].menu = MENU_CLONE;
    p.slot[0].index = (int16_t)index;
    p.slot[0].id = IR_TCAP_ID(bank);
    p.order[0] = 0;
    p.count = 1;
    static struct chain ch;
    memset(&ch, 0, sizeof ch);
    CHECK(chain_build(&ch, &cat, &p, 120) == 0 && ch.slot[0].block == &tonecap_block,
          "a preset that names the slot puts the capture's block in the chain");
    CHECK(ch.slot[0].index == index && ch.slot[0].id == IR_TCAP_ID(bank),
          "on the catalog item the preset names (index %d, id %#x)", ch.slot[0].index, (unsigned)ch.slot[0].id);

    /* the virtual mic (its cuts and MIC B) is the Cab / User IR engine's: a capture or a NAM has none */
    static struct rig rg;
    CHECK(rig_init(&rg, RIG_AVOID_NONE) == 0, "a rig for the mic check");
    int cap_slot = rig_insert(&rg, 0, MENU_CLONE, index) == 0 ? rg.preset.order[0] : -1;
    CHECK(cap_slot >= 0 && rig_mic_first(&rg, cap_slot) < 0, "the tone capture's block has no virtual mic");
    int was = cabir_in_use();
    cabir_set_in_use(1);
    if (catalog_count(&rg.cat, MENU_CAB) > 0) {
        while (rg.preset.count > 0)             /* the loaded preset may hold every place */
            rig_remove(&rg, 0);
        int cab_slot = rig_insert(&rg, 0, MENU_CAB, 0) == 0 ? rg.preset.order[0] : -1;
        CHECK(cab_slot >= 0 && rig_mic_first(&rg, cab_slot) >= 0, "a Cab item keeps its virtual mic");
    }
    cabir_set_in_use(was);

    /* deleted: the id resolves as missing and the chain slot passes the signal, with no block of waveod's */
    CHECK(tcap_delete(bank) == 0, "the capture is deleted");
    int menu = MENU_CLONE, missing = -1;
    CHECK(catalog_resolve(&cat, &menu, IR_TCAP_ID(bank), &missing) == RESOLVE_MISSING && missing == CATALOG_MISSING,
          "the deleted slot's id resolves as missing");
    CHECK(catalog_item(&cat, MENU_CLONE, index, &it) == 0 && !it.block, "and its item has no block to run");
    p.slot[0].index = CATALOG_MISSING;
    memset(&ch, 0, sizeof ch);
    CHECK(chain_build(&ch, &cat, &p, 120) == 0 && !ch.slot[0].block && ch.slot[0].status == MODULE_MISSING,
          "a preset that held it keeps the slot, missing");

    /* an original Clone slot is not the bank: the original's module, as before */
    CHECK(catalog_item(&cat, MENU_CLONE, 0, &it) == 0 && it.block != &tonecap_block,
          "Clone item 1 stays on the original's Clone module");

    /* a NAM capture in a file system Clone slot: the NAM block, not the capture's */
    static uint8_t nam[NAM_CAPTURE_BYTES];
    struct nam_capture nh;
    memset(&nh, 0, sizeof nh);
    nh.magic = NAM_CAPTURE_MAGIC;
    nh.version = NAM_CAPTURE_VERSION;
    nh.nweights = A2_NUM_WEIGHTS;
    nh.sample_rate = 44100.0f;
    memcpy(nam, &nh, sizeof nh);
    memset(host_flash_image() + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    irfs_mount();
    CHECK(irfs_write(IRFS_CLONE, 5, "NAM one", nam, sizeof nam) == 0, "a NAM capture in Clone slot 6");
    CHECK(catalog_item(&cat, MENU_CLONE, 5, &it) == 0 && it.block == &nam_block,
          "the NAM slot's item runs on the NAM block");
    preset_clear(&p, "NAM CHAIN");
    p.slot[0].on = 1;
    p.slot[0].menu = MENU_CLONE;
    p.slot[0].index = 5;
    p.slot[0].id = IR_CLONE_ID(5);
    p.order[0] = 0;
    p.count = 1;
    memset(&ch, 0, sizeof ch);
    CHECK(chain_build(&ch, &cat, &p, 120) == 0 && ch.slot[0].block == &nam_block,
          "and its preset runs the NAM block, not the capture's");
}
