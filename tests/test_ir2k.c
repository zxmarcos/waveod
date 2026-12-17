/* The 2048-tap IR in a Clone slot (fw/ir2k_format.h) and the block that plays it (engine/ir2k_block.c): the
   format's header (and the words the original's Clone module reads as its IR lengths, left zero), the block against
   a direct convolution in double, the records it refuses, and the catalog's view of a Clone slot (catalog_clone_kind,
   blocks_clone_engine, the item's name and its two cut parameters). Host only: the record is built here. */
#include "engine/blocks.h"
#include "fw/bytes.h"
#include "fw/catalog.h"
#include "fw/flash_map.h"
#include "fw/ir2k_format.h"
#include "fw/ir_fs.h"
#include "nam/a2.h"
#include "nam/capture.h"
#include "model/rig.h"
#include "sdk/wvfx.h"
#include "host/host.h"
#include "test.h"
#include <math.h>
#include <string.h>

extern const struct wvfx_desc ir2k_block;       /* engine/ir2k_block.c */

#define FRAMES 64
#define NSEC   4096                             /* the FIR test's signal: 64 blocks, past all 2048 taps */

static uint8_t blob[0x2000] __attribute__((aligned(8)));   /* a Clone slot, as the chain hands it */
static uint8_t state[40 * 1024] __attribute__((aligned(8))); /* more than the block's state */

static uint32_t rng = 7;
static float rnd(void)
{
    rng = rng * 1664525u + 1013904223u;
    return (float)((double)(rng >> 8) / 16777216.0 * 2.0 - 1.0);
}

static int32_t q24(float v)
{
    long q = lrintf(v * 8388608.0f);
    return (int32_t)(q > 0x7fffff ? 0x7fffff : q < -0x800000 ? -0x800000 : q);
}

/* the record in `blob`: the 2048 taps normalised to a 0.95 peak, the header and the CRC */
static void make_ir2k(const float *ir)
{
    float peak = 0.0f;
    for (int i = 0; i < IR2K_TAPS; i++)
        if (fabsf(ir[i]) > peak)
            peak = fabsf(ir[i]);
    float scale = peak > 1e-6f ? 0.95f / peak : 1.0f;
    memset(blob, 0, sizeof blob);
    struct ir2k_header *h = (struct ir2k_header *)(void *)blob;
    memcpy(h->magic, IR2K_MAGIC, 4);
    h->version = IR2K_VERSION;
    h->taps = IR2K_TAPS;
    h->sample_rate = IR2K_RATE;
    memcpy(h->name, "Test 2k", 7);
    h->peak = 8;
    uint8_t *taps = blob + IR2K_HEADER;
    for (int i = 0; i < IR2K_TAPS; i++) {
        int32_t q = q24(ir[i] * scale);
        taps[3 * i] = (uint8_t)q;
        taps[3 * i + 1] = (uint8_t)((uint32_t)q >> 8);
        taps[3 * i + 2] = (uint8_t)((uint32_t)q >> 16);
    }
    h->crc32 = ir2k_crc(h);
}

/* the record's taps as the block decodes them */
static float tap_at(int i)
{
    const uint8_t *q = blob + IR2K_HEADER + 3 * i;
    uint32_t u = (uint32_t)q[0] | (uint32_t)q[1] << 8 | (uint32_t)q[2] << 16;
    return (float)((int32_t)(u << 8) >> 8) * (1.0f / 8388608.0f);
}

static int init_block(const struct wvfx_desc *d, uint32_t size, const float *k)
{
    struct wvfx_env env = { WVFX_ABI, (float)IR2K_RATE, FRAMES, 0, 0, blob, size };
    return d->init(state, 0, &env, k);
}

