# BEAU bow contact compression at 48 kHz

**Keep the 140-byte lookup plus one Newton step as the compact candidate
for further testing.** On this synthetic problem the 140-byte adaptive logic
network (ALN) beat the four-step solver on desktop time. The equal-size
lookup beat the ALN on both time and error. Both uncorrected compact models
missed the feedback target even though every trajectory stayed bounded.
The larger lookup is worth testing if avoiding exponentials matters.

The [decision-tree conversion](CONVERSION.md) reproduced the full ALN
bit for bit on all probes and renders. Its 978-byte payload and slower
render rule it out here. The original audio exporter accepts a single input.
The experiment extends its balanced interval traversal to two inputs.

The [hybrid follow-up](HYBRID.md) adds static guarded tables, shallow
dispatch, updated four-way comparisons and Cortex-M7 instruction replay.
The timings and logs below describe the original seven-method run.
The current benchmark runs nine methods over 18 rotated rounds.

## Musical listening comparison

[Three Blind Mice, audio and measurements](../../listening/three-blind-mice/README.md)
compares Solve, the original ALN and small lookup + Newton on three independent
bowed strings with identical controls. Run `make -C experiments/compression listen`
from the repository root to render and verify the four 48 kHz WAVs.

## Reproduce

From the repo root, with a C++17 compiler and Make, no downloads or devices:

```sh
cd experiments/compression
make clean test
make sanitize
./experiment --bench
# Optional Apple Clang control
make experiment-scalar
./experiment-scalar --bench
make clean
```

[Raw output](results.txt) includes the trained coefficients, errors by gesture,
checksums and every trial. Each branch row lists the common excess slope and
three pressure slope/intercept pairs in evaluation order. The executable trains
from scratch on each run. The regression suite spans
[experiment.cpp](experiment.cpp) and [checks.inc](checks.inc).
In the logs `tree` is the original full ALN and `dt` is its conversion.
The release rerun and AddressSanitizer plus UndefinedBehaviorSanitizer run
matched the saved non-timing output byte for byte on this host. Timings vary
and math library differences can change feedback trajectories.

## Contact and training

All quantities are normalized. Inputs are finite relative speed
`v = bow - free string velocity` in [-3,3] and pressure `p` in [0,1].
Unit admittance means the signed force is also a velocity correction. Stick
returns v for |v| <= p. At zero pressure the force vanishes. Otherwise set
`d = |v| - p` and solve

```
h = 0.72 p (1 - exp(-d-h))
force = sign(v) (p - h)
```

This is a synthetic memoryless velocity-weakening law. The residual derivative
is at least 0.28 for nonnegative h. The unique root lies in [0,0.72p].
The label generator bisects 48 times in double. The timed reference uses
four float Newton steps starting at an upper bound from 1-exp(-x) <= x.
The common wrapper bounds slip magnitude to [0.28p,p] and restores the sign.
It guarantees dissipative contact in relative coordinates, with
`force * (v - force) >= 0`. The moving bow can still supply energy.

[Training](train.hpp) uses 257 excess values across [0,3] and 129 pressures
across [0,1], including the full rectangular extension. No trajectories enter
the fit. For each of 81 candidate slopes m, estimate the intercept from
`min_d(label - m*d)` at each pressure. Split at the largest chord errors
to fit three lines. Greedily add five branches minimizing the summed fourth
power of grid error, then update winning branch biases for six passes.
[Inference](contact.hpp) evaluates a max of five minima of three affine
planes plus a fixed lower bound `p - (0.72/0.28)d` in the outer max for
continuity. Shared slopes give 35 floats. Training is offline. The contact
kernel uses fixed work and no allocations.

The tables interpolate bilinearly in pressure and `4d/(3(1+d))`, concentrating
samples near stick. Small is 7 by 5 and dense is 33 by 17. Both use direct
teacher samples. The +1 rows use one float Newton step from the corresponding
compact prediction and therefore pay for one exponential on slip. Sizes
count model data including tree nodes and child references. They exclude
instructions, fixed code constants, buffers and offline training storage.

## Accuracy and stability

RMSE against the bisection oracle in normalized units. Direct columns measure
force. Feedback columns measure resulting string velocity with each model
driving its own delay. The grid column scores the 106,466 slipping points of
a separate 509 by 251 speed and pressure midpoint sweep.

| Method | Bytes | Slip grid | Direct 4 s | Feedback 4 s | Fresh chirp | Chirp feedback |
|---|---:|---:|---:|---:|---:|---:|
| Solve | 0 | 2.1e-8 | 2.3e-8 | 1.32e-6 | 2.1e-8 | 7.09e-7 |
| ALN | 140 | 0.005129 | 0.006318 | 0.183141 | 0.005806 | 0.146653 |
| Decision tree | 978 | 0.005129 | 0.006318 | 0.183141 | 0.005806 | 0.146653 |
| Small lookup | 140 | 0.001506 | 0.002604 | 0.087192 | 0.001492 | 0.109057 |
| Dense lookup | 2244 | 0.000073 | 0.000135 | 0.033745 | 0.000084 | 0.017393 |
| ALN +1 | 140 | 0.000041 | 0.000089 | 0.003578 | 0.000060 | 0.001110 |
| Small lookup +1 | 140 | 0.0000065 | 0.000029 | 0.000598 | 0.0000076 | 0.000204 |

