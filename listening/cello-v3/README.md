# Dry cello audition · v3 first, v2 second

Start with [the five bow changes](02-bow-reversals-v3-then-v2.wav).
Leave playback gain fixed. Each WAV plays the **new v3**, two seconds of
digital silence, then the **second cello from d57e106**. The original v2
takes remain available separately.

| Matched pair | v3 begins | v2 begins | Separate takes |
| --- | --- | --- | --- |
| [Three Blind Mice](01-Three-Blind-Mice-v3-then-v2.wav) | 0:00 | 0:22 | [v3](04-v3-Three-Blind-Mice.wav) · [v2](../cello/02-new-cello.wav) |
| [Bow reversals](02-bow-reversals-v3-then-v2.wav) | 0:00 | 0:09 | [v3](05-v3-bow-reversals.wav) · [v2](../cello/04-bow-reversals.wav) |
| [Sustains](03-sustains-v3-then-v2.wav) | 0:00 | 0:22 | [v3](06-v3-sustains.wav) · [v2](../cello/03-long-tones.wav) |

- **Turns** — six joined D3 strokes, one second each. Compare the grip
  through 1–5 s and 10–14 s. Pay attention to the fifth stroke at 4 s
  and 13 s. V3 has more small releases there.
- **Tune** — compare the response to the quiet D at 2.5 and 24.5 s,
  and the quick B3 at 9.25 and 31.25 s. V3 has about 3 dB more relative
  energy in the 2–3.5 kHz band. Listen for clarity or excess bite.
- **Sustains** — G2, C3, E3, A3 at 0, 5, 10, 15 s and 22, 27, 32, 37 s.
  Listen for a change in grain over each four-second swell. E3 has a
  smaller rise in v3 and more releases per cycle.

[How the bridge works and why](../../experiments/cello/V3.md) ·
[Render and verify](../../experiments/cello/listen_v3.py)

Both use identical scripted strokes, seed, bow contact, pitch trajectories
and filtering. Player pressure feedback is off. The new 416-mode body
couples two directions at each of four string notches. All audio comes
from solver motion. No samples excite the model, and there is no room,
reverb, compressor, limiter, per-note gain or training.

## Decoded files

Mono 48 kHz PCM16. Constant v3 trims for tune, turns and sustains were
−3.1, −2.9 and −3.2 dB respectively. Each matches its v2 counterpart to
the displayed precision of FFmpeg's EBU R128 meter. All three fresh v2
renders at the original −3.9 dB gain reproduced the archived PCM exactly.
Python wave and an independent FFmpeg decode confirmed the two full takes
and 96,000 intervening zeros in every pair.

| Take | LUFS | True peak dBTP | Sample peak dBFS | AC RMS dBFS | Worst cents | Min correlation |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Tune v3 | −17.7 | −5.1 | −5.08 | −17.42 | 11.5 | .717 |
| Tune v2 | −17.7 | −5.6 | −5.62 | −17.27 | 11.1 | .772 |
| Turns v3 | −17.2 | −6.9 | −6.91 | −17.18 | 11.3 | .889 |
| Turns v2 | −17.2 | −7.6 | −7.63 | −17.08 | 10.8 | .923 |
| Sustains v3 | −15.8 | −3.7 | −3.72 | −16.07 | 11.3 | .741 |
| Sustains v2 | −15.8 | −4.0 | −4.01 | −15.89 | 11.5 | .806 |

The same independent autocorrelation estimator checked 444 tune, 198 turn
and 612 sustain windows per model. Each window spans 100 ms at 25 ms hops,
excluding the first and last 50 ms of each stroke. All passed the existing
35-cent, .65 correlation and −38 dBFS AC RMS limits. V3's lowest level
was −24.0 dBFS. Rest tails peaked below −60 dBFS over the last 50 ms.
The checks leave short transients and subjective realism open to audition.

| Gesture in order | v3 dB | v2 dB |
| --- | --- | --- |
| Reversal ±15 ms vs preceding 150–50 ms | −1.39, −1.73, −1.85, −1.87, −2.02 | −1.15, −1.42, −1.51, −1.59, −2.49 |
| Early to middle of each sustain | +3.80, +4.81, +5.63, +5.57 | +4.68, +4.84, +8.72, +5.09 |
| Middle to end | −5.81, −5.48, −5.98, −5.91 | −5.91, −5.39, −6.68, −6.31 |

Sustain RMS intervals are 0.25–0.75, 2–2.5 and 3.5–4 s. Median tune onset
level (20–50 vs 80–160 ms) was −3.3 dB in v3 and −3.9 in v2. Relative
2–3.5 kHz tune power was −12.6 vs −15.6 dB using summed squared FFTs
of non-overlapping 50 ms Hann windows.

Median stick-to-slip transitions per nominal cycle, excluding the first
60 and last 50 ms, went from 1.56 to 1.45 on the tune, 1.30 to 1.13 on
turns and 1.25 to 1.58 on sustains. V3 reached 2.07 on the fifth D3 and
2.40 on sustained E3. Multiple slipping remains, and minimum correlation
was lower in all three v3 takes. Listen before choosing a teacher.

## Render cost

Run `make -C experiments/cello v3` at the worktree root. It tests both
models and stages only this set. The original renderer still defaults to
v2. The comparison checks for exact v2 PCM on this toolchain, so floating
point differences elsewhere may stop the export.

| Score | Audio s | v3 median s | v2 median s | v3 wall/audio | v2 wall/audio | Ratio |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Tune | 20 | 13.613 | 0.895 | .6807 | .0447 | 15.21× |
| Turns | 7 | 4.724 | 0.313 | .6749 | .0448 | 15.07× |
| Sustains | 20 | 13.462 | 0.851 | .6731 | .0426 | 15.82× |

Three interleaved runs per version per score produced identical audio and
contact statistics within each version. Summed medians for 47 s of audio
are 31.799 s versus 2.059 s, about 15.4×. Timings include launch, controls,
simulation, transfer and FIR decimation. Metering, file writing and checks
are excluded. Apple Silicon arm64, Apple Clang 21 with `-O3` and contraction
off, Python 3.15.2, NumPy 2.5.5, FFmpeg 9.1. These are offline throughput
measurements. No device or real-time latency qualification was attempted.
