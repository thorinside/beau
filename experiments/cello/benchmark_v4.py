"""Run after make v4. Timed renderer contains no stage timers."""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

import numpy as np

from listen_v4 import OUT, PROGRAM, RATE, check_take, ref, render, require, verify


def measure(folder):
    suite = ref.scores()
    references = {}
    for index, (name, label, *_) in enumerate(PROGRAM, 4):
        references[name] = ref.decode(OUT/f'{index:02d}-v4-{label}.wav')
    path = folder/'timed.wav'
    times = np.zeros((3, len(PROGRAM)))
    for i in range(3):
        for j in np.roll(np.arange(len(PROGRAM)), i):
            name = PROGRAM[j][0]
            print(name)
            pcm, _, times[i, j] = render(suite[name], 1, path)
            require(np.array_equal(pcm, references[name]), 'render changed')
    total = sum(len(x) for x in references.values())/RATE
    print('trial seconds', times, 'totals', times.sum(axis=1))
    print('medians', np.median(times, axis=0), 'total median', np.median(times.sum(axis=1)),
          'wall/audio', np.median(times.sum(axis=1))/total)
    for name, *_ in PROGRAM:
        print(name)
        pcm, _, _ = render(suite[name], 1, path, '.build/profile')
        require(np.array_equal(pcm, references[name]), 'profiling changed PCM')


def controls(folder):
    suite = ref.scores()
    excerpts = []
    for index, (name, label, *_) in enumerate(PROGRAM, 4):
        print(name)
        live = ref.decode(OUT/f'{index:02d}-v4-{label}.wav')
        takes = [live]
        # The half setting is auditioned on E3 and the turns. Exercise
        # the full half-Player melody separately with the same strict gates.
        for amount in ((.25, 0) if name == ref.NEW else (.5, 0)):
            pcm, _, _ = render(suite[name], amount, folder/'control.wav')
            check_take(name, suite[name], pcm)
            # Allow the noncausal offline FIR to straddle the change.
            require(np.array_equal(live[:7100], pcm[:7100]) and not np.array_equal(live, pcm),
                    'unexpected Player onset')
            takes.append(pcm)
        if name == ref.LONG:
            excerpts = [x[10*RATE:15*RATE] for x in takes]
        if name == ref.REV:
            segments = [np.concatenate([a, b]) for a, b in zip(excerpts, takes)]
            gap = np.zeros(RATE, '<i2')
            comparison = np.concatenate([segments[0], gap, segments[1], gap, segments[2]])
            stem = '07-Player-full-half-off'
            ref.save(folder, stem, comparison)
            verify(folder/(stem+'.wav'), comparison)
    path = folder/(stem+'.wav')
    path.replace(OUT/path.name)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('mode', choices=['measure', 'controls', 'half-melody'])
    mode = parser.parse_args().mode
    with TemporaryDirectory(dir=OUT) as tmp:
        if mode == 'half-melody':
            melody = ref.scores()[ref.NEW]
            pcm, _, _ = render(melody, .5, Path(tmp)/'half.wav')
            check_take(ref.NEW, melody, pcm)
        elif mode == 'controls':
            controls(Path(tmp))
        else:
            measure(Path(tmp))
