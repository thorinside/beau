# BEAU · reduced bridge-wave ALN

[Listen](../../../listening/cello-aln/README.md) · [Play](../../../nt/README.md) ·
[ARM and host results](../../../nt/BUILD.md) · [Approved V4](../V4.md) · [Plan](../V4-ALN.md)

The selected [12-knot model](checkpoints/wave12.json) passed the
[locked reduced-model checks](ACCEPTANCE.md). It keeps the delayed
Player response, bow travel and direction, changing contact position and
closed bridge return. It is a reduction of V4. It cannot reproduce
individual strand heating, slips or sympathetic string states. Listen
especially for the difference in scratch and the quiet catches before
deciding whether it is a musical substitute.

## Protocol

Frozen source and WAV [hashes](frozen.sha256) refer to the renderer at
17194ac, Apple Clang 21, C++17, O3, floating contraction off. The trace
build matched all three archived V4 PCM streams. [Scores](scores.py)
wrote the [manifest](split.json) before traces were sampled. Each
performance starts at rest and stays entirely in one partition. No
state replacement at turns, including the long-to-short hot transition.

| Group | Performances | Seconds | Joined turns | Pitch windows | ALN failures | Teacher failures |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Fit | 30 | 147.10 | 110 | — | — | — |
| [Validation](val.json) | 4 | 13.75 | 8 | 328 | 0 | 0 |
| [Untouched test](test.json) | 6 | 28.64 | 20 | 669 | 0 | 10 |
| [Audition regression](reg.json) | 15 | 235 | 90 | 6,270 | 0 | 4 |

Train on repeated bows, holds, dynamic changes and detached catches
at Player 0, .25, .5, .75 and 1. Validate on acceleration, jumps, a
slow lean and a descending dynamic. Regression was available during
development. The six tests were first rendered after locking selection
in 36a66d1. They include decelerating turns, short turns after a hot hold,
rest-interrupted reattacks, quiet D3, a longer hold and high C4.
Notes 47 and 54, Player .125, .625 and .925, and several speed,
pressure, duration and position combinations were reserved from fitting.

## What was trained

1. [Instrumented copies](prepare.py) sample one in 1,559 bundle solves.
   [Root training](fit.py) uses 491,207 training and 41,832 validation
   sliding examples. With p = mobility × load, u = |free| − .32p,
   z = .88p exp(−u/.08)/.08, the stable scaled excess y obeys
   y exp(−y) = z. Grow a max of tangent planes, keep exact sticking
   and use signed reconstruction with residual and fold fallback.
   Normalized validation error fell from .01092 to .000535 as the
   tree grew from two to eight learned lines. Autonomous validation
   preferred two, yet turn-depth error reached 3.72 dB. This failed
   and had no meaningful whole-instrument speed benefit. The guarded
   model often takes the fixed lower bound or exact fallback.
2. [Bridge fitting](wavefit.py) uses 6,757 phase-aligned cycles of
   incident wave from training and 640 validation cycles. Normalize
   by signed speed and position, reject weak or doubled fundamentals,
   and preserve harmonic RMS with mean phase. Fit a periodic linear
   spline to the resulting characteristic, adding knots near the largest
   remaining error. Split positive and negative changes of slope into
   two convex max-affine networks. Their difference drives the guide.
   Fit delayed duty and traction estimates on 50 ms windows. Robust
   closed-loop calibration learns 18 pitch gains and four catch gains
   from training alone. The score determines pitch and vibrato.
3. [Body fitting](body.py) excites the original eight-port coupled
   body at one representative period per register. Project both
   radiation and bridge velocity onto 89 damped poles at 48 kHz. Relative
   impulse L2 error is 14.9–16.4%. This quadrature fit has no formal
   passivity guarantee. Peak isolated reflection was 1.00061. The
   [voice](voice.hpp) mixes in 34% of its own bounded, delayed reflected
   wave and feeds bridge velocity into its hand. A seeded filtered
   disturbance excites the bridge at catches and perturbs phase. No
   stored audio is played. This is a phase-driven model with a reduced
   feedback loop. It replaces the planned full physical state update.
