# Dry cello with optional bow pressure feedback

[Off then on, 25 s](00-off-then-on.wav) · [Off, 12 s](01-off.wav) · [On, 12 s](02-on.wav)

Leave playback gain fixed. The second take starts at **0:13** after a second
of silence. Listen for changes in the grain of the swell and the way the
bow catches after changing direction.

| Gesture | Off | On |
| --- | --- | --- |
| E3, four-second swell followed by one second of decay | 0:00 | 0:13 |
| D3, six connected one-second strokes followed by decay | 0:05 | 0:18 |
| Last D3 stroke, where extra releases increased | 0:10 | 0:23 |

**Keep feedback optional.** The E3 swell was almost unchanged. D3 strokes
four and five moved closer to one release per cycle, but the last stroke
went from 1.12 to 2.12. The loop did not consistently reduce multiple
slipping. Whether this sounds more natural or scratchier needs listening.

## One control change

The [player](../../experiments/cello/player.hpp) observes the dry model's
actual rosin slip state at 192 kHz. It skips the first 50 ms of each stroke
and compares the fraction of time slipping in each successive 50 ms block
to the mean relative bow position (beta) plus 0.01. This rough target follows
the moving contact and allows a little extra slip. It is a heuristic for
these gestures. The relationship between load and slipping varies by stroke.

- Excess slip eases pressure. Too little slip adds pressure. The fractional
  target is −0.7 times the error, clamped to ±3%, with no integrator.
- The player waits another 50 ms before using each block, then smooths the
  target with a 120 ms one-pole filter. The earliest adjustment is at 150 ms.
  It fades to zero from 150 to 50 ms before the end. Rests and strokes
  of 300 ms or less bypass the loop. Only the controller resets at each turn.
- The [renderer](../../experiments/cello/cello.cpp) multiplies the scripted
  load just before the string step. Speed, direction, contact path, vibrato,
  damping, seeded roughness, string and body equations are unchanged. The
  gain, score and noise history match across takes. No output processing
  beyond the reference decimator, shared gain of −3.9 dB and PCM encoding.

## What the model did

The pressure changes below are relative to the scheduled load. Peak change
is measured in millinewtons before the shared hair perturbation. Releases
count stick-to-slip transitions per nominal period, excluding the initial
60 ms and final 50 ms. Corrections include the entire stroke.

| Stroke | Min to max | RMS | Peak mN | Slip time off → on | Releases/cycle off → on |
| --- | ---: | ---: | ---: | ---: | ---: |
| E3 | −2.566% to +0.376% | 1.052% | 15.10 | 11.85% → 11.86% | 1.45 → 1.45 |
| D3 1 | −1.696% to +0.125% | 0.549% | 9.01 | 12.40% → 12.41% | 1.19 → 1.19 |
| D3 2 | −1.077% to +0.186% | 0.390% | 5.40 | 13.89% → 12.08% | 1.41 → 1.17 |
| D3 3 | −0.067% to +0.307% | 0.136% | 1.51 | 10.97% → 10.99% | 1.00 → 1.01 |
| D3 4 | −0.355% to +0.314% | 0.145% | 1.79 | 11.93% → 11.05% | 1.54 → 1.03 |
| D3 5 | −0.442% to +0.151% | 0.128% | 3.00 | 11.70% → 10.80% | 1.58 → 1.01 |
| D3 6 | −1.246% to 0% | 0.698% | 8.39 | 11.17% → 12.00% | 1.12 → 2.12 |

## Decoded checks

Each take is 576,000 mono 48 kHz PCM16 samples. Off matches 10–15 s of the
[original tones](../cello/03-long-tones.wav) followed by the complete
[reversal file](../cello/04-bow-reversals.wav) sample for sample. The combined
file contains both exact takes separated by 48,000 zero samples.

| Take | LUFS | dBTP | AC RMS dBFS | Worst pitch error | Lowest correlation |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | −16.3 | −4.5 | −16.29 | 11.5 cents | .923 |
| On | −16.2 | −4.6 | −16.24 | 11.6 cents | .909 |

- All 351 windows per take passed the [reference pitch and level tests](../cello/README.md).
  Both rests ended with 50 ms of digital silence. The first changed PCM samples
  were 152.4 ms into E3 and 152.6 ms into the D3 sequence. Difference RMS
  was −34.81 and −15.01 dBFS respectively, including phase differences.
- E3 measured −15.0 LUFS both ways. Early, middle and late half-second
  levels were −20.0, −11.3 and −17.9 dBFS in both takes. D3 measured
  −17.2 and −17.1 LUFS. Across the five turns, 30 ms RMS around the reversal
  fell 1.15–2.49 dB off and 1.15–2.43 dB on relative to the prior sustain.
- Across all three complete scores, 29 strokes received corrections from
  −2.566% to +0.873%, with peak change 19.11 mN. Both modes passed all
  1,254 pitch windows each. Worst error was 11.5 cents off and 11.8 on.
  No nonfinite output, runaway, clipping or failed decay checks. This
  establishes stability on the tested performances only.

## Reproduction and cost

Run `make -C experiments/cello feedback` from the compression worktree
with the [reference dependencies](../cello/README.md). The
[exporter](../../experiments/cello/listen_feedback.py) stages only these
three WAVs and checks off against the committed reference PCM. Different
math libraries or compilers may change contact trajectories. For raw renders,
`experiments/cello/.build/cello` defaults to off. Add `--feedback` to append
minimum, maximum and RMS fractional correction and peak load change in N
to the usual per-stroke stderr measurements.

| Score | Audio | Wall off | Wall on | Change |
| --- | ---: | ---: | ---: | ---: |
| Three Blind Mice | 20 s | 0.8905 s | 0.8908 s | +0.03% |
| Long tones | 20 s | 0.8426 s | 0.8494 s | +0.81% |
| Reversals | 7 s | 0.3069 s | 0.3125 s | +1.81% |
| Combined per trial | 47 s | 2.0420 s | 2.0522 s | +0.50% |

Apple M1 Max, Apple Clang 21, Python 3.15.2 and NumPy 2.5.5. Medians of
eight pairs after warm-up, alternating order. Timing includes launch,
gestures, model, diagnostics, pipe transfer and decimation. Metering and
file writing are excluded. On took 0.0437 s per second of audio. A second
eight-pair run gave 2.0427 s off and 2.0579 s on (+0.75%) with identical
exports. Small differences are sensitive to host load.

The original cello job `3a24fb76-397e-457f-a876-641fd526ac5f` ended at
`d57e106`. Its five WAVs reproduced byte for byte before and after the change.
Off also matched the original raw output and diagnostics. Address and undefined
behavior sanitizer runs matched optimized on renders for all three scores.
The [unit tests](../../experiments/cello/test.cpp) cover feedback direction,
latency, smoothing, bounds and release alongside the original physical checks.
