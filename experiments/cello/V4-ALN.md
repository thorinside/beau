# ALN feasibility after the listening decision

**Gate zero** — Neal listens to the dry [v4 and v3 comparisons](../../listening/cello-v4/README.md).
Freeze a chosen teacher, executable flags, controls, PCM hashes and acceptance
takes only on his go-ahead. No dataset or training is part of this audition.

## What would have to get cheaper

One 48 kHz output frame costs four coupled ticks. Each tick advances the
played delay guides and seven returns, solves an 8-port bridge system,
projects eight forces into 416 modes and their states back onto eight
ports, and radiates the modal sum. That is 79.872 million mode updates
per audio second even if contact were free. A fixed Cholesky factor makes
the solve cheap relative to the projections. The modes store 832 evolving
scalars in addition to the guides. Do not turn the bridge into a post-EQ.
Its outgoing waves change the next force and pitch.

Each tick also performs 210 local solves, 40.32 million per second, with
ten internal propagation steps, 21 branch histories and stretch states,
and 252 thermal cells (483.84 million cell updates per second). Only some
solves use exponential/Newton iterations. Replacing that expression alone
leaves the heat, wave traffic, hand and body intact. Even a perfect
zero-cost patch has a speedup ceiling of 1/(1−p) with measured ribbon
fraction p. Time the entire update before choosing a learning target.

The [measured split](V4.md#timing-protocol) puts 27.425 of 59.428
simulation seconds in the ribbon and 30.897 s in the coupled body.
Even deleting the entire patch could only give about 1.86× simulation
speed. Halving patch cost saves about 13.7 s against the 60.0 s offline
render. That leaves little margin at 47 s audio duration. Profile the
root separately and pursue a faster exact body in parallel with the
ALN comparison. There is no measured ALN speedup for this teacher yet.

## First experiment if approved

1. Instrument counters separately for sticking, slipping, fold returns,
   iterations, and state traffic. Replay fixed full trajectories to time
   the branch, diffusion and scattering subkernels without per-site clocks.
   Begin with a signed scalar ALN for the sliding root only. Keep exact
   detachment, stick, hysteresis and pressure bounds. Inputs are signed
   free speed including prestretch, effective load including surface heat,
   combined mobility, and previous slip direction. Use sign symmetry,
   normalized speed and mobility times load, and a prior-branch bit.
   Predict a bounded force fraction, reconstruct slip and work from force,
   check sign, residual and fold margin, and fall back to the exact root
   on uncertainty. Count all dispatch and fallback costs. Compare the
   [previous lookup and Newton approach](../compression/README.md) afresh
   on this law. The old memoryless coefficients do not apply.
2. If root time is small, the more useful hypothesis is a **state update**
   over one 192 kHz tick. Compare a compact explicit ribbon with a shared
   local ALN residual on the same grid. Retain incoming and delayed internal
   waves in both directions and polarizations, per-site extension, slip
   sign, surface and depth temperatures, speed, load and register impedance.
   Predict next local state plus four outgoing means, traction and slip
   duty. Avoid independent predictions of sound or pitch. Keep player
   observation sums, pending windows, hand state, travel, finger damping,
   beta, period, join and rest logic explicit. An external history of
   controls alone cannot resolve stored heat, reflected waves or reversal
   state. Test reduced thermal coordinates against a matched analytic
   reduced model before attributing anything to learning.
3. Profile and optimize the linear path independently. Try vectorized
   structure-of-arrays projections and a polyphase decimator at identical
   rates first. Then test modal reduction under a passive positive-residue
   fit to the full complex eight-port mobility and signed radiation.
   Compare open-string decay, bridge impulse energy and feedback behavior.
   Fewer poles, wider steps, a slower body clock and a lower oversampling
   ratio each warrant their own named control.

## Closed-loop acceptance before speed claims

* Partition by whole performance and gesture family before sampling. Reserve
  unseen registers and dynamics within the valid domain, long holds, hot
  and cold reattacks, soft catches, connected reversals, rests, changing
  pressure, and deliberate perturbations around stick and fold boundaries.
  Keep the current audition as regression material. Include previously
  troublesome high C, B and quiet D. Record teacher failures separately.
* Compare held-out one-step force, work, outgoing waves, heat, branch confusion
  and tail errors. Then run autonomous rollouts from rest and hot snapshots.
  Feed the candidate's own returns and duty back to its own player. No
  periodic state replacement. Compare windows aligned to the score even
  after phase drifts. Run 60 s repeated-turn and ten-minute mixed stress
  scores, vary sample-block boundaries and repeat at target precision.
* Treat nonfinite or growing states, negative dissipation beyond roundoff,
  invalid bounds, new octave slips or dropouts and non-decaying silent tails
  as failures. Apply the audition checks (35 cents, .65 correlation,
  −38 dBFS, −60 dBFS rest tail) on teacher-passing windows. Also compare
  5th/50th/95th percentiles of release count, partial slip, surface heat,
  Player excursions, pitch error, onset latency, spectral balance and
  sustain trajectories. Provisional budgets are 1 dB for turn depths and
  100 ms level contours, 5 ms for first loaded slip and 10% for the
  residual sustain spread. Audition equal-gain dry renders blind before
  claiming interchangeability.

## Fair 48 kHz benchmark

Use the same native C++ block driver, mono output, host, core policy,
release compiler, precision and floating-point settings for every arm.
Start with the 192 kHz loop, patch substeps and four-to-one FIR. Replace
the offline transfer with preallocated state and a streaming decimator
of equal response and latency for **all** arms. Verify against offline
PCM after group-delay compensation. Compare 32, 64 and 128 frame callbacks
at 48 kHz on CPU, without devices. Generate score events inside the timed
region. Include control interpolation, packing, normalization, history,
guard tests, fallback, state commit, all strings, player, body, filtering,
resampling, output copies and a consumed checksum. Exclude training, input
file reads, WAV encoding and test meters from this callback benchmark.
Report startup and end-to-end WAV time separately.

Warm each arm, rotate order over at least 15 rounds on identical clips,
and include both sustained and attack-heavy loads. Report total wall/audio,
ns per delivered sample, paired speed ratios with spread, median/p95/p99/max
block time, missed deadlines (1.333 ms for 64 frames), memory, code and
coefficient bytes, and fallback rate. Repeat against an optimized exact
baseline after each optimization.

| Arm | What the difference measures |
| --- | --- |
| A · exact optimized teacher | Whole-instrument reference |
| B · A plus ALN substitution alone | B vs A isolates ALN including its overhead |
| C · A plus lookup/Newton instead | C vs B tests whether learning buys anything |
| D · exact contact plus one tested reduction | D vs A assigns savings to rate, grid, precision or body, one run each |
| E · best passing reduced analytic chain | E vs A measures the combined independent reductions |
| F · E with ALN | F vs E isolates incremental ALN benefit in the reduced instrument |

Only promote a speedup if the paired advantage survives run variation and
the quality gates. A fast kernel with no material whole-instrument win is
a negative result. No ARM device result follows from a desktop time.
