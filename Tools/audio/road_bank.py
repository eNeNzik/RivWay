"""Master the regional car and foley recordings, independently of Unreal.

Usage: python Tools/audio/road_bank.py PATH_TO_RECORDINGS
Requires Python 3.11+, numpy, scipy, soundfile/libsndfile. Source references and
attribution are in Docs/AudioCredits.txt. Supply original Commons audio as
wcNNN.ogg, or the Freesound HQ preview as NNN.mp3, named by the manifest.
No internet connection, audio middleware or runtime Python dependency.
"""
import argparse
from pathlib import Path
import math
import struct
import numpy as np
import soundfile as sf
from scipy import fft, ndimage, signal
from takes import ENGINES, EFFECTS

ROOT = Path(__file__).resolve().parents[2]
RATE = 36000


def clip(directory, ref, start, length):
    path = directory / (str(ref) + ('.ogg' if str(ref).startswith('wc') else '.mp3'))
    rate = sf.info(path).samplerate
    first, size = round(rate * start), round(rate * length)
    # Prime the MP3 bit reservoir before seeking into a field take.
    pre = min(rate, first)
    raw, _ = sf.read(path, start=first-pre, frames=size+pre, always_2d=True)
    raw = raw[pre:]
    if len(raw) != size or not np.isfinite(raw).all():
        raise ValueError(f'Bad source interval {path} @ {start} + {length}')
    mix = raw.mean(axis=1)
    if mix.std() < .46 * raw[:, 0].std():  # phase cancellation in stereo pairs
        mix = raw[:, 0]
    divisor = math.gcd(rate, RATE)
    return signal.resample_poly(mix, RATE // divisor, rate // divisor)


def stabilize(x, guide):
    """Remove the acceleration from a measured engine sweep.

    The two guide frequencies bracket ONE partial, not necessarily the firing
    frequency. Follow its spectral ridge, then resample on equal increments
    of shaft angle. The in-game tachometer supplies the new acceleration.
    Preserve small intake/exhaust fluctuations and combustion irregularity.
    """
    if not guide:
        return x
    lo, hi = guide
    size, stride, nfft = 4096, 432, 16384
    blocks = np.lib.stride_tricks.sliding_window_view(x, size)[::stride]
    amp = np.abs(fft.rfft(blocks * np.hanning(size), nfft, axis=1))
    at = np.arange(len(blocks)) * stride + size // 2
    approx = lo + (hi - lo) * at / len(x)
    freq = np.arange(amp.shape[1]) * RATE / nfft
    scan = np.exp(-.5 * ((freq - approx[:, None]) / (.065 * approx[:, None] + 2.5)) ** 2)
    p = np.argmax(amp * scan, axis=1).clip(1, amp.shape[1] - 2)
    a, b, c = [np.log(1.e-10 + amp[np.arange(len(p)), p + d]) for d in (-1, 0, 1)]
    ridge = (p + np.clip(.5 * (a - c) / np.minimum(a + c - 2*b, -.001), -.5, .5)) * RATE / nfft
    ridge = ndimage.gaussian_filter1d(ndimage.median_filter(ridge, 5), 2.6)
    ratio = np.interp(np.arange(len(x)), at, ridge) / np.median(ridge)
    phase = np.cumsum(ratio)
    # Oversampling here keeps high harmonics intact during offline warping.
    t = np.interp(np.arange(phase[0], phase[-1]), phase, np.arange(len(x)))
    up = signal.resample_poly(x, 2, 1)
    steady = np.interp(2*t, np.arange(len(up)), up)
    # A close pass can imprint a moving spectral envelope (tyres, intake
    # and rear exhaust) at every revolution of a short loop. Equalise
    # individual STFT bands towards their median without replacing the
    # phases of the original recording. Suppress isolated clicks.
    _, _, spectrum = signal.stft(steady, fs=RATE, nperseg=4096, noverlap=3584)
    magnitude = np.abs(spectrum)
    envelope = ndimage.gaussian_filter(magnitude, (1.1, 1.55))
    floor = np.max(envelope) * .00012
    target = np.maximum(np.median(envelope, axis=1, keepdims=True), floor)
    adjust = np.clip(target / (envelope + floor), .035, 8.)
    spectrum *= adjust ** .83
    return signal.istft(spectrum, fs=RATE, nperseg=4096, noverlap=3584)[1][:len(steady)]


def join(x, target):
    """Find a phase-coherent join. Keep the splice away from the clip boundary."""
    fade = min(int(RATE * target), len(x) // 6)
    region = min(int(RATE * .19), len(x) // 5)
    head, tail = x[:fade], x[-fade-region:]
    corr = signal.correlate(tail, head, mode='valid', method='fft')
    energies = np.cumsum(np.r_[0., tail * tail])
    score = 2 * corr / (1.e-12 + head @ head + energies[fade:] - energies[:-fade])
    shift = len(x) - len(tail) + int(score.argmax())
    # Perceptually constant power even when the two windows are correlated.
    s = np.sin(np.linspace(0., math.pi / 2, fade)) ** 2
    norm = np.sqrt(np.maximum(.35, 1 - 2*s*(1-s)*(1-score.max())))
    splice = (head*s + x[shift:shift+fade]*(1-s)) / norm
    return np.r_[x[fade:shift], splice]


def master(x, engine, repeat, guide=None):
    band = [32 if engine else 27, 10300 if engine else 14300]
    x = signal.sosfiltfilt(signal.butter(3, band, 'bandpass', fs=RATE, output='sos'), x)
    if engine:
        x = stabilize(x, guide)
        # A passing microphone or a rising throttle should not impose a
        # second, unrelated acceleration envelope on the player's input.
        env = np.sqrt(np.maximum(1.e-12, ndimage.uniform_filter1d(x*x, int(RATE*.135))))
        x /= np.maximum(env, .35*np.median(env)) ** .9
    if repeat:
        x = join(x, .063 if engine else .165)
    else:
        attack, release = min(96, len(x)//10), min(1700, len(x)//5)
        x[:attack] *= np.linspace(0., 1., attack)
        x[-release:] *= np.linspace(1., 0., release)
    peak, rms = abs(x).max(), x.std()
    if peak < 1.e-6 or rms < 1.e-7:
        raise ValueError('Empty audio')
    x *= min((.20 if engine else .155 if repeat else .23) / rms, 1.37 / peak)
    # Linear to -4 dBFS. Round off only the hottest peaks.
    over = np.maximum(0, abs(x) - .63)
    x = np.sign(x) * (np.minimum(abs(x), .63) + .35 * np.tanh(over / .35))
    return np.rint(x * 32767).astype('<i2')


def compile_takes(directory):
    for i, (name, cuts) in enumerate(ENGINES):
        assert len(cuts) == 3, name
        for j, (ref, start, length, guide) in enumerate(cuts):
            raw = clip(directory, ref, start, length)
            yield f'V{i:02d}_{j}', True, master(raw, True, True, guide)
    for name, ref, start, length, repeat in EFFECTS:
        raw = clip(directory, ref, start, length)
        if name in ('Wail', 'Yelp', 'Piercer'):
            # Remove stationary engine rumble and box hiss. Retain the horn
            # harmonics and the energy changes of the real speaker on a sweep.
            raw = signal.sosfiltfilt(signal.butter(3, [375, 7400], 'bandpass', fs=RATE, output='sos'), raw)
            if name == 'Wail':
                # The outdoor take dips sharply off the speaker's resonances.
                # Even out the deepest holes without flattening the sweep.
                power = ndimage.uniform_filter1d(raw*raw, round(.14*RATE))
                raw /= np.maximum(power, .24*np.median(power)) ** .23
        if name in ('Puddle', 'Spatter'):
            # Remove engine rumble from passing vehicles in these field
            # recordings. Keep the first impact followed by a short spray.
            raw = signal.sosfiltfilt(signal.butter(3, 635 if name == 'Puddle' else 330,
                                                   'highpass', fs=RATE, output='sos'), raw)
            phase = np.linspace(0., 1., len(raw))
            raw *= np.minimum(phase/.046, 1.) * np.exp(-phase*3.36)
        yield name, repeat, master(raw, False, repeat)


def build(directory, out):
    assert len(ENGINES) == 30 and len({e[0] for e in EFFECTS}) == len(EFFECTS)
    data = bytearray(struct.pack('<4sIII', b'RWA2', RATE, len(ENGINES)*3, len(EFFECTS)))
    for name, repeat, pcm in compile_takes(directory):
        assert 1800 < len(pcm) < RATE*24 and 0 < len(name) < 16
        data.extend(struct.pack('<16sII', name.encode('ascii'), len(pcm), int(repeat)))
        data.extend(pcm.tobytes())
    out.write_bytes(data)
    print(f'{len(ENGINES)} engines, {len(EFFECTS)} effects, {len(data)} bytes -> {out}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path)
    parser.add_argument('--out', type=Path, default=ROOT / 'Content/Audio/Driving.rwa')
    args = parser.parse_args()
    build(args.directory, args.out)