/* The format: what the record is and what it leaves zero for the original's Clone module. */
static void test_format(void)
{
    static float ir[IR2K_TAPS];
    memset(ir, 0, sizeof ir);
    ir[0] = 0.9f, ir[1] = -0.4f, ir[IR2K_TAPS - 1] = 0.1f;
    make_ir2k(ir);
    struct ir2k_header *h = (struct ir2k_header *)(void *)blob;
    CHECK(sizeof(struct ir2k_header) == 0x88 && IR2K_HEADER == 0x88, "the header is 0x88 bytes");
    CHECK(IR2K_TAPS == 2048 && IR2K_TAPS * 10000 / IR2K_RATE == 464 && IR2K_RATE == 44100,
          "2048 taps at 44.1 kHz: 46 ms");
    CHECK(IR2K_BYTES == 0x88 + 3 * 2048 && IR2K_BYTES == 6280, "the record is 6280 bytes (%u)", (unsigned)IR2K_BYTES);
    CHECK(IR2K_BYTES <= IRFS_CLONE_DATA, "it fits one Clone slot (%u of %u)", (unsigned)IR2K_BYTES,
          (unsigned)IRFS_CLONE_DATA);
    CHECK(memcmp(h->magic, "IR2K", 4) == 0 && h->version == IR2K_VERSION && h->taps == IR2K_TAPS &&
          h->sample_rate == 44100 && h->peak == 8, "the header's fields (%.4s, %u, %u, %u, %d)", h->magic,
          h->version, h->taps, (unsigned)h->sample_rate, h->peak);
    /* the words the original's Clone module reads as its IR lengths (the NAM capture's pattern): zero, so the stock
       firmware finds no IR in the slot and passes the signal */
    int zero = 1;
    for (int i = 0x28; i < 0x88; i++)
        if (blob[i] != 0)
            zero = 0;
    CHECK(zero, "the header's pad (0x28..0x87, the words at +0x7c and +0x84 among them) is zero");
    CHECK(rd32(blob + 0x7c) == 0 && rd32(blob + 0x84) == 0, "the original's two IR lengths read 0 (%08x, %08x)",
          (unsigned)rd32(blob + 0x7c), (unsigned)rd32(blob + 0x84));
    CHECK(ir2k_is(blob, IR2K_BYTES) && ir2k_valid(blob, IR2K_BYTES), "the record is an IR2K with a good CRC");
    CHECK(!ir2k_is(blob, IR2K_BYTES - 1), "a byte short: not a record");
    CHECK(fabsf(tap_at(0) - 0.95f) < 1e-6f && fabsf(tap_at(1) + 0.4f * 0.95f / 0.9f) < 1e-6f,
          "the taps are quantised at 2^-23 with the peak normalised to 0.95 (%.6f, %.6f)", tap_at(0), tap_at(1));
}

/* the expected output: the IR in double, then level and the biquads computed like the engine (engine/cabir.c's
   law, single precision) */
static void reference(const float *x, int n, float volume, float low_hz, float high_hz, double *out)
{
    float w = low_hz * 1.4247585e-4f, cs = cosf(w), al = sinf(w) * 0.70721358f;
    float lo[6] = { (cs + 1.0f) * 0.5f, -(cs + 1.0f), (cs + 1.0f) * 0.5f, al + 1.0f, cs * -2.0f, 1.0f - al };
    w = high_hz * 1.4247585e-4f, cs = cosf(w), al = sinf(w) * 0.70721358f;
    float hi[6] = { (1.0f - cs) * 0.5f, 1.0f - cs, (1.0f - cs) * 0.5f, al + 1.0f, cs * -2.0f, 1.0f - al };
    float ls[4] = { 0 }, hs[4] = { 0 };
    for (int i = 0; i < n; i++) {
        double acc = 0;
        for (int k = 0; k < IR2K_TAPS && k <= i; k++)
            acc += (double)tap_at(k) * x[i - k];
        float v = (float)acc * 0.27f * volume * 0.01f;
        float *bs[2] = { hs, ls }, *bc[2] = { hi, lo };
        for (int s = 0; s < 2; s++) {
            float *st = bs[s], *k = bc[s];
            float y = (k[0] * v + k[1] * st[0] + k[2] * st[1] - k[4] * st[2] - k[5] * st[3]) / k[3];
            st[1] = st[0], st[0] = v, st[3] = st[2], st[2] = y;
            v = y;
        }
        out[i] = v;
    }
}

