/* A measurement-only translation unit for tools/tonecap_bench: the tone capture engine block
 * (src/engine/tonecap_block.c) with the firmware helpers it calls linked in, so the block can be built as a module
 * by tools/wvfx.py and counted with tools/wvfx_emu.py on a machine with no Arm firmware build.
 *
 * The block is an engine block, not a module: it calls tcap_crc (fw/tcap_store.c) and the biquad designs
 * (dsp/biquad.c), which the firmware provides and a module's link does not. This TU includes those sources, adds
 * tcap_crc (the same code as tcap_store.c) and stand-ins for the four libm functions dsp/fmath.h declares
 * (board/qme200/libm.c provides the real ones). The stand-ins only have to satisfy init and poll, which design the
 * three tone bands; the inner loop this harness counts never calls them.
 *
 * Not part of the firmware: nothing includes this file, and cmake lists its sources explicitly.
 */
#include <stddef.h>
#include <stdint.h>

/* --- the libm the DSP code calls (board/qme200/libm.c in the firmware): approximations, init/poll only --- */

float expf(float x)
{
    float y = 1.0f, t = 1.0f;
    int n = 0;
    while (x > 0.5f) { x *= 0.5f; n++; }
    while (x < -0.5f) { x *= 0.5f; n++; }
    for (int i = 1; i < 12; i++) {
        t *= x / (float)i;
        y += t;
    }
    while (n--)
        y *= y;
    return y;
}

double sqrt(double x)
{
    if (x <= 0.0)
        return 0.0;
    double r = x > 1.0 ? x : 1.0;
    for (int i = 0; i < 40; i++)
        r = 0.5 * (r + x / r);
    return r;
}

static float wrap_pi(float x)
{
    while (x > 3.14159265f) x -= 6.28318531f;
    while (x < -3.14159265f) x += 6.28318531f;
    return x;
}

float sinf(float x)
{
    x = wrap_pi(x);
    float x2 = x * x, t = x, y = x;
    for (int i = 1; i < 8; i++) {
        t *= -x2 / (float)((2 * i) * (2 * i + 1));
        y += t;
    }
    return y;
}

float cosf(float x)
{
    x = wrap_pi(x);
    float x2 = x * x, t = 1.0f, y = 1.0f;
    for (int i = 1; i < 8; i++) {
        t *= -x2 / (float)((2 * i - 1) * (2 * i));
        y += t;
    }
    return y;
}

/* --- the firmware helpers the block calls --- */

#include "dsp/biquad.c"
#include "fw/crc32.c"
#include "fw/tcap_format.h"

/* fw/tcap_store.c's, verbatim (the header without its crc32 field, then the taps) */
uint32_t tcap_crc(const struct tcap_header *h, const int16_t *taps)
{
    const uint8_t *p = (const uint8_t *)h;
    const unsigned at = (unsigned)offsetof(struct tcap_header, crc32);
    uint32_t crc = crc32(0, p, at);
    crc = crc32(crc, p + at + sizeof h->crc32, sizeof *h - at - sizeof h->crc32);
    return taps ? crc32(crc, (const uint8_t *)taps, TCAP_TAP_BYTES) : crc;
}

/* the block itself, untouched */
#include "engine/tonecap_block.c"
