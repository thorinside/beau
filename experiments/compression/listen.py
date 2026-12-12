from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import wave

import numpy as np

RATE = 48000
C, D, E, F, G, A, B, C4 = 48, 50, 52, 53, 55, 57, 59, 60
# MIDI key, eighths at 120 bpm, bow dynamic
score = [
    (E,2,.90), (D,2,.84), (C,4,.91),
    (E,2,.77), (D,2,.72), (C,4,.77),
    (G,2,.91), (F,1,.81), (F,1,.73), (E,4,.84),
    (G,2,.82), (F,1,.73), (F,1,.69), (E,2,.76), (E,1,.76), (G,1,.86),
    (C4,2,.96), (C4,1,.88), (B,1,.87), (A,1,.84), (B,1,.88), (C4,1,.95), (G,1,.87),
    (G,2,.81), (G,1,.78), (C4,1,.89),
    (C4,2,.94), (C4,1,.85), (B,1,.85), (A,1,.82), (B,1,.85), (C4,1,.92), (G,1,.81),
    (G,3,.75), (G,1,.79),
    (C4,2,1.), (C4,1,.93), (B,1,.92), (A,1,.87), (B,1,.90), (C4,1,.98), (G,1,.87),
    (G,2,.84), (G,1,.81), (F,1,.77),
    (E,2,.86), (D,2,.78), (C,6,.82),
]
notes = [(RATE//4*eighths, 440*2**((key-69)/12), level) for key, eighths, level in score]
notes.append((RATE//2, notes[-1][1], 0))  # ring out
frames = sum(n for n, _, _ in notes)
folder = Path('../../listening/three-blind-mice').resolve()
takes = {'solve': '01-BEAU-reference', 'aln': '02-original-ALN', 'lookup': '03-lookup-Newton'}
gap = np.zeros(2*RATE, dtype='<i2')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def db(ratio):
    return 20*np.log10(max(ratio, 1e-12))


def export(directory, name, pcm):
    path = directory / (name + '.wav')
    with wave.open(str(path), 'wb') as stream:
        stream.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        stream.writeframes(pcm.tobytes())
    with wave.open(str(path), 'rb') as stream:
        require(stream.getparams()[:4] == (1, 2, RATE, len(pcm)), f'{name} format or duration')
        decoded = np.frombuffer(stream.readframes(len(pcm)), dtype='<i2')
    require(np.array_equal(decoded, pcm), f'{name} PCM mismatch')
    audio = decoded.astype(float)/32768
    peak = np.max(np.abs(audio))
    require(np.isfinite(audio).all() and peak < .71 and audio.std() > .02, f'{name} levels')
    print(f'{folder / path.name}  {len(audio)/RATE:.2f} s  peak {db(peak):.2f}  RMS {db(np.sqrt(np.mean(audio**2))):.2f} dBFS')
    return decoded


def pitch(window):
    # Normalized autocorrelation. Choose a period without consulting the score.
    x = window - window.mean()
    lags = np.arange(602)
    corr = np.fft.irfft(abs(np.fft.rfft(x, 16384))**2)[:len(lags)]
    energy = np.r_[0., np.cumsum(x*x)]
    similarity = 2*corr / (energy[len(x)-lags]+energy[-1]-energy[lags]+1e-20)
    peaks = np.flatnonzero((similarity[1:-1] > similarity[:-2]) &
                           (similarity[1:-1] >= similarity[2:])) + 1
    peaks = peaks[peaks >= 80]
    require(len(peaks), 'no pitch peak')
    strongest = max(similarity[peaks])
    require(strongest > 0, 'no periodicity')
    k = peaks[np.argmax(similarity[peaks] >= .92*strongest)]
    a, b, c = similarity[k-1:k+2]
    return RATE/(k+.5*(c-a)/(2*b-a-c)), b


def check_notes(pcm):
    audio = pcm.astype(float)/32768
    offset = 0
    errors, levels, strengths = [], [], []
    hop = RATE//20
    for index, (length, hz, _) in enumerate(notes[:-1], 1):
        require(length >= 4*hop, f'note {index} too short for analysis')
        # Overlapping 100 ms windows throughout the sounded part of each note.
        for start in range(offset+hop, offset+length-3*hop+1, hop):
            window = audio[start:start+2*hop]
            measured, strength = pitch(window)
            cents = 1200*np.log2(measured/hz)
            level = db(window.std())
            require(abs(cents) < 35 and strength > .65 and level > -36,
                    f'note {index} at {start/RATE:.3f}s expected {hz:.1f} Hz, got {measured:.1f} Hz, '
                    f'{cents:.1f} cents, correlation {strength:.3f}, AC {level:.1f} dBFS')
            errors.append(abs(cents))
            levels.append(level)
            strengths.append(strength)
        offset += length
    require(np.max(abs(audio[-2400:])) < .001, 'tail cut short')
    print(f'  {len(score)} notes, {len(errors)} windows, max error {max(errors):.1f} cents, '
          f'min correlation {min(strengths):.3f}, AC RMS {min(levels):.1f} to {max(levels):.1f} dBFS')


def render(directory):
    events = ''.join(f'{n} {hz} {a}\n' for n, hz, a in notes)
    subprocess.run(['.build/listen'], input=events, text=True, check=True)
    raw = [np.fromfile(Path('.build')/key, dtype=np.float32).astype(float) for key in takes]
    for x in raw:
        require(len(x) == frames and np.isfinite(x).all() and x.std() > 0, 'invalid render')
    gain = 10**(-3/20) / max(np.max(np.abs(x)) for x in raw)
    print(f'Common gain {gain:.9f}')
    clips = []
    for name, x in zip(takes.values(), raw):
        pcm = np.rint(x*gain*32768).astype('<i2')
        decoded = export(directory, name, pcm)
        check_notes(decoded)
        require(all(not np.array_equal(decoded, other) for other in clips), 'duplicate take')
        if clips:
            ref = clips[0].astype(float)
            relative = np.linalg.norm(decoded-ref) / np.linalg.norm(ref)
            print(f'  RMS difference relative to reference {db(relative):.2f} dB')
        clips.append(decoded)
    joined = np.concatenate([clips[0], gap, clips[1], gap, clips[2]]).astype('<i2')
    result = export(directory, '00-Three-Blind-Mice-comparison', joined)
    for i, clip in enumerate(clips):
        start = i*(frames+len(gap))
        require(np.array_equal(result[start:start+frames], clip), 'comparison order')
        if i:
            require(not result[start-len(gap):start].any(), 'non-silent pause')


if __name__ == '__main__':
    folder.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=folder) as temp:
        render(Path(temp))
        for path in Path(temp).glob('*.wav'):
            path.replace(folder / path.name)