/* The block against a direct convolution in double, at the entry's Volume and the cuts' defaults: 1e-4. */
static void test_convolution(void)
{
    static float ir[IR2K_TAPS], in[NSEC], io[2 * NSEC];
    static double ref[NSEC];
    float k[WVFX_KNOBS];
    for (int i = 0; i < IR2K_TAPS; i++)           /* a decaying, ringing cabinet: every tap carries something */
        ir[i] = 0.8f / (1.0f + (float)i * 0.02f) * sinf(0.07f * (float)i + 0.3f);
    ir[8] = 0.9f;                                 /* the direct sound, where the wizard puts it */
    make_ir2k(ir);
    const struct wvfx_desc *d = blocks_clone_engine(blob, IR2K_BYTES);
    CHECK(d == &ir2k_block, "an IR2K record runs on the IR 2k block");
    if (!d)
        return;
    CHECK(d->id == WVFX_ID(WVFX_CLONE, 2) && d->menu == WVFX_CLONE && (d->flags & WVFX_ENGINE) &&
          d->nparams == 2 && !strcmp(d->name, "IR 2k"), "the block's descriptor (%s, %d parameters)", d->name,
          (int)d->nparams);
    CHECK(d->state_size > 32 * 1024 && d->state_size < sizeof state && d->buffer_size == 0,
          "its state: the IR's and the input's spectra in the pool, no buffer (%u bytes)", (unsigned)d->state_size);
    for (int i = 0; i < WVFX_KNOBS; i++)
        k[i] = 50.0f;
    k[1] = 100.0f;                                /* Volume at the top: the level is 0.27 */
    k[5] = 1000.0f;                               /* a low cut near DC would show its own float rounding
                                                     (about -80 dB, as engine/cabir.c's test notes), not the
                                                     convolution's */
    k[6] = 9000.0f;
    if (init_block(d, IR2K_BYTES, k) != 0) {
        CHECK(0, "the record loads");
        return;
    }
    for (int n = 0; n < NSEC; n++) {
        in[n] = 0.1f * sinf(2.0f * (float)M_PI * 137.0f * (float)n / 44100.0f) + 0.05f * rnd();
        io[2 * n] = in[n];
        io[2 * n + 1] = 0.5f;                     /* the right input is not used */
    }
    for (int n = 0; n < NSEC; n += FRAMES) {
        struct wvfx_io b = { io + 2 * n, io + 2 * n, 0, 0, k, 500, FRAMES, 1, 0 };
        d->process(state, &b);
    }
    reference(in, NSEC, k[1], 1000.0f, 9000.0f, ref);
    double err = 0.0;
    float ioerr = 0.0f;
    for (int n = 0; n < NSEC; n++) {
        double e = fabs((double)io[2 * n] - ref[n]);
        if (fabs((double)io[2 * n + 1] - ref[n]) > e)
            e = fabs((double)io[2 * n + 1] - ref[n]);
        if (e > err)
            err = e;
        if (fabsf(io[2 * n] - io[2 * n + 1]) > ioerr)
            ioerr = fabsf(io[2 * n] - io[2 * n + 1]);
    }
    CHECK(err < 1e-4, "2048 taps against the direct convolution in double: %.2e at most", err);
    CHECK(ioerr == 0.0f, "the left input on both outputs, as the original's Cab module (%.2e)", ioerr);

    /* the cuts at their defaults (19 Hz and 20.001 kHz, nothing cut): the same convolution, within the low cut's
       own rounding at DC (the pole sits at 0.9995) rather than 1e-4 */
    float kd[WVFX_KNOBS];
    memcpy(kd, k, sizeof kd);
    kd[5] = 19.0f;
    kd[6] = 20001.0f;
    if (init_block(d, IR2K_BYTES, kd) == 0) {
        for (int n = 0; n < NSEC; n++) {
            io[2 * n] = in[n];
            io[2 * n + 1] = 0.5f;
        }
        for (int n = 0; n < NSEC; n += FRAMES) {
            struct wvfx_io b = { io + 2 * n, io + 2 * n, 0, 0, kd, 500, FRAMES, 1, 0 };
            d->process(state, &b);
        }
        reference(in, NSEC, kd[1], 19.0f, 20001.0f, ref);
        double sig = 0.0;
        err = 0.0;
        for (int n = 0; n < NSEC; n++) {
            double e = fabs((double)io[2 * n] - ref[n]);
            if (e > err)
                err = e;
            sig += ref[n] * ref[n];
        }
        double snr = 10.0 * log10(sig / (err > 0 ? err * err : 1e-300));
        CHECK(err < 1e-3 && snr > 90.0, "the default cuts: %.1f dB under the signal (%.2e at most)", snr, err);
    }
    /* a preset the original app wrote has 0 in the Clone slot's knobs 5 and 6 (it never set them): the block reads
       them as the parameters' defaults, so the IR plays as it is, not through a high cut at 0 Hz (silence) */
    float kz[WVFX_KNOBS];
    memcpy(kz, k, sizeof kz);
    kz[5] = 0.0f;
    kz[6] = 0.0f;
    if (init_block(d, IR2K_BYTES, kz) == 0) {
        for (int n = 0; n < NSEC; n++) {
            io[2 * n] = in[n];
            io[2 * n + 1] = 0.5f;
        }
        for (int n = 0; n < NSEC; n += FRAMES) {
            struct wvfx_io b = { io + 2 * n, io + 2 * n, 0, 0, kz, 500, FRAMES, 1, 0 };
            d->process(state, &b);
        }
        reference(in, NSEC, kz[1], 19.0f, 20001.0f, ref);
        double e2 = 0.0;
        for (int n = 0; n < NSEC; n++) {
            double e = fabs((double)io[2 * n] - ref[n]);
            if (e > e2)
                e2 = e;
        }
        CHECK(e2 < 1e-3 && fabsf(io[2 * (NSEC - 1)]) > 1e-3f,
              "0 in the two cut knobs plays the IR as it is (%.2e at most, %g at the end)", e2,
              io[2 * (NSEC - 1)]);
    }

    /* the block's own two cuts: a low cut at 800 Hz and a high cut at 2 kHz, against the same reference */
    float k2[WVFX_KNOBS];
    memcpy(k2, k, sizeof k2);
    k2[5] = 800.0f;
    k2[6] = 2000.0f;
    if (init_block(d, IR2K_BYTES, k2) == 0) {
        for (int n = 0; n < NSEC; n++) {
            io[2 * n] = in[n];
            io[2 * n + 1] = 0.5f;
        }
        for (int n = 0; n < NSEC; n += FRAMES) {
            struct wvfx_io b = { io + 2 * n, io + 2 * n, 0, 0, k2, 500, FRAMES, 1, 0 };
            d->process(state, &b);
        }
        reference(in, NSEC, k2[1], 800.0f, 2000.0f, ref);
        err = 0.0;
        for (int n = 0; n < NSEC; n++) {
            double e = fabs((double)io[2 * n] - ref[n]);
            if (e > err)
                err = e;
        }
        CHECK(err < 1e-4, "the block's low and high cut against the same reference: %.2e at most", err);
    }
}

