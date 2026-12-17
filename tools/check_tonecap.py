"""waveod's tone capture math (src/dsp/) against numpy.

    python tools/check_tonecap.py --psd [--seconds 2]
    python tools/check_tonecap.py --minphase
    python tools/check_tonecap.py --ir
    python tools/check_tonecap.py --eq

--psd: the Welch PSD of src/dsp/psd.h (2048-sample Hann windows, 50% overlap, the mean of |X|^2 per bin) of a
synthetic guitar-like signal: the C side runs in the unit tests' host program, `waveod-tests --psd-apply IN OUT`
(tools/wvbuild.py), and numpy computes the same windows with numpy.fft.rfft. Every bin must agree to 1e-3
relative (and 1e-6 of the peak, for the bins at the noise floor); the peak is reported in Hz. Prints `PSD ok`.

--minphase: the minimum-phase FIR of src/dsp/minphase.h from a magnitude curve, `waveod-tests --minphase-apply
MAG TAPS`, against scipy.signal.minimum_phase(method='homomorphic', n_fft=2048) of the zero-phase FIR that
`np.fft.irfft(mag, 2048)` is (the same curve, the same chain: real cepstrum, fold, e^it, inverse). The C's
truncation to 512 taps, its half-Hann fade on the last 64 and its peak at 0.99 are applied to the reference
before comparing: the taps to 1e-3, the response at the 1025 bins to 0.1 dB, the phase to 1 deg. Two curves: a
plausible amp's (a low-mid hump, a presence peak, a top-end rolloff) and a +6 dB shelf above 2 kHz. Prints
`minphase ok`.

--ir: the deconvolution of src/dsp/deconv.h of a synthetic loopback, `waveod-tests --ir-apply IN IR` (IN is the
return, float32; OUT is the response's first 2048 samples). The sweep is src/dsp/sweep.h's 0.5 s 20 Hz..20 kHz log
sweep, the same samples as the C generates (float32); the return is the brief's 1024-tap random decaying system
(the direct sound 0.5) at a 124-sample delay through scipy.signal.fftconvolve, so the window holds the delay and
the whole system. Two independent conditions: the C's 1024 taps against the system's own taps, normalized to the
peak, under 1e-3 (the acceptance); and the C against numpy's 4096-bin spectra (the blocks' rffts added, divided
by the kernel, inverse-transformed), also under 1e-3 of the peak, with the peak at the delay. Prints `ir ok`.

--eq: the EQ-match curve of src/dsp/eqmatch.h, `waveod-tests --eq-apply TARGET SOURCE CURVE` (the two inputs are
mean-power PSDs, the output the correction in dB). numpy computes the same curve independently (the 1/12-octave
power smoothing over the bins' cells, the -60 dB source floor, the +-24 dB limit, the 30 Hz-18 kHz taper) and the
two are compared to 2e-3 dB. Two synthetic PSD pairs carry the design's curves (a +6 dB shelf above 2 kHz and a
+9 dB peak at 3 kHz over a -6 dB dip at 500 Hz): the C against those to 0.5 dB away from the band's edges. Prints
`eq ok`.
"""
import argparse
import os
import subprocess
import sys
import tempfile
import warnings

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wvbuild

RATE = 44100
N = 2048
HOP = N // 2
BINS = N // 2 + 1
TAPS = 512
FADE = 64


def signal(seconds):
    """three tones and a little noise, float32 as the pedal's samples are"""
    n = int(round(seconds * RATE))
    t = np.arange(n) / RATE
    x = (0.5 * np.sin(2 * np.pi * 110.0 * t) + 0.3 * np.sin(2 * np.pi * 441.0 * t + 0.3) +
         0.1 * np.sin(2 * np.pi * 2500.0 * t))
    x += 1e-3 * np.random.default_rng(7).uniform(-1.0, 1.0, n)
    return x.astype(np.float32)


def windows(x):
    """the complete windows (the C drops the samples that do not fill one) and the samples they cover"""
    n = 1 + (len(x) - N) // HOP if len(x) >= N else 0
    return n, N + HOP * (n - 1) if n else 0


