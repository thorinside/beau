"""Offline end-to-end timing on a common validation score, separate from callback timing."""
from time import perf_counter
import subprocess
import wave
import numpy as np
from run import fir, folder, manifest, ref, R


def trial(mode):
    p = manifest['leaps']
    score = ''.join(' '.join(map(str, e))+'\n' for e in p['events']).encode()
    start = perf_counter()
    program = (['.build/rollout', 'checkpoints/selected.txt'] if mode == 'compact'
               else ['.build/solver', '--player'])
    kwargs = {} if mode != 'root' else dict(env={'NETWORK':'checkpoints/root2.txt'})
    result = subprocess.run(program+[str(p['player'])], input=score, capture_output=True,
                            check=True, **kwargs)
    signal = np.frombuffer(result.stdout, 'f')
    if mode != 'compact':
        signal = np.convolve(signal, fir, 'same')[::4]*10**(-4/20)
    assert np.isfinite(signal).all() and abs(signal).max() < 1
    path = folder/'bench.wav'
    pcm = np.rint(signal.astype(float)*32768).astype('<i2')
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, R, 0, 'NONE', ''))
        f.writeframes(pcm.tobytes())
    elapsed = perf_counter()-start
    assert np.array_equal(pcm, ref.decode(path))
    if mode == 'exact':
        assert np.array_equal(pcm, np.load(folder/'leaps.npz')['pcm'])
    return elapsed, float(signal.std())


modes = ['exact', 'root', 'compact']
for mode in modes:
    trial(mode)
times = {m:[] for m in modes}
for i in range(3):
    for mode in modes[i:]+modes[:i]:
        seconds, rms = trial(mode)
        print(i, mode, seconds, rms, flush=True)
        times[mode].append(seconds)
for m in modes:
    print(m, 'median seconds per audio second', np.median(times[m])/2)
