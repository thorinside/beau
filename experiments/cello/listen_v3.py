"""Fresh dry v3/v2 renders. Keep the original v2 WAVs as independent controls."""
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

import listen_cello as ref

OUT = ref.ROOT / 'cello-v3'
PROGRAM = [(ref.NEW, 'Three-Blind-Mice'), (ref.REV, 'bow-reversals'), (ref.LONG, 'sustains')]
RATE = ref.RATE
require = ref.require


def benchmark(name, events):
    takes, times = {}, {2: [], 3: []}
    for trial in range(3):
        for version in ([3, 2] if trial % 2 == 0 else [2, 3]):
            audio, data, elapsed = ref.render_once(name, events, v3=version == 3)
            times[version].append(elapsed)
            if trial:
                x, stats = takes[version]
                require(np.array_equal(x, audio) and np.array_equal(stats, data), 'changed render')
            else:
                takes[version] = (audio, data)
    require(np.array_equal(takes[3][1][:, [0, 4]], takes[2][1][:, [0, 4]]), 'changed travel')
    for version in (3, 2):
        audio, data = takes[version]
        median = np.median(times[version])
        print(f'v{version} seconds {np.round(times[version], 3)}, median {median:.3f}, '
              f'RTF {median*RATE/len(audio):.4f}, first slip {data[0,1]:.2f} ms, '
              f'median slip {100*np.median(data[:,2]):.2f}%, '
              f'releases/cycle {np.median(data[:,3]):.2f}, max {max(data[:,3]):.2f}')
    print(f'cost ratio {np.median(times[3])/np.median(times[2]):.2f}x')
    return takes[3][0], takes[2][0]


def dynamics(name, x):
    if name == ref.LONG:
        for start in range(0, len(x), 5*RATE):
            a, b, c = [ref.db(x[start+t:start+t+RATE//2].std())
                       for t in (RATE//4, 2*RATE, 7*RATE//2)]
            print(f'  swell +{b-a:.2f}, fall {c-b:.2f} dB')
            require(b > max(a, c)+2, 'missing swell')
    if name == ref.REV:
        dips = [ref.db(x[i-720:i+720].std()/x[i-7200:i-2400].std())
                for i in range(RATE, 6*RATE, RATE)]
        print('  turns (dB)', np.round(dips, 2))
        require(min(dips) > -5 and max(dips) < 2, 'bow change dropout or spike')


def export(folder):
    scores = ref.scores()
    for index, (name, label) in enumerate(PROGRAM, 1):
        print(label, flush=True)
        events = scores[name]
        new, old = benchmark(name, events)
        baseline = ref.decode(ref.OUT / (name+'.wav'))
        require(np.array_equal(np.rint(old*10**(-3.9/20)*32768), baseline),
                'fresh v2 differs from preserved PCM')
        target, peak = ref.meter(baseline/32768)
        trim = target - ref.meter(new)[0]
        scaled = np.rint(new * 10**(trim/20) * 32768)
        require(abs(scaled).max() < 32767, 'overload')
        print(f'v3 trim {trim:+.1f} dB')
        current, loudness = ref.save(folder, f'{index+3:02d}-v3-{label}', scaled.astype('<i2'))
        require(abs(target-loudness) <= .11, 'loudness mismatch')
        for version, pcm in [(3, current), (2, baseline)]:
            x = pcm/32768
            if version == 2:
                print(f'v2 {target:.1f} LUFS, {peak:.1f} dBTP, '
                      f'{ref.db(abs(x).max()):.2f} dBFS peak, {ref.db(x.std()):.2f} dBFS AC RMS')
                require(peak <= -3 and abs(x).max() < .71, 'v2 peak')
            ref.check(x, events)
            dynamics(name, x)
            ref.spectrum(x)
        pair = np.concatenate((current, np.zeros(2*RATE, '<i2'), baseline))
        decoded, _ = ref.save(folder, f'{index:02d}-{label}-v3-then-v2', pair)
        require(np.array_equal(decoded[:len(current)], current)
                and not decoded[len(current):-len(baseline)].any()
                and np.array_equal(decoded[-len(baseline):], baseline), 'comparison segments')


if __name__ == '__main__':
    OUT.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=OUT) as tmp:
        export(Path(tmp))
        for path in Path(tmp).glob('*.wav'):
            path.replace(OUT/path.name)
