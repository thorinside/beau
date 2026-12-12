"""Audition one pressure loop against the unchanged dry reference."""
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from listen_cello import (LONG, NEW, OUT, RATE, REV, ROOT, check, db, decode, meter,
                          render_once, require, save, scores)

DEST = ROOT / 'cello-feedback'
GAIN = 10**(-3.9/20)  # Fixed reference gain for both takes, before PCM quantization.


def compare(name, events):
    # Warm both paths, then alternate which one goes first.
    runs = [render_once(name, events, enabled) for enabled in (False, True)]
    times = np.empty((8, 2))
    for k in range(len(times)):
        for enabled in (k % 2, 1-k % 2):
            audio, data, times[k, enabled] = render_once(name, events, enabled)
            require(np.array_equal(audio, runs[enabled][0]) and
                    np.array_equal(data, runs[enabled][1]), 'nonrepeatable render')
    seconds = len(audio)/RATE
    off, on = np.median(times, axis=0)
    print(f'{name} {seconds:g}s: off {off:.4f}s on {on:.4f}s, RTF {off/seconds:.5f} '
          f'{on/seconds:.5f}, overhead {100*(on/off-1):+.2f}%')
    print('  times (s)', np.round(times.T, 4))

    base, live = (r[1] for r in runs)
    require(np.array_equal(base[:, [0, 4]], live[:, [0, 4]]), 'stroke/travel changed')
    active = np.array([e[0] > .3*RATE for e in events if e[2]])
    lo, hi, rms, delta = live[:, 5:].T
    require(np.isfinite(live).all() and lo.min() >= -.03 and hi.max() <= .03 and
            (rms[active] > 0).all() and (delta[active] > 0).all() and
            not live[~active, 5:].any(), 'invalid pressure corrections')
    print(f'  {active.sum()} adjusted strokes, {100*lo.min():+.3f} to {100*hi.max():+.3f}%, '
          f'peak {1000*delta.max():.3f} mN')
    if name != NEW:
        print('  stroke, off/on slip %, off/on releases/cycle, min/max/RMS %, peak mN')
        print(np.round(np.c_[live[:, 0], 100*base[:, 2], 100*live[:, 2], base[:, 3],
                             live[:, 3], 100*live[:, 5:8], 1000*delta], 4))
    pcm = []
    for audio, _, _ in runs:
        y = np.rint(32768*GAIN*audio)
        require(abs(y).max() < 32767, 'overload')
        pcm.append(y.astype('<i2'))
        x = pcm[-1]/32768
        loud, peak = meter(x)
        require(peak <= -3, 'insufficient headroom')
        print(f'  {loud:.1f} LUFS, {peak:.1f} dBTP')
        check(x, events)
    require(np.array_equal(pcm[0], decode(OUT/(name+'.wav'))), 'off differs from reference')
    require(np.array_equal(pcm[0][:7200], pcm[1][:7200]), 'first attack changed')
    return pcm, times


def audition(folder):
    suite = scores()
    results = {name: compare(name, events) for name, events in suite.items()}
    total = sum(times for _, times in results.values())
    off, on = np.median(total, axis=0)
    print(f'47s combined: {off:.4f}s, {on:.4f}s, {100*(on/off-1):+.2f}%')
    takes, levels = [], []
    for i, label in enumerate(('01-off', '02-on')):
        # Keep the exact phrase, noise history and vibrato phase of the reference.
        tone = results[LONG][0][i][10*RATE:15*RATE]
        turns = results[REV][0][i]
        pcm, loud = save(folder, label, np.concatenate([tone, turns]))
        check(pcm/32768, suite[LONG][4:6] + suite[REV])
        takes.append(pcm)
        levels.append([loud, meter(tone/32768)[0], meter(turns/32768)[0]])
        print('  whole, E3, D3 LUFS', levels[-1])
        swell = [db(tone[j:j+RATE//2].std()/32768) for j in (RATE//4, 2*RATE, 7*RATE//2)]
        dips = [db(turns[j-720:j+720].std()/turns[j-7200:j-2400].std())
                for j in range(RATE, 6*RATE, RATE)]
        require(swell[1] > max(swell[0], swell[2])+2 and min(dips) > -14, 'lost gesture')
        print('  swell dBFS', np.round(swell, 2), 'reversals dB', np.round(dips, 2))
    require(abs(np.diff(levels, axis=0)).max() <= .2, 'unmatched loudness')
    for start, end in [(0, 5), (5, 12)]:
        a, b = (take[start*RATE:end*RATE].astype(float) for take in takes)
        require(np.array_equal(a[:7200], b[:7200]), 'attack changed in excerpt')
        require(not np.array_equal(a, b), 'no effect on sound')
        print(f'  {start}–{end}s difference RMS {db((a-b).std()/32768):.2f} dBFS')
    pair = np.concatenate([takes[0], np.zeros(RATE, '<i2'), takes[1]])
    save(folder, '00-off-then-on', pair)


if __name__ == '__main__':
    DEST.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=DEST) as tmp:
        audition(Path(tmp))
        for path in Path(tmp).glob('*.wav'):
            path.replace(DEST/path.name)
    print(DEST)