4. [Training](train.py) saves every four added knots with all parameters,
   knot positions, scores and code fingerprint. Restarting reconstructs
   the deterministic growth and patience state. Autonomous validation
   combines hard failures, mean contour error, worst turn and brightness
   differences and relative spread error. Scores for 4, 8, 12, 16 and 20
   knots were 4.026, 4.006, 3.991, 3.997 and 3.993. Two non-improvements
   stopped training while fit error continued to fall. Resuming from
   disk reproduced the choice and [locked hashes](locked.sha256).

## Results and remaining differences

Independent 100 ms autocorrelation every 25 ms excludes the first and
last 50 ms. The test worst was 10.67 cents, minimum correlation .977,
minimum AC −25.55 dBFS. Limits were 35 cents, .65, −38 dBFS and
−60 dBFS for the last 50 ms of rests. V4 doubled ten windows on the
slowing test and three windows at Player .75 on the melody. At Player
.5 and 2.55 s V4 had .594 correlation. The student gave .996, +.075
cents and −21.88 dBFS.

Absolute discrepancies on all six test performances include the teacher's
failed windows. Error arrays in the JSON are mean, p05, median, p95, max.

| Quantity | Mean | Median | p95 | Max |
| --- | ---: | ---: | ---: | ---: |
| Nonoverlapping 100 ms AC levels, dB | .72 | .27 | 3.27 | 4.38 |
| 30 ms turn versus 150–50 ms earlier, dB | .71 | .27 | 3.19 | 3.59 |
| 3–10 kHz share at the turn, dB | 3.02 | 2.30 | 7.98 | 8.56 |
| Acoustic onset, ms | 1.45 | 0 | 7.6 | 8 |

The acoustic measure finds the first 5 ms window reaching one quarter of
the 80–160 ms AC level. It cannot establish V4's first physical slip.
The locked limits apply to pooled level MAE and median turn depth.
Individual events exceed the plan's provisional tolerances. The unseen
hold's residual spread differed by 13.6%. At Player off the G2 residual
fell from .263 to about .14 dB. The full-Player four audition tones gave
1.02, 1.26, 1.28, 1.15 dB versus .94, 1.17, 1.29, 1.06 dB, all within
8.6%, with all rises and falls over 2 dB. The five exposed full-Player
turns were within .33 dB of V4. The model has not had a blind human
audition. No equivalence claim follows from the aggregate pass.

## Timing and stability

[Offline trials](timing.txt) include process launch, synthesis, body,
filtering if required, transfer and WAV writing on the same two-second
validation jumps. After warmup and three rotated rounds on M1 Max, median
wall/audio was 1.329 exact, 1.333 guarded root and .01057 reduced.
The reduction changes the rate, body, contact and control clock together.
These timings cannot isolate an ALN speedup. The plan's larger six-arm
comparison, per-kernel profiling, hot snapshot injection and exact
passive multiport reduction remain untested.

[Streaming measurements](stress.txt) include controls, hand feedback,
delay and body, copying and checksum. Fifteen warmed ten-second trials
per block size had zero late blocks at 32/64/128 frames. At 64 frames
median wall/audio was .006985. Separate continuous tests ran 120 strokes
in 60 s plus a rest and ten minutes of mixed gestures. Maximum absolute
output .668, silent final tails, identical samples dividing every 128
frames at frame 17. See the [host and ARM report](../../../nt/BUILD.md)
for separate wrapper measurements and limitations.

## Reproduction

From this folder with C++17, Python 3, NumPy and FFmpeg, run in order

```sh
make train
make audit
make stress
python3 -B timing.py
```

Training resumes from the tracked checkpoints. For a fresh fit in a
separate copy omit the checkpoints directory and ignored .build cache.
The teacher trace cache uses about 1.2 GB. The projected bank is tracked.
To regenerate it use `python3 -B body.py` before training in the fresh
copy. Different math libraries may change the coefficient hashes.