def psd(x):
    """the mean of |X|^2 per bin: the same Hann (0.5 - 0.5 cos(2 pi i / N)) and 50% overlap as dsp/psd.c"""
    n, used = windows(x)
    w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(N) / N)
    x = x[:used].astype(np.float64)
    acc = np.zeros(BINS)
    for j in range(n):
        acc += np.abs(np.fft.rfft(x[j * HOP:j * HOP + N] * w)) ** 2
    return acc / n if n else acc


def run_native(x, mode='--psd-apply'):
    d = tempfile.mkdtemp()
    inp, out = os.path.join(d, 'in.bin'), os.path.join(d, 'out.bin')
    np.ascontiguousarray(x, np.float32).tofile(inp)
    wvbuild.tests([mode, inp, out], check=True, stdout=subprocess.DEVNULL)
    return np.fromfile(out, np.float32)


def check_psd(a):
    x = signal(a.seconds)
    got, ref = run_native(x), psd(x)
    if got.shape != ref.shape:
        print('PSD: %d bins from the C, %d from numpy' % (got.shape[0], ref.shape[0]))
        return 1
    err = np.abs(got.astype(np.float64) - ref)
    peak = float(ref.max())
    bad = err > 1e-3 * ref + 1e-6 * peak
    n, used = windows(x)
    hz = float(np.argmax(got[1:]) + 1) * RATE / N
    print('PSD: %d windows (%d samples), peak %.1f Hz, largest error %.2e of the peak' %
          (n, used, hz, float(err.max()) / peak if peak else 0.0))
    if bad.any():
        print('PSD: %d bins out of tolerance, worst %.2e relative' %
              (int(bad.sum()), float((err / np.maximum(ref, 1e-30)).max())))
        return 1
    print('PSD ok')
    return 0


def curve():
    """a plausible amp's curve: a low-mid hump, a presence peak and a top-end rolloff (linear magnitudes)"""
    f = np.maximum(np.arange(BINS) * (RATE / N), 1.0)
    db = (5.0 * np.exp(-0.5 * (np.log2(f / 120.0) / 0.8) ** 2) +
          4.0 * np.exp(-0.5 * (np.log2(f / 2500.0) / 0.6) ** 2) -
          8.0 * np.clip(np.log2(f / 8000.0), 0.0, 1.0))
    return 10 ** (db / 20)


def shelf(db=6.0, hz=2000.0, octaves=0.5):
    """+`db` above `hz`, the transition over `octaves` octaves (linear magnitudes)"""
    f = np.arange(BINS) * (RATE / N)
    t = np.clip((np.log2(np.maximum(f, 1e-9) / hz) + octaves / 2) / octaves, 0.0, 1.0)
    return 10 ** (db * t / 20)


def ref_taps(mag):
    """scipy's minimum phase of the zero-phase FIR that `mag` describes: the C chain's reference"""
    from scipy import signal

    h = np.fft.irfft(np.asarray(mag, np.float64), n=N)
    with warnings.catch_warnings():
        # h is symmetric around the circle (h[n] == h[N - n]); scipy's check looks for plain symmetry and warns
        warnings.simplefilter('ignore', RuntimeWarning)
        return signal.minimum_phase(h, method='homomorphic', n_fft=N, half=False)


def post(taps):
    """what minphase_fir does to the first TAPS samples: the half-Hann fade at the end, the peak at 0.99; and the
    dB of overall gain that puts the peak there (the response's shape is kept, its level is the caller's)"""
    t = np.array(taps[:TAPS], np.float64)
    t[TAPS - FADE:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(FADE) / FADE)
    peak = float(np.abs(t).max())
    return t * (0.99 / peak), 20 * np.log10(0.99 / peak)


def response(taps):
    """the FIR's response at the BINS bins of the N-point spectrum"""
    w = np.arange(BINS) * (2 * np.pi / N)
    return np.exp(-1j * np.outer(w, np.arange(len(taps)))) @ taps


