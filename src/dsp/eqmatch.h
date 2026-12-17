/*
 * The EQ-match analysis of the tone capture's Guitar / Stomp / Amp modes: the correction curve from a target PSD and
 * a source PSD (dsp/psd.h), a cheap take-quality measure and the take-to-take stability, all in the main loop.
 *
 * The PSDs are the mean power per bin (|X|^2, not dB) of dsp/psd.h at bins 0..bins-1 of an n = 2 (bins - 1) point
 * real transform, so a bin's frequency is k rate / n (PSD_BINS 1025 at 21.5 Hz, rate 44100). The correction's
 * magnitude is the ratio of the two magnitudes, |T| / (|S| + eps), in dB: 10 log10 of the power ratio. The source
 * and the target are measured under the same excitation (the source model's output, or the same phrase on two
 * instruments), so the ratio is the clone's EQ; the level trim is a separate number (the design puts it on the LEVEL
 * knob), not part of the curve.
 *
 * Everything here is main-loop code: no allocation and no static state (the caller owns the PSDs and the scratch the
 * minimum-phase FIR needs, dsp/minphase.h).
 */
#pragma once

#define EQMATCH_LO_HZ   30.0f               /* the correction's lowest fully applied frequency */
#define EQMATCH_HI_HZ   18000.0f            /* ... and its highest */
#define EQMATCH_EDGE_OCT 0.3333333f         /* the taper outside that band: 1/3 octave to 0 dB */
#define EQMATCH_MAX_DB  24.0f               /* the correction's limit, in either direction */
#define EQMATCH_FLOOR   1e-6f               /* the source's power floor: -60 dB below its peak */
#define EQMATCH_BAND_LO_HZ 100.0f           /* the coherence proxy's and the stability's range */
#define EQMATCH_BAND_HI_HZ 8000.0f
#define EQMATCH_COHERENCE_MIN 0.5f          /* the take gate: the real coherence's band mean (eqmatch_xcoherence) */
#define EQMATCH_STABILITY_MAX 3.0f          /* the Guitar take's gate: the halves' worst 1/3-octave difference, dB */
#define EQMATCH_SILENT_DB 120.0f            /* what eqmatch_stability reads for a band whose half is silent */

/*
 * H(f) in dB from the target's PSD `t` and the source's PSD `s` (each `bins` power bins, `rate` Hz):
 *
 *  1. Both PSDs are smoothed in 1/12 octave, in the power domain, before the ratio: bin k's band is
 *     [f 2^(-1/24), f 2^(+1/24)], every source bin j contributes its power weighted by the overlap of its cell
 *     [(j - 1/2) df, (j + 1/2) df] with that band, and the weighted mean is the smoothed value. (The cells are what
 *     the bins represent; at low frequencies a 1/12-octave band is narrower than a bin and the weighted mean is the
 *     local interpolation, at 1 kHz it spans two bins, at 18 kHz some 57.) Bin 0 (DC) keeps its own power.
 *  2. The ratio is t / (s + eps) with eps = 10^-6 of the smoothed source's largest bin: a null in the source is not
 *     an infinite boost (-60 dB in power, the design's |T| / (|S| + eps) with eps = max|S| 10^-3).
 *  3. 10 log10 of the ratio, limited to +-24 dB.
 *  4. Fully applied from 30 Hz to 18 kHz; 0 dB outside, with a 1/3-octave transition (linear in log2) from 0 dB at
 *     30 Hz / 2^(1/3) to the curve at 30 Hz, and from the curve at 18 kHz to 0 dB at 18 kHz 2^(1/3). Bin 0 is
 *     therefore 0 dB, and so is everything above 18 kHz 2^(1/3) (beyond the grid at 44.1 kHz: the last bins hold the
 *     top of the taper).
 *
 * A silent source (every smoothed bin zero) has no ratio: every bin of `mag_db` is 0 dB. Writes `mag_db[bins]`.
 * 0, or -1 on bad arguments (a null pointer, fewer than 2 bins, a non-positive rate).
 *
 * The caller feeds `mag_db` to dsp/minphase.h as a linear magnitude (powf(10, mag_db / 20)) for the 512-tap FIR, and
 * stores the measured level trim separately: this curve carries the shape only, its mean is not normalised away.
 */
int eqmatch_curve(const float *t, const float *s, int bins, float rate, float *mag_db);