/* A damaged record never plays a wrong cabinet: the block refuses it and the slot passes the signal. */
static void test_refused(void)
{
    static float ir[IR2K_TAPS];
    float k[WVFX_KNOBS];
    for (int i = 0; i < IR2K_TAPS; i++)
        ir[i] = (i & 1 ? -1.0f : 1.0f) / (1.0f + (float)i * 0.01f);
    make_ir2k(ir);
    const struct wvfx_desc *d = &ir2k_block;
    for (int i = 0; i < WVFX_KNOBS; i++)
        k[i] = 50.0f;
    CHECK(init_block(d, IR2K_BYTES, k) == 0, "the record as stored loads");
    blob[IR2K_HEADER + 3] ^= 1;                   /* a tap changed */
    CHECK(init_block(d, IR2K_BYTES, k) != 0, "a broken CRC does not run");
    CHECK(!ir2k_valid(blob, IR2K_BYTES), "nor does it pass ir2k_valid");
    blob[IR2K_HEADER + 3] ^= 1;
    CHECK(init_block(d, IR2K_BYTES - 1, k) != 0, "a byte short of the record: refused");
    CHECK(init_block(d, IR2K_HEADER, k) != 0, "the header alone: refused");
    struct wvfx_env env = { WVFX_ABI, (float)IR2K_RATE, FRAMES, 0, 0, 0, 0 };
    CHECK(d->init(state, 0, &env, k) != 0, "no data: refused");
    env.data = blob;
    env.data_size = IR2K_BYTES;
    env.rate = 48000.0f;
    CHECK(d->init(state, 0, &env, k) != 0, "another rate: refused");
    env.rate = (float)IR2K_RATE;
    env.max_frames = 32;                          /* the partitions are fixed at 64: the slot fails, not passes */
    CHECK(d->init(state, 0, &env, k) != 0, "32-frame blocks: refused at init");
    env.max_frames = FRAMES;
    blob[0] = 'X';
    CHECK(init_block(d, IR2K_BYTES, k) != 0, "another magic: refused");
    make_ir2k(ir);
    blob[4] = 2;
    CHECK(init_block(d, IR2K_BYTES, k) != 0, "another version: refused");
    blob[4] = IR2K_VERSION;
    put16le(blob + 6, 1024);                   /* 1024 taps: not this format */
    CHECK(init_block(d, IR2K_BYTES, k) != 0, "another tap count: refused");
}