def phase_of(mag):
    """the phase a minimum-phase filter with this magnitude must have: minus the Hilbert transform of the log
    magnitude (the defining relation), computed here independently of scipy's cepstrum route"""
    from scipy import signal

    l = np.log(np.maximum(np.asarray(mag, np.float64), 1e-6))
    return -np.imag(signal.hilbert(np.r_[l, l[1:-1][::-1]]))[:BINS]


def check_minphase(a):
    bad = 0
    for name, mag in (('curve', curve()), ('shelf +6 dB above 2 kHz', shelf())):
        got = run_native(mag, '--minphase-apply')
        ref, gain = post(ref_taps(mag))
        if got.shape != ref.shape:
            print('minphase: %d taps from the C, %d from scipy' % (got.shape[0], ref.shape[0]))
            return 1
        dt = float(np.abs(got - ref).max())
        hg, hr = response(got), response(ref)
        dm = float(np.abs(20 * np.log10(np.abs(hg)) - 20 * np.log10(np.abs(hr))).max())
        dp = float(np.abs(np.angle(hg * np.conj(hr), deg=True)).max())
        # the phase of the 512 taps (truncation and fade included) against the minimum-phase relation itself
        dh = float(np.abs(np.angle(hg * np.exp(-1j * phase_of(mag)), deg=True)).max())
        print('minphase %s: time %.1e (1e-3), magnitude %.2e dB (0.1), phase %.3f deg (1), '
              'vs the Hilbert relation %.3f deg (2), peak %+.2f dB' % (name, dt, dm, dp, dh, gain))
        bad += dt > 1e-3 or dm > 0.1 or dp > 1.0 or dh > 2.0
    if bad:
        print('minphase: %d curve(s) out of tolerance' % bad)
        return 1
    print('minphase ok')
    return 0


SWEEP_RATE = 44100
SWEEP_SECONDS = 0.5
SWEEP_F1, SWEEP_F2 = 20.0, 20000.0
IR_BLOCK = 4096
IR_TAPS = 1024                                        # the brief's random system
IR_WINDOW = 2048                                      # what --ir-apply returns: the delay + the whole system
IR_BINS = IR_BLOCK // 2 + 1
IR_DELAY = 124


def log_sweep():
    """dsp/sweep.h's samples: the phase 2 pi f1 tau (e^(t/tau) - 1) reduced to cycles, in float32"""
    n = int(round(SWEEP_RATE * SWEEP_SECONDS))
    tau = SWEEP_SECONDS / np.log(SWEEP_F2 / SWEEP_F1)
    g = np.exp(1.0 / (SWEEP_RATE * tau)) ** np.arange(n)       # f(n) / f1
    cyc = SWEEP_F1 * tau * (g - 1.0)
    cyc -= np.floor(cyc)
    x = np.sin(2 * np.pi * cyc).astype(np.float32)
    return x, (x.astype(np.float64) * g).astype(np.float32)     # the sweep and its inverse


def spectrum(y):
    """the 4096-bin DTFT of y: the block rffts added (dsp/deconv.c accumulates the same sum)"""
    y = np.asarray(y, np.float64)
    acc = np.zeros(IR_BINS, complex)
    for n0 in range(0, len(y), IR_BLOCK):
        blk = np.zeros(IR_BLOCK, np.float32)
        seg = y[n0:n0 + IR_BLOCK]
        blk[:len(seg)] = seg
        acc += np.fft.rfft(blk)
    return acc


