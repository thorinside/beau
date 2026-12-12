# Three Blind Mice on BEAU

Start with [the 64-second comparison](00-Three-Blind-Mice-comparison.wav).
Each take lasts 20 seconds, including a half-second release tail. Two
seconds of digital silence separate the takes. The opening descending
E–D–C repeats more softly. Compare the held E at 5 seconds into each
take, the quicker upper-register strokes at 8 seconds and the final
1.5-second C at 18 seconds.

| Start | Take | Sample peak | RMS | Median render time | Real-time factor |
|---|---|---:|---:|---:|---:|
| 0:00 | [BEAU reference](01-BEAU-reference.wav) | −3.02 dBFS | −16.28 dBFS | 145.07 ms | 0.00725 |
| 0:22 | [Original ALN](02-original-ALN.wav) | −3.00 dBFS | −16.17 dBFS | 134.00 ms | 0.00670 |
| 0:44 | [Lookup + Newton](03-lookup-Newton.wav) | −3.02 dBFS | −16.28 dBFS | 140.95 ms | 0.00705 |

Local listening paths for this run

```text
/Users/nealsanche/nosuch/aln-bow-worktrees/compression/listening/three-blind-mice/00-Three-Blind-Mice-comparison.wav
/Users/nealsanche/nosuch/aln-bow-worktrees/compression/listening/three-blind-mice/01-BEAU-reference.wav
/Users/nealsanche/nosuch/aln-bow-worktrees/compression/listening/three-blind-mice/02-original-ALN.wav
/Users/nealsanche/nosuch/aln-bow-worktrees/compression/listening/three-blind-mice/03-lookup-Newton.wav
```

## Reproduce

From the repository root with Make, C++17, Python 3 and NumPy, run

```sh
make -C experiments/compression test listen
```

The target trains the models, times the renders and replaces these four
WAVs after verification. It needs no other checkout, network or audio
device. The [score and verifier](../../experiments/compression/listen.py)
arrange the [traditional public-domain melody](https://pianumero.com/song/three-blind-mice)
for a single string in C major, C3 to C4, at 120 bpm.

## What is being compared

The [renderer](../../experiments/compression/listen.cpp) uses the original
[compression experiment's contact models](../../experiments/compression/contact.hpp)
unchanged. Its physical reference is `Solve` (four Newton iterations on the
implicit velocity-weakening law). The ALN is the original 140-byte `Tree`
without correction. `Corrected<Small>` uses the 7 × 5 table plus one Newton
step. The separate friction experiment uses a different hysteretic law.
The compression models were trained on the implicit law, so that is the
reference throughout this comparison.

The compression benchmark had only a fixed-delay test loop. This musical
render adapts BEAU's two-arm traveling-wave string from
`b3ea983:experiments/friction/model.hpp` to normalized 2Z = 1 and a
fractional finger delay. Each independent string starts at rest and
retains its state through the performance. Each sample's returning waves
determine slip. Contact corrects both outgoing waves, which reflect with
loss and return to the bow. The bridge round trip is 34 samples. The
other arm completes the instantaneous pitch period. Maximum absolute
relative velocity was 2.765 or less, within the 3.0 model limit.

All three passes compute the same open-loop controls from note and sample
index. Bow direction alternates, speed and pressure swell together, and a
4 ms onset gives way to a 42 ms release with finger damping at note changes.
Vibrato enters after 160 ms and rises to about ±9 cents at 5.4 Hz.
A longer initial attack weakened short notes. Adjusting bow position and
pressure also resolved octave errors on sustained notes in development.

The output combines the string's bridge force with nine times the modeled
bridge velocity, then removes DC and rolls off the top end. This fixed
mix retains harmonics above the body's 1.6 kHz taper. The 126-mode body
runs continuously from bridge force. Its response is one-way, with string
feedback at the bow. This is a synthetic pickup perspective. Acoustic
cello fidelity, microphone radiation and perceived similarity remain
unverified. The [nominal coefficients](../../experiments/compression/nominal.csv)
are frequency, loss and bridge residue from this exact extraction

```sh
git show 73a5941:experiments/body/results/teacher.csv | awk -F, '$1==1 {print $2","$3","$4}'
```

## Verification and timing

- One linear gain of 0.539885860 across all mono 48 kHz PCM16 files
  put the highest sample at −3 dBFS. There is no per-take normalization
  or limiting. The comparison measured −16.52 dBFS RMS. FFmpeg's
  oversampled EBU R128 check reported −3.0 dBTP on all four files.
- The exporter checks finite renders, reads the PCM back, verifies frame
  counts (960,000 per take and 3,072,000 joined), levels, release decay,
  distinct takes, exact order, sample equality and silent gaps.
- For each take, normalized autocorrelation estimates pitch independently
  over 246 overlapping 100 ms windows covering all 48 notes, omitting
  50 ms at each edge. The earliest strong peak from 80 to 600 samples
  gets parabolic refinement. All 738 windows passed. Worst deviation
  from equal temperament was 6.2 cents, minimum correlation 0.918 and
  lowest AC RMS −24.3 dBFS. Acceptance limits are 35 cents, 0.65 and
  −36 dBFS respectively.
- Relative to the decoded reference RMS, the sample-aligned difference
  measured −8.87 dB for ALN and −84.90 dB for lookup + Newton. This
  includes phase drift. It does not establish which differences a
  listener can hear.
- Apple M1 Max, Apple Clang 21.0.0, `-O3 -ffp-contract=off`. One warm-up
  per method followed by six rotated trials. Wall time divided by 20 s
  includes gesture generation, contact, propagation, body, filtering and
  output buffering. Training, file I/O, gain and offline checks are
  excluded. Observed ranges in milliseconds were 144.92–145.54,
  133.92–137.81 and 138.99–142.82 in listening order. All repeats matched,
  and a rebuild reproduced the four WAVs byte for byte on this Mac.
  Toolchains and math libraries can change feedback trajectories.
  No device playback, hardware timing or real-time deadline test was run.
