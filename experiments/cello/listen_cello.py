"""Build and verify BEAU's dry listening set. Run from experiments/cello."""
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory
from time import perf_counter
import wave

import numpy as np

sys.path.insert(0, str(Path('../compression').resolve()))
from listen import RATE, db, notes, pitch, require

ROOT = Path('../../listening').resolve()
OUT = ROOT / 'cello'
BASE = ROOT / 'three-blind-mice'
OLD = '01-old-BEAU'
NEW = '02-new-cello'
LONG = '03-long-tones'
REV = '04-bow-reversals'
PAIR = '00-Three-Blind-Mice-old-then-new'


def stroke(n, hz, level, join=False, beta=.106, force=.65):
    # Output frames, Hz, score dynamic, relative bow position, m/s, N, connected.
    return n, hz, level, beta, .17, force*(1.34 if hz < 140 else 1), int(join)


def scores():
    melody = []
    for i, (n, hz, level) in enumerate(notes):
        join = i+1 < len(notes) and notes[i+1][1] == hz and notes[i+1][2] > 0
        beta, force = (.109, .74) if hz >= 190 else (.106, .65)
        if 240 < hz < 250:  # B3 lost its fundamental on the quick descent.
            beta, force = .115, .75
        melody.append(stroke(n, hz, level, join, beta, force))
    tones = []
    for key, level, beta, force in [(43, .74, .109, .74), (48, .82, .106, .65),
                                    (52, .9, .104, .69), (57, .86, .110, .68)]:
        hz = 440*2**((key-69)/12)
        tones.extend([stroke(4*RATE, hz, level, False, beta, force), stroke(RATE, hz, 0)])
    levels = [.9, .85, .8, .8, .94, .94]
    pairs = [(.113, .61), (.106, .65), (.104, .74)]
    turns = [stroke(RATE, notes[1][1], level, i < len(levels)-1, *pairs[i//2])
             for i, level in enumerate(levels)]
    turns.append(stroke(RATE, notes[1][1], 0))
    return {NEW: melody, LONG: tones, REV: turns}


def render_once(name, events, feedback=False, *, v3=False):
    score = ''.join(' '.join(map(str, e))+'\n' for e in events).encode()
    i = np.arange(-128, 129)
    kernel = np.sinc(i*2*20000/(4*RATE))*np.kaiser(len(i), 10)
    kernel /= kernel.sum()
    require(not (feedback and v3), 'v3 comparison requires open-loop controls')
    command = ['.build/cello']
    if feedback:
        command.append('--feedback')
    if v3:
        command.append('--v3')
    start = perf_counter()
    result = subprocess.run(command, input=score, capture_output=True)
    require(result.returncode == 0, result.stderr.decode())
    raw = np.frombuffer(result.stdout, 'f')
    audio = np.convolve(raw, kernel, 'same')[::4].copy()
    elapsed = perf_counter()-start
    require(len(raw) == 4*sum(e[0] for e in events) and np.isfinite(raw).all(), name)
    data = np.array([list(map(float, row.split())) for row in result.stderr.splitlines()])
    require(len(data) == sum(e[2] > 0 for e in events), 'missing contact data')
    require((data[:, 1] >= 0).all() and (data[:, 2] > .03).all()
            and (data[:, 2] < .4).all() and data[:, 4].max() < .68, 'contact or travel')
    return audio, data, elapsed


def render(name, events, trials):
    times = []
    for trial in range(trials):
        audio, data, elapsed = render_once(name, events)
        times.append(elapsed)
        if trial:
            require(np.array_equal(first, audio), 'render changed')
        else:
            first = audio
    median = np.median(times)
    print(f'{name} {median:.3f} s ({min(times):.3f}–{max(times):.3f}), RTF {median*RATE/len(audio):.4f}')
    print(f'  first loaded slip {data[0,1]:.1f} ms, max stroke {data[:,4].max():.3f} m, '
          f'median slip {100*np.median(data[:,2]):.1f}%, '
          f'median releases/cycle {np.median(data[:,3]):.2f}')
    return first


def meter(audio):
    result = subprocess.run(['ffmpeg', '-hide_banner', '-nostats', '-f', 'f32le', '-ar',
                             str(RATE), '-ac', '1', '-i', '-', '-af', 'ebur128=peak=true',
                             '-f', 'null', '-'], input=audio.astype('<f4').tobytes(),
                            capture_output=True, check=True)
    summary = result.stderr.decode().split('Summary:')[-1]
    return tuple(float(re.search(rf'{key}:\s+([-\d.]+)', summary)[1]) for key in ('I', 'Peak'))


def decode(path):
    with wave.open(str(path), 'rb') as f:
        require(f.getparams()[:3] == (1, 2, RATE), f'{path} format')
        return np.frombuffer(f.readframes(f.getnframes()), '<i2')


def save(folder, name, pcm):
    path = folder / (name+'.wav')
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(pcm.tobytes())
    decoded = decode(path)
    require(np.array_equal(decoded, pcm), name+' PCM')
    x = decoded/32768
    loud, peak = meter(x)
    require(peak <= -3 and abs(x).max() < .71 and x.std() > .01, name+' levels')
    require(abs(x[-2400:]).max() < .001, name+' tail')
    print(f'{name} {len(x)/RATE:.1f} s, {loud:.1f} LUFS, {peak:.1f} dBTP, '
          f'{db(abs(x).max()):.2f} dBFS peak, {db(x.std()):.2f} dBFS AC RMS')
    return decoded, loud


def check(x, events):
    offset = 0
    values, rise = [], []
    for k, (n, hz, level, *_) in enumerate(events):
        note = x[offset:offset+n]
        if level:
            # Earliest strong autocorrelation peak, independent of target pitch.
            for j in range(2400, n-7199, 1200):
                frame = note[j:j+4800]
                actual, corr = pitch(frame)
                err = 1200*np.log2(actual/hz)
                rms = db(frame.std())
                require(abs(err) < 35 and corr > .65 and rms > -38,
                        f'stroke {k+1}, {(offset+j)/RATE:.3f}s {err:.1f} cents r={corr:.3f} {rms:.1f} dB')
                values.append((abs(err), corr, rms))
            rise.append(db(note[960:2400].std()/note[3840:7680].std()))
        else:
            require(abs(note[-2400:]).max() < .001, 'incomplete decay')
        offset += n
    require(offset == len(x), 'length')
    e, r, a = np.array(values).T
    print(f'  {len(e)} windows, worst {e.max():.1f} cents, min r={r.min():.3f}, '
          f'AC {a.min():.1f} to {a.max():.1f} dBFS, median 20–50 vs 80–160 ms {np.median(rise):+.1f} dB')


def spectrum(x):
    frames = x.reshape(-1, 2400)
    power = np.sum(abs(np.fft.rfft(frames*np.hanning(2400)))**2, axis=0)
    edges = [0, 120, 600, 1200, 2000, 3500, 6000, 24020]
    bands = [10*np.log10(power[a//20:b//20].sum()/power.sum()) for a, b in zip(edges, edges[1:])]
    print('  dB relative to total, bands at 120/600/1200/2000/3500/6000 Hz', np.round(bands, 1))
    return bands


def main(folder, trials):
    events = scores()
    old = decode(BASE/'01-BEAU-reference.wav')/32768
    audio = {name: render(name, score, trials) for name, score in events.items()}
    # Match entire melodies, then apply the same headroom trim to all files.
    audio[OLD] = old * 10**((meter(audio[NEW])[0]-meter(old)[0])/20)
    gain = 10**((-4-max(meter(x)[1] for x in audio.values()))/20)
    print(f'New gain {gain:.7f}, old gain {gain*audio[OLD].std()/old.std():.7f}')
    clips, loudness, bands = {}, {}, {}
    for name in [OLD, NEW, LONG, REV]:
        y = np.rint(32768*gain*audio[name])
        require(abs(y).max() < 32767, 'overload')
        clips[name], loudness[name] = save(folder, name, y.astype('<i2'))
        x = clips[name]/32768
        check(x, events.get(name, events[NEW]))
        bands[name] = spectrum(x)
        if name == LONG:
            for start in range(0, 20*RATE, 5*RATE):
                levels = [db(x[start+t:start+t+RATE//2].std())
                          for t in [RATE//4, 2*RATE, 7*RATE//2]]
                print('  early, middle and end (dBFS)', np.round(levels, 1))
                require(levels[1] > max(levels[0], levels[2])+2, 'missing swell')
        if name == REV:
            dips = [db(x[i-720:i+720].std()/x[i-7200:i-2400].std()) for i in range(RATE, 6*RATE, RATE)]
            require(min(dips) > -14, 'bow change dropout')
            print('  30 ms reversal vs prior sustain (dB)', np.round(dips, 1))
    require(abs(loudness[OLD]-loudness[NEW]) <= .2, 'unmatched loudness')
    require(bands[NEW][3] < bands[OLD][3]-5, 'midrange concentration')
    pair = np.concatenate([clips[OLD], np.zeros(2*RATE, '<i2'), clips[NEW]])
    decoded, _ = save(folder, PAIR, pair)
    require(np.array_equal(decoded[:20*RATE], clips[OLD]) and not decoded[20*RATE:22*RATE].any()
            and np.array_equal(decoded[22*RATE:], clips[NEW]), 'comparison')
    print('Original ALN, same band analysis')
    spectrum(decode(BASE/'02-original-ALN.wav')/32768)


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=OUT) as tmp:
        main(Path(tmp), 3)
        for path in Path(tmp).glob('*.wav'):
            path.replace(OUT/path.name)
    print(OUT)