def check_ir(a):
    from scipy import signal

    rng = np.random.default_rng(5)
    h = 0.4 * rng.uniform(0.2, 1.0, IR_TAPS) * np.exp(-np.arange(IR_TAPS) / 32.0)
    h[0] = 0.5                                        # the direct sound is the largest tap: the peak is the lag
    x, xinv = log_sweep()
    y = signal.fftconvolve(x, np.r_[np.zeros(IR_DELAY), h]).astype(np.float32)
    got = run_native(y, '--ir-apply')
    if got.shape != (IR_WINDOW,):
        print('IR: %d samples from the C, %d expected' % (got.shape[0], IR_WINDOW))
        return 1

    # the acceptance: the system's own taps, which no equation of the C's is in (the sweep covers 20 Hz..20 kHz,
    # so the recovery is the taps inside that band; this system is inside it)
    seg = got[IR_DELAY:IR_DELAY + IR_TAPS].astype(np.float64)
    hp = float(np.abs(h).max())
    dh = float(np.abs(seg - h).max()) / hp

    # the replication: numpy's 4096-bin spectra (the blocks' rffts added), the kernel divided out
    X, Xi, Y = spectrum(x), spectrum(xinv), spectrum(y)
    kern = X * np.conj(Xi)                                       # the sweep against the inverse: the kernel
    corr = Y * np.conj(Xi)                                       # the return against it: the correlation
    hf = np.where(np.abs(kern) > np.abs(kern).max() * 1e-4, corr / np.where(kern != 0, kern, 1), 0)
    ref = np.fft.irfft(hf, IR_BLOCK)[:IR_WINDOW]
    err = float(np.abs(got.astype(np.float64) - ref).max())
    peak = float(np.abs(got).max())
    k = int(np.argmax(np.abs(got)))
    print('IR: %d samples, peak at %d (want %d), |ir| %.3f; the system %d taps, %.2e normalized (1e-3); '
          'C vs numpy %.2e of the peak (1e-3)' %
          (len(got), k, IR_DELAY, peak, IR_TAPS, dh, err / peak if peak else 0.0))
    if dh > 1e-3 or err > 1e-3 * peak or abs(k - IR_DELAY) > 1:
        print('IR: out of tolerance')
        return 1
    print('ir ok')
    return 0


EQ_LO_HZ, EQ_HI_HZ, EQ_EDGE_OCT = 30.0, 18000.0, 1.0 / 3.0
EQ_MAX_DB, EQ_FLOOR = 24.0, 1e-6
EQ_OCT24_DN, EQ_OCT24_UP = 2.0 ** (-1.0 / 24.0), 2.0 ** (1.0 / 24.0)


def eq_smooth(p):
    """dsp/eqmatch.c's 1/12-octave power smoothing: each bin's cell [(j-1/2) df, (j+1/2) df] weighted by its
    overlap with the band [f 2^(-1/24), f 2^(+1/24)]; bin 0 keeps its own power"""
    df = RATE / N
    f = np.arange(BINS) * df
    cell0 = np.maximum((np.arange(BINS) - 0.5) * df, 0.0)
    cell1 = (np.arange(BINS) + 0.5) * df
    out = np.empty(BINS)
    out[0] = p[0]
    for k in range(1, BINS):
        a = np.maximum(f[k] * EQ_OCT24_DN, cell0)
        b = np.minimum(f[k] * EQ_OCT24_UP, cell1)
        w = np.maximum(b - a, 0.0)
        total = w.sum()
        out[k] = (w * p).sum() / total if total > 0 else p[k]
    return out


def eq_taper():
    """the band's weight: 1 from 30 Hz to 18 kHz, 0 outside, linear in log2 across the 1/3-octave transitions"""
    f = np.arange(BINS) * (RATE / N)
    lo, hi = EQ_LO_HZ * 2.0 ** (-EQ_EDGE_OCT), EQ_HI_HZ * 2.0 ** EQ_EDGE_OCT
    w = np.zeros(BINS)
    m = (f > lo) & (f < EQ_LO_HZ)
    w[m] = np.log2(f[m] / lo) / EQ_EDGE_OCT
    m = (f >= EQ_LO_HZ) & (f <= EQ_HI_HZ)
    w[m] = 1.0
    m = (f > EQ_HI_HZ) & (f < hi)
    w[m] = 1.0 - np.log2(f[m] / EQ_HI_HZ) / EQ_EDGE_OCT
    return w