Four consecutive one-second segments exercise a pressure triangle, bow
reversals, pressure release and seeded abrupt changes followed by half a
second unloaded. A separate one-second accelerating reversal chirp with
varying pressure starts from rest and was added after model selection.

The first ALN used squared loss without bias correction. Its four-second
direct RMSE was 0.01189 and feedback RMSE was 0.22088. The initial uniform
small lookup missed the 0.02 direct goal at 0.02463. A square-root coordinate
failed the one-float-step stick boundary test. The final loss, intercept
updates and rational table coordinate address these observations. The first
four gestures therefore informed development. Use the fresh chirp to check
generalization.

The feedback test returns the negative two-sample average at gain 0.985
through a 109-sample delay. Corrected velocity lies between free velocity
and bow velocity, so the loop stays within the 1.5 input bound from rest.
All methods peaked at 1.48811 with final 218-sample peaks below 0.011.
Tests check finiteness, odd symmetry, stick, release, continuity, force
bounds, slip monotonicity, regression errors and decay.

The exploratory feedback RMSE goal of 0.04 is reported separately from
regression checks. It is a waveform comparison, sensitive to phase drift.
Peak feedback errors reached 2.685 for the ALN and 2.572 for the small table.
Even the dense table reached 1.317 despite meeting the RMS goal. The
small lookup +1 reduced the peak to 0.0534. These are numerical comparisons
with no perceptual threshold implied.

## Desktop timing

Apple M1 Max, arm64 Darwin 25.6.0, Apple Clang 21.0.0, C++17
`-O3 -ffp-contract=off`. One thread, warm data. Median [min, max]
nanoseconds per active inference in the first two columns and per sample
in the last two. The scalar control adds `-fno-vectorize -fno-slp-vectorize`.
The other three columns use the same optimized executable.

| Method | Scalar slip | Batch slip | Direct render | Feedback render |
|---|---:|---:|---:|---:|
| Solve | 16.787 [16.633, 16.869] | 15.664 [15.392, 16.897] | 11.328 [11.306, 12.242] | 10.476 [10.415, 10.855] |
| ALN | 6.261 [6.208, 6.410] | 1.491 [1.474, 1.506] | 5.319 [5.286, 5.433] | 5.071 [5.019, 5.129] |
| Decision tree | 13.430 [13.344, 13.745] | 13.663 [13.531, 13.995] | 8.636 [8.536, 10.731] | 8.540 [8.442, 8.737] |
| Small lookup | 1.972 [1.959, 2.170] | 1.885 [1.848, 1.960] | 2.262 [2.226, 2.320] | 2.646 [2.619, 2.779] |
| Dense lookup | 1.977 [1.949, 2.053] | 1.875 [1.853, 2.000] | 2.272 [2.244, 2.713] | 2.622 [2.593, 2.696] |
| ALN +1 | 10.958 [10.799, 11.133] | 10.980 [10.843, 11.178] | 7.647 [7.578, 9.218] | 7.267 [7.183, 7.504] |
| Small lookup +1 | 5.730 [5.693, 5.885] | 5.837 [5.772, 6.074] | 4.851 [4.820, 5.060] | 5.048 [4.981, 5.380] |

The [scalar control](results-scalar.txt) repeats all three modes with
vectorization disabled. Clang reported width-four vectorization in the
optimized isolated loop. Its batch throughput should not be used as a
scalar latency estimate. The decision tree lost even in the scalar control.

One warmup round and 14 rotated rounds, four passes per method per round.
The isolated modes replay 108,747 precomputed positive-pressure slip
pairs in original order, calling the raw predictor without the common
wrapper. The two matched renders process all 192,000 inputs, including
stick and release bypasses. Each feedback pass resets its own delay.
The clock includes buffer reads and writes. Generation, conversion,
instrumentation, validation and output energy checks are outside.
All checksums were finite, positive and repeatable. Full ALN and decision
tree checksums matched in each mode. Different predictors can change
the slip workload in feedback, so subtracting columns cannot isolate
loop cost. These are desktop measurements.

## Limits and next steps

This is a desktop proxy with an invented contact law and a single delay.
It omits history-dependent friction, measured cello data, full string and
body coupling, audio callbacks and listening tests. There is no NT build,
hardware measurement, cycle budget or polyphony claim.

1. Replay independent stateful contact traces with defined units, incoming
   velocity and contact history. Split by complete performances and check
   transition timing, spectra and audible artifacts in a full string loop.
2. Compare the corrected small lookup and dense lookup there. Retest the
   ALN if additional state variables make a table too large.
3. Before choosing for NT, measure target code and data size, worst block
   cycles and memory placement under realistic polyphony and control changes.