/* blocks_clone_engine: an IR2K record, a tone capture, a NAM capture, anything else */
static void test_engine(void)
{
    static float ir[IR2K_TAPS];
    memset(ir, 0, sizeof ir);
    ir[0] = 0.5f;
    make_ir2k(ir);
    CHECK(blocks_clone_engine(blob, IR2K_BYTES) == &ir2k_block, "the IR2K record: the IR 2k block");
    CHECK(!blocks_clone_engine(blob, IR2K_BYTES - 1), "short of the record: no engine");
    blob[0] = 'X';
    CHECK(!blocks_clone_engine(blob, IR2K_BYTES), "other data: the original's Clone module");
    make_ir2k(ir);

    static uint8_t nam[NAM_CAPTURE_BYTES];
    memset(nam, 0, sizeof nam);
    struct nam_capture h = {0};
    h.magic = NAM_CAPTURE_MAGIC;
    h.version = NAM_CAPTURE_VERSION;
    h.nweights = A2_NUM_WEIGHTS;
    memcpy(nam, &h, sizeof h);
    CHECK(blocks_clone_engine(nam, sizeof nam) != &ir2k_block, "a NAM capture is not an IR2K");
    static const uint8_t junk[64] = { 'I', 'R', '2', 'K' };
    CHECK(!blocks_clone_engine(junk, sizeof junk), "neither: no engine");
}

/* A preset that picks the IR2K Clone item: its two cuts start at the parameters' defaults (19 Hz and 20.001 kHz,
   nothing cut), not at the zeros the original app leaves in a Clone slot's knobs 5 and 6 (model/rig.c). */