/*
 * A take-quality proxy over 100 Hz..8 kHz, in [0, 1]: T == S reads 1, a different performance lower, below
 * EQMATCH_COHERENCE_MIN the wizard asks for another take.
 *
 * LIMITATION, stated so nobody mistakes it for the real thing: the true magnitude-squared coherence of two signals is
 * |T conj(S)|^2 / (T^2 S^2) from their cross-spectrum. This interface receives only the two PSDs (no phase, no
 * cross-spectrum), so the cross term is not computable here; what is computed is a magnitude-shape proxy: the mean
 * (in dB) is removed from each band's log-power vector and the two are correlated (Pearson), the result clamped to
 * [0, 1]. It answers "do the two spectra have the same shape?", not "were the two signals the same event?". A common
 * gain does not lower it (a level difference is the level trim's business); a different tilt, a moved peak or a
 * different phrase does. It is measured over the 100 Hz..8 kHz bins only, at the PSD's own resolution.
 *
 * The true coherence of a simultaneous take is eqmatch_xcoherence below: the capture's two analysers accumulate
 * T conj(S) beside the PSDs (dsp/psd.h's psd_push_cross), and the magnitude per bin is |sum T conj(S)| /
 * sqrt(sum T^2 sum S^2), averaged over 100 Hz..8 kHz, gated at EQMATCH_COHERENCE_MIN. This proxy is the diagnostic
 * kept in capture_info.coherence.
 *
 * Bins whose centre is in [100, 8000] take part; each log-power vector is computed as 10 log10(p + pmax 10^-9) (a
 * -90 dB floor against a silent bin). 0 when fewer than two bins take part or either spectrum is silent there, -1 on
 * bad arguments.
 */
float eqmatch_coherence(const float *t, const float *s, int bins, float rate);

/*
 * The real magnitude coherence of a simultaneous take, from the cross-spectrum accumulator dsp/psd.h's
 * psd_push_cross leaves: `cre` and `cim` are sum T conj(S) over `windows` complete Hann windows, `t` and `s` the mean
 * power PSDs of the same windows. Per bin
 *
 *     c(f) = |sum T conj(S)| / sqrt(sum |T|^2 sum |S|^2)
 *          = |cre[k] + i cim[k]| / (windows sqrt(t[k] s[k])),
 *
 * and the result is the mean of c(f) over the bins whose centre is in [EQMATCH_BAND_LO_HZ, EQMATCH_BAND_HI_HZ]
 * (100 Hz..8 kHz), clamped to [0, 1]. It answers "were the two signals the same event, in every window?". A common
 * gain and a different EQ (a shelf, an amp's own shape) read 1: they are the curve's business. A constant delay is a
 * phase on every window's term, so it reads 1 too - while the lag is small against the 2048-sample window: the Hann
 * taper does not move with the content, so the delayed signal is weighted differently at the window's edges. With the
 * pedal's pairing the gate reads 0.976 at a 124-sample lag, 0.903 at 256, 0.665 at 512, and under 0.5 from about
 * 1024; a longer loop needs the two streams aligned before the take. Two independent performances read about
 * 1 / sqrt(windows) per bin (0.18 for the 31 windows of a 0.74 s take), so the design's 0.5 gate refuses them.
 *
 * A bin in which either side has no power (-90 dB below that side's band peak) is skipped: its phase is the numerical
 * floor's, not the signal's. 0 when fewer than two bins are left or either side is silent, -1 on bad arguments (a
 * null pointer, fewer than 2 bins, a non-positive rate).
 */
float eqmatch_xcoherence(const float *cre, const float *cim, int windows, const float *t, const float *s, int bins,
                         float rate);

/*
 * The worst difference, in dB, between the two PSDs of one take's halves (`a`, `b`), over 1/3-octave bands from
 * 100 Hz to 8 kHz: how repeatable the performance was, the Guitar mode's substitute for a cross-coherence (two takes,
 * so no common phase). The bands tile the range with lower edges at 100 Hz 2^(k/3), k = 0.., the last clipped at
 * 8 kHz; a band's power is the mean of the bins whose centre lies in it. Identical PSDs read exactly 0. A band in
 * which one PSD has no power and the other has some reads EQMATCH_SILENT_DB, 120 dB (the worst a take can be said to
 * differ). No
 * smoothing is applied: the halves are compared as measured, after all, and a narrow difference is what the gate is
 * for.
 *
 * The wizard refuses the take above EQMATCH_STABILITY_MAX (3 dB) in any band (the design's rule), which
 * engine/capture.c's guit_gate applies. -1 on bad arguments, a negative value that cannot be a difference.
 */
float eqmatch_stability(const float *a, const float *b, int bins, float rate);
