"""Matched dry auditions and whole-score timings. Run from experiments/cello."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from time import perf_counter
import wave

import numpy as np

import listen_cello as ref
from listen_v3 import dynamics

OUT = ref.ROOT/'cello-v4'
RATE, require = ref.RATE, ref.require
PROGRAM = [(ref.LONG, 'long-tones', '06-v3-sustains', -3.2),
           (ref.REV, 'bow-reversals', '05-v3-bow-reversals', -2.9),
           (ref.NEW, 'Three-Blind-Mice', '04-v3-Three-Blind-Mice', -3.1)]
GAIN = -4.0


def quantize(audio, trim=GAIN):
    q = np.rint(audio*10**(trim/20)*32768)
    require(np.isfinite(q).all() and abs(q).max() < 32767, 'overload')
    return q.astype('<i2')


def render(events, player, path, executable='.build/teacher'):
    score = ''.join(' '.join(map(str, e))+'\n' for e in events).encode()
    command = [executable, '--player', str(player)]
    start = perf_counter()
    result = subprocess.run(command, input=score, capture_output=True, check=True)
    solver = perf_counter()
    raw = np.frombuffer(result.stdout, 'f')
    i = np.arange(-128, 129)
    kernel = np.sinc(i*2*20000/(4*RATE))*np.kaiser(len(i), 10)
    audio = np.convolve(raw, kernel/kernel.sum(), 'same')[::4].copy()
    filtered = perf_counter()
    pcm = quantize(audio)
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(pcm.tobytes())
    end = perf_counter()
    require(len(raw) == 4*sum(e[0] for e in events) and np.isfinite(raw).all(), 'bad stream')
    lines = result.stderr.decode().splitlines()
    if lines[-1].startswith('profile'):
        print(lines.pop())
    data = np.array([list(map(float, row.split())) for row in lines])
    strokes = [j for j, e in enumerate(events) if e[2]]
    require(np.array_equal(data[:, 0], strokes) and np.isfinite(data).all(), 'missing stroke')
    require((data[:, 1] >= 0).all() and (data[:, 2] > .03).all() and (data[:, 2] < .4).all()
            and data[:, 4].max() < .68 and data[:, 8].min() > 0 and data[:, 9].min() > 0, 'contact')
    active = np.array([bool(player and events[j][0] > .30*RATE) for j in strokes])
    require(not data[~active, 5:8].any() and (data[active, 7] > 0).all()
            and abs(data[:, 5:7]).max() <= .26*player+1e-7
            and data[:, 7].max() <= .085*player+1e-7, 'Player bounds')
    require(np.array_equal(pcm, ref.decode(path)), 'WAV differs from raw')
    print(f'Player {player}, {len(audio)/RATE:g}s, launch through transfer {solver-start:.4f}, '
          f'FIR {filtered-solver:.4f}, PCM+write {end-filtered:.4f}, full {end-start:.4f}, '
          f'wall/audio {(end-start)*RATE/len(audio):.4f}', flush=True)
    return pcm, data, end-start


def verify(path, expected):
    decoded = ref.decode(path)
    other = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', str(path),
                                     '-f', 's16le', '-'])
    require(np.array_equal(decoded, expected) and other == decoded.tobytes(), 'PCM mismatch')
    return decoded


def variation(x):
    # Each note's interior in 100 ms non-overlapping windows. Remove the broad
    # swell with a quadratic fit to dB, not a filter in the audio path.
    levels = 20*np.log10(x.reshape(4, 50, 4800)[:, 4:36].std(axis=2))
    t = np.linspace(-1, 1, levels.shape[1])
    residual = levels - np.polynomial.polynomial.polyval(
        t, np.polynomial.polynomial.polyfit(t, levels.T, 2))
    print('  residual SD dB', np.round(residual.std(axis=1), 3),
          'interior range dB', np.round(np.ptp(levels, axis=1), 2),
          'peak s', .45+.1*levels.argmax(axis=1))
    return residual.std(axis=1)


def check_take(name, events, pcm):
    x = pcm/32768
    loud, peak = ref.meter(x)
    require(peak <= -3 and abs(x).max() < .71, 'headroom')
    print(f'  {loud:.1f} LUFS {peak:.1f} dBTP {ref.db(abs(x).max()):.2f} dBFS peak '
          f'{ref.db(x.std()):.2f} dBFS AC RMS')
    ref.check(x, events)
    dynamics(name, x)
    ref.spectrum(x)
    if name == ref.LONG:
        return variation(x)


def export(folder):
    suite = ref.scores()
    for index, (name, label, archive, trim) in enumerate(PROGRAM, 1):
        print(label, flush=True)
        events = suite[name]
        new_path = folder/f'{index+3:02d}-v4-{label}.wav'
        current, data, _ = render(events, 1, new_path)
        print('  speed min/max, peak load, max central heat, min mixed duty, max travel',
              data[:, 5].min(), data[:, 6:9].max(axis=0), data[:, 9].min(), data[:, 4].max())
        verify(new_path, current)
        new_sd = check_take(name, events, current)
        old, _, wall = ref.render_once(name, events, v3=True)
        print(f'v3 through FIR {wall:.4f}')
        require(np.array_equal(quantize(old, trim), ref.decode(ref.ROOT/'cello-v3'/(archive+'.wav'))),
                'v3 changed')
        previous = quantize(old)
        old_sd = check_take(name, events, previous)
        if name == ref.LONG:
            require(np.median(new_sd) > np.median(old_sd), 'no increase in sustain variation')
        pair = np.concatenate((current, np.zeros(2*RATE, '<i2'), previous))
        stem = f'{index:02d}-{label}-v4-then-v3'
        ref.save(folder, stem, pair)
        verify(folder/(stem+'.wav'), pair)


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=OUT) as tmp:
        export(Path(tmp))
        for path in Path(tmp).glob('*.wav'):
            path.replace(OUT/path.name)