static void test_defaults(void)
{
    static struct rig r;
    static float ir[IR2K_TAPS];
    for (int i = 0; i < IR2K_TAPS; i++)
        ir[i] = (i & 1 ? -0.5f : 1.0f) / (1.0f + (float)i * 0.01f);
    make_ir2k(ir);
    memset(host_flash_image() + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    irfs_mount();
    CHECK(irfs_write(IRFS_CLONE, 4, "Room 2k", blob, IR2K_BYTES) == 0, "the IR2K record in Clone slot 5");
    CHECK(rig_init(&r, RIG_AVOID_NONE) == 0, "rig with the library");
    while (r.preset.count > 0)
        rig_remove(&r, 0);
    int slot = rig_insert(&r, 0, MENU_CLONE, 4);          /* the IR2K in Clone slot 5 */
    CHECK(slot >= 0, "the IR2K Clone item goes into the preset (slot %d)", slot);
    if (slot < 0)
        return;
    int lo = -1, hi = -1;
    struct rig_param p;
    for (int k = 0, n = rig_param_count(&r, slot); k < n; k++)
        if (rig_param(&r, slot, k, &p) == 0) {
            if (p.def.idx == 5)
                lo = k;
            if (p.def.idx == 6)
                hi = k;
        }
    struct rig_param l, h;
    CHECK(lo >= 0 && rig_param(&r, slot, lo, &l) == 0 && l.value == 19.0f, "Low Cut at its default 19 Hz (got %.0f)",
          lo < 0 ? -1.0f : l.value);
    CHECK(hi >= 0 && rig_param(&r, slot, hi, &h) == 0 && h.value == 20001.0f,
          "High Cut at its default 20.001 kHz (got %.0f)", hi < 0 ? -1.0f : h.value);
}

/* The catalog's view of a Clone slot holding an IR2K: the kind, the engine, the item's name and its 7 knobs. Needs
   the firmware's library. */
static void test_catalog(void)
{
    static float ir[IR2K_TAPS];
    for (int i = 0; i < IR2K_TAPS; i++)
        ir[i] = (i & 1 ? -0.5f : 1.0f) / (1.0f + (float)i * 0.01f);
    make_ir2k(ir);
    memset(host_flash_image() + FLASH_CLONE_FS, 0xff, FLASH_CLONE_FS_SIZE);
    irfs_mount();
    CHECK(irfs_write(IRFS_CLONE, 4, "Room 2k", blob, IR2K_BYTES) == 0, "the IR2K record goes to Clone slot 5");

    static struct catalog cat;
    CHECK(catalog_open(&cat) == 0, "the catalog opens");
    CHECK(catalog_clone_kind(&cat, 4) == CLONE_IR2K, "the catalog sees a 2048-tap IR in Clone slot 5");
    struct catalog_item it;
    CHECK(catalog_item(&cat, MENU_CLONE, 4, &it) == 0, "Clone item 5");
    CHECK(strcmp(it.name, "Room 2k") == 0, "named as the slot was stored (%s)", it.name);
    CHECK(it.block == &ir2k_block, "it runs on the IR 2k block");
    CHECK(it.nparams == 7, "the entry's five knobs and the block's two cuts (%d)", (int)it.nparams);
    static const char *const want[7] = { "Gain", "Volume", "Bass", "Middle", "Treble", "Low Cut", "High Cut" };
    static const float want_idx[7] = { 0, 1, 2, 3, 4, 5, 6 };
    int ok = 1;
    for (int k = 0; k < 7; k++) {
        struct lib_param p;
        if (catalog_param(&it, k, &p) != 0 || strcmp(p.name, want[k]) != 0 || p.idx != (int)want_idx[k])
            ok = 0;
    }
    CHECK(ok, "the knobs in order: Gain, Volume, Bass, Middle, Treble, Low Cut, High Cut");
    struct lib_param p;
    CHECK(catalog_param(&it, 5, &p) == 0 && p.min == 19.0f && p.max == 2000.0f && p.def == 19.0f,
          "Low Cut: 19..2000 Hz, its default");
    CHECK(catalog_param(&it, 6, &p) == 0 && p.min == 2000.0f && p.max == 20001.0f && p.def == 20001.0f,
          "High Cut: 2000..20001 Hz, its default");
    CHECK(catalog_param(&it, 7, &p) != 0, "and no eighth knob");

    /* a NAM capture in the same slot replaces it, and the kind says so: what the save page's warning is about */
    static uint8_t nam[NAM_CAPTURE_BYTES];
    memset(nam, 0, sizeof nam);
    struct nam_capture nh = {0};
    nh.magic = NAM_CAPTURE_MAGIC;
    nh.version = NAM_CAPTURE_VERSION;
    nh.nweights = A2_NUM_WEIGHTS;
    nh.sample_rate = 44100.0f;
    memcpy(nam, &nh, sizeof nh);
    CHECK(irfs_write(IRFS_CLONE, 4, "Studio NAM", nam, sizeof nam) == 0, "a NAM capture takes the slot");
    CHECK(catalog_clone_kind(&cat, 4) == CLONE_NAM, "the slot is a NAM capture now");
    CHECK(catalog_item(&cat, MENU_CLONE, 4, &it) == 0 && it.block != &ir2k_block,
          "and no longer runs on the IR 2k block");
}

void test_ir2k(void)
{
    test_format();
    test_convolution();
    test_refused();
    test_engine();
    test_defaults();
    test_catalog();
}