def eq_curve(t, s):
    """the reference curve of dsp/eqmatch.h: the smoothed ratio with its floor, in dB, limited and tapered"""
    ts, ss = eq_smooth(t), eq_smooth(s)
    smax = ss.max() if len(ss) else 0.0
    if not smax > 0:
        return np.zeros(BINS)
    r = ts / (ss + EQ_FLOOR * smax)
    db = np.where(r > 0, 10.0 * np.log10(np.maximum(r, 1e-30)), -EQ_MAX_DB)
    return np.clip(db, -EQ_MAX_DB, EQ_MAX_DB) * eq_taper()


def run_native2(a, b, mode):
    """the C host program with two binary inputs and one output"""
    d = tempfile.mkdtemp()
    in1, in2, out = os.path.join(d, 'in1.bin'), os.path.join(d, 'in2.bin'), os.path.join(d, 'out.bin')
    np.ascontiguousarray(a, np.float32).tofile(in1)
    np.ascontiguousarray(b, np.float32).tofile(in2)
    wvbuild.tests([mode, in1, in2, out], check=True, stdout=subprocess.DEVNULL)
    return np.fromfile(out, np.float32)


def eq_power():
    """a plausible source PSD: a 1/(1 + f/100) power roll, as a guitar rig through a pickup and a speaker"""
    f = np.maximum(np.arange(BINS) * (RATE / N), 1.0)
    return 1e-3 / (1.0 + f / 100.0)


def eq_shelf(db=6.0, hz=2000.0, octaves=1.0):
    """+db above hz, the transition over `octaves` octaves, in dB"""
    f = np.maximum(np.arange(BINS) * (RATE / N), 1e-9)
    return db * np.clip((np.log2(f / hz) + octaves / 2.0) / octaves, 0.0, 1.0)


def eq_peak():
    """a +9 dB peak at 3 kHz over a -6 dB dip at 500 Hz, in dB"""
    f = np.maximum(np.arange(BINS) * (RATE / N), 1e-9)
    return (9.0 * np.exp(-0.5 * (np.log2(f / 3000.0) / 0.35) ** 2) -
            6.0 * np.exp(-0.5 * (np.log2(f / 500.0) / 0.30) ** 2))


def check_eq(a):
    bad = 0
    s = eq_power()
    f = np.arange(BINS) * (RATE / N)
    for name, design in (('+6 dB shelf above 2 kHz', eq_shelf()), ('peak and dip', eq_peak())):
        t = s * 10.0 ** (design / 10.0)                    # the target's power
        got = run_native2(t, s, '--eq-apply')
        ref = eq_curve(t, s)
        if got.shape != ref.shape:
            print('EQ: %d bins from the C, %d from numpy' % (got.shape[0], ref.shape[0]))
            return 1
        dn = float(np.abs(got.astype(np.float64) - ref).max())
        m = (f >= 50.0) & (f <= 16000.0)                   # away from the band's taper
        dd = float(np.abs(got[m].astype(np.float64) - design[m]).max())
        print('EQ %s: C vs numpy %.2e dB (2e-3), vs the design %.2f dB (0.5), range %+.1f..%+.1f dB' %
              (name, dn, dd, float(got.min()), float(got.max())))
        bad += dn > 2e-3 or dd > 0.5
    if bad:
        print('EQ: %d curve(s) out of tolerance' % bad)
        return 1
    print('eq ok')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--psd', action='store_true', help='the Welch PSD against numpy.fft.rfft')
    ap.add_argument('--minphase', action='store_true',
                    help='the minimum-phase FIR against scipy.signal.minimum_phase')
    ap.add_argument('--ir', action='store_true', help='the deconvolution against numpy\'s spectra')
    ap.add_argument('--eq', action='store_true', help='the EQ-match curve against the numpy reference')
    ap.add_argument('--seconds', type=float, default=2.0, help='the synthetic signal (default 2)')
    a = ap.parse_args()
    if a.psd:
        return check_psd(a)
    if a.minphase:
        return check_minphase(a)
    if a.ir:
        return check_ir(a)
    if a.eq:
        return check_eq(a)
    ap.print_help()
    return 1


if __name__ == '__main__':
    sys.exit(main())
