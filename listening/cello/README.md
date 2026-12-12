# BEAU • dry cello audition

Start with [Three Blind Mice, old then new](00-Three-Blind-Mice-old-then-new.wav).
The first 20 seconds are the old physical reference. The new cello starts at
**0:22** after two seconds of silence. Both use the same 48 notes, dynamics
from the score, 120 bpm tempo and half-second ring-out. Each measures
−17.7 LUFS. Leave playback gain fixed.

| File | Listen for |
| --- | --- |
| [Old BEAU](01-old-BEAU.wav) and [new cello](02-new-cello.wav) | Switch at matched times. Try the first E–D–C, the held E at 5 s, repeated C4 at 8 s, B3 at 8.75 s and the final C at 18 s. Does the new attack catch and then sing? Does the upper register still quack or has it gone too dark? |
| [Long tones](03-long-tones.wav) | G2, C3, E3, A3 start at 0, 5, 10, 15 s. Each gets one four-second bow and a second of space. Listen for weight building under the swell, changes in grain and any periodic flutter. G2 has no vibrato. |
| [Bow reversals](04-bow-reversals.wav) | Six one-second D3 strokes, alternating without lifting. Direction changes at 1, 2, 3, 4 and 5 s. Each successive pair uses more nominal force and moves closer to the bridge. Listen for a change of grip, clicks or a gap. |

These are offline simulations. No samples excite the model and there is no
room, reverb, direct pickup blend, added output noise, limiter or per-note
gain. The instrument and gestures both changed. This comparison cannot
isolate one parameter or establish perceived realism without listening.

## What changed and why

The [old player](../../experiments/compression/listen.cpp) shares its
string, bow gestures and output across the Newton, ALN and lookup contacts.
It always sends the bridge reflection back after 34 samples. At 48 kHz
that gives a short-arm repeat frequency near 1.41 kHz. Its output also
includes dry bridge force alongside a one-way mobility response. This
makes a shared coloration plausible. The repeat frequency alone does
not prove its cause.

The [new model and sources](../../experiments/cello/README.md) describe
the hysteretic contact, twist, dispersion, bridge feedback and synthetic
radiation. The new reference runs the contact equations directly. The
existing ALN approximates a different, memoryless law.

Decoded 50 ms Hann windows, no overlap, summed squared FFT magnitudes,
dB relative to each full take's total power:

| Take | 120–600 Hz | 600–1200 Hz | 1.2–2 kHz | 2–3.5 kHz | 3.5–6 kHz | >6 kHz |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Old reference | −3.9 | −9.6 | −4.1 | −10.9 | −21.4 | −31.9 |
| Original ALN | −4.3 | −9.3 | −4.0 | −10.1 | −20.7 | −31.0 |
| New reference | −1.0 | −9.2 | −13.4 | −15.6 | −28.4 | −41.6 |

The old ALN has 0.9 dB more relative power above 6 kHz than the old
reference. That is consistent with a small brightness change. It does
not identify audible fizz or aliasing. The much larger shared 1.2–2 kHz
concentration fell from about 39% to 4.6% of total power. The new sound
could also have lost too much edge. Please check the short notes.

## Recorded checks

The [exporter](../../experiments/cello/listen_cello.py) reads the preserved
[old Solve WAV](../three-blind-mice/01-BEAU-reference.wav), matches integrated
loudness to the new tune, then trims all files together for true peak.
Old PCM gain was 0.7943282 and all new renders used 0.6382635. All files
are mono 48 kHz PCM16. The decoded comparison contains both complete
scaled takes in order, sample for sample, with 96,000 zero samples between.

| File | LUFS | dBTP | Sample peak dBFS | AC RMS dBFS | Windows | Worst cents | Lowest correlation |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Old | −17.7 | −5.0 | −5.02 | −18.28 | 444 | 6.4 | .910 |
| New | −17.7 | −5.6 | −5.62 | −17.27 | 444 | 11.1 | .772 |
| Tones | −15.8 | −4.0 | −4.01 | −15.89 | 612 | 11.5 | .806 |
| Reversals | −17.2 | −7.6 | −7.63 | −17.08 | 198 | 10.8 | .923 |
| Joined | −17.7 | −5.0 | −5.02 | −17.96 | identical segments | | |

- Independent normalized autocorrelation on decoded 100 ms windows at
  25 ms hops, excluding 50 ms at either end of each stroke. Each must
  be within 35 cents of equal temperament, correlation above .65 and AC
  RMS above −38 dBFS. Lowest new window was −24.8 dBFS. Each rest ended
  below −60 dBFS peak over its final 50 ms. These checks allow intended
  onset irregularity and vibrato. They do not establish single-slip motion.
- Median 20–50 ms level relative to 80–160 ms across melody strokes rose
  from −7.0 to −3.9 dB. This includes carryover. First loaded release
  from rest was 10.5 ms on the new melody. All five reversal windows
  (±15 ms) fell just 1.1–2.5 dB below the preceding 150–50 ms. The four
  long strokes grew 4.7–8.7 dB between 0.25–0.75 and 2–2.5 seconds and
  receded 5.4–6.6 dB by the final half-second.
- Three identical renders per new file, with medians of 0.877 s for
  20 s of melody, 0.831 s for 20 s of tones and 0.308 s for 7 s of
  reversals. Wall/audio ratios were 0.0438, 0.0416 and 0.0441. Includes
  process launch, control generation, synthesis, pipe transfer and FIR
  decimation. Excludes metering, encoding and verification. Apple M1 Max,
  Apple Clang 21, Python 3.15, NumPy 2.5.5 and FFmpeg 9.1. Rebuild matched
  all five SHA-256 hashes locally. Other toolchains can change trajectories.

Run `make -C experiments/cello listen` from the worktree root. This requires
Make, C++17, Python 3, NumPy and FFmpeg with the ebur128 filter. The command
tests the model and stages fresh WAVs before replacing only this set.
