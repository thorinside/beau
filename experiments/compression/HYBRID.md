# BEAU shallow dispatch at 48 kHz

**Keep the original ALN for exact evaluation.** The hybrid took 7.132 ns
per scalar slip versus 6.233 ns for the full ALN. It beat both guarded
walks and improved the optimized direct render, but the optimized feedback
times overlapped and the M7 kernel grew from 260 to 1,892 bytes. The
static tables alone produced no clear speedup over the runtime walk.

All four methods share the original feedback RMSE of 0.183141 against the
synthetic oracle, missing the 0.04 goal. For that goal, keep testing the
140-byte lookup with one Newton update. It achieved 0.000598 RMSE at
5.021 [4.955, 5.210] ns per feedback sample in the same run.

## Reproduce

Run in `experiments/compression` with Make and Clang supporting C++17.
The checked-in [header](generated.hpp) is generated offline. `make test`
regenerates into the build directory and checks byte identity before testing.
Use `make generate` to deliberately update the header. Changes in training
math or formatting across platforms can trip the comparison.

```sh
make clean test
make sanitize
make experiment-scalar
./experiment-scalar --bench
./experiment --bench
# Optional Arm GNU toolchain with C++ headers and binutils
make m7
# Optional instruction emulation with Python 3 on a little-endian host
python3 -m pip install --target .build/python unicorn==2.1.4
make m7-replay
```

[Release checks and trials](hybrid-results.txt), [scalar trials](hybrid-scalar.txt)
and [M7 audit and replay](hybrid-m7.txt) record this run. The earlier
[conversion](CONVERSION.md) and [training results](README.md) remain as
historical baselines. This follows report `f072aa43-b937-477d-9f8f-c026b8b8a78c`
using the same cuts and 4e-6 margin.

## What the generator removes

[generate.cpp](generate.cpp) trains once and exports the original 35 floats
as hexadecimal literals. The static guarded tree uses the same [walk](walk.hpp)
as the runtime tree with a constant root, 22 pressure nodes and 55 excess
nodes. Tests compare the node arrays, root and coefficients with the runtime
conversion. No allocation, conversion, teacher or fitting runs in inference.

The [classifier](hybrid.hpp) checks the domain and makes two ordered
comparisons per coordinate. Equal cuts go to the lower interval. Each
switch arm evaluates a fixed expression with the original tangent first,
the original right-nested pressure minima, one shared excess term per
surviving branch and maxima in branch order. Out-of-domain inputs select
the full ALN. Only finite inputs have a contact contract.

1. In each closed rectangle remove a pressure line from a minimum only
   when a sibling is lower by more than 4e-6 at all four corners.
2. Remove branch A from the maximum if some branch B satisfies the
   following test. For **every** surviving line of B there is a line
   of A below it by the margin at all four corners. The witness can
   differ by B line but must hold across the entire rectangle. Thus
   min(A) is below every B line and below min(B). All comparisons use
   the same set of branches before branch removal.
3. Affine differences attain their extrema at corners. Uncertain
   comparisons retain candidates. With coefficient magnitudes at most
   one, pressure at most one and excess at most three, the absolute
   intermediate bounds for a learned plane are 1, 2, 3 and 5. Even
   allowing 6e-8 times each magnitude per rounding gives under 7e-7
   per plane, well inside the pairwise margin. The tangent is always
   retained. This argument is specific to the normalized model and
   ordinary round-to-nearest arithmetic. Tests are empirical.

Candidates including the tangent, numbered by row then column from zero:

| Pressure upper edge | d ≤ 0.0625 | to 0.25 | to 0.75 | to 3 |
|---|---:|---:|---:|---:|
| 0.25 | 7 | 8 | 8 | 6 |
| 0.50 | 6 | 6 | 7 | 6 |
| 0.75 | 3 | 5 | 6 | 6 |
| 1.00 | 3 | 3 | 4 | 5 |

Identical masks share switch arms. This certificate produced 13 expressions
and 3–8 candidates, differing from the report's exploratory 12 and 3–9.
The report supplied no per-box masks. The measured means below supersede
its estimates for this implementation.

| Input | Raw slips | Hybrid mean candidates | Guarded mean nodes | Guarded full calls |
|---|---:|---:|---:|---:|
| Four gestures | 108747 | 5.5583 | 7.4455 | 82 |
| Independent feedback | 90467 | 5.8300 | 7.3620 | 84 |
| Held-out chirp | 35605 | 5.6045 | 7.3608 | 23 |
| Independent chirp feedback | 34795 | 5.7964 | 7.3027 | 24 |

Both guarded traces agreed. No hybrid fallback occurred on the trajectories.
[Tests](checks.inc) saw zero raw bit mismatches across 232,857 boundary
probes (including plane intersections, moving cuts, guard edges and adjacent
floats), 169 in-domain edge pairs, 127,759 off-grid points and 269,614
trajectory slips. Another 56 outside pairs exercised the hybrid fallback.
Signed stick probes (2,286), the contact grid (127,759) and complete direct
and feedback sample buffers matched. Every model starts each render with
its own zeroed 109-sample delay. Release, scalar and ASan/UBSan checks
produced identical non-timing output.

## Host timings

Apple M1 Max, Darwin 25.6.0 arm64, Apple Clang 21.0.0, C++17,
`-O3 -ffp-contract=off`. Scalar adds `-fno-vectorize -fno-slp-vectorize`.
One warmup and 18 rotated trials of nine methods, four passes per trial.
One thread, warm buffers, load average about 2 on 10 cores. Median [min,
max] ns per raw slip or per rendered sample. Raw uses 108,747 precomputed
pairs in gesture order. Both 192,000-sample renders include bypasses.
Checksums after every timed pass agreed for the four ALN forms. Clocked
work includes reads, writes and feedback reset. Checks, instrumentation
and training are outside.

| Method | Scalar slip | Optimized batch slip | Optimized direct | Optimized feedback |
|---|---:|---:|---:|---:|
| ALN | 6.233 [6.191, 6.788] | 1.506 [1.474, 1.606] | 5.323 [5.254, 6.475] | 5.054 [5.034, 5.124] |
| Guarded | 13.475 [13.325, 15.416] | 13.633 [13.540, 14.256] | 8.640 [8.570, 9.179] | 8.518 [8.426, 10.395] |
| Static guarded | 13.798 [13.648, 15.131] | 13.791 [13.594, 15.283] | 8.779 [8.660, 9.345] | 8.564 [8.495, 10.517] |
| Hybrid | 7.132 [7.067, 7.731] | 6.464 [6.378, 6.773] | 4.669 [4.638, 5.197] | 5.017 [4.963, 5.082] |

With vectorization disabled, feedback medians in the same order were
5.066, 8.523, 8.638 and 5.423 ns. A second unprofiled run gave scalar
slip medians 6.254, 13.590, 13.804 and 7.136 ns and optimized feedback
medians 5.084, 8.542, 8.647 and 5.046 ns. The small feedback gap lies
within run variation.

**Dispatch and long paths.** The separate scalar block-ID loop cost 3.141
[3.115, 3.229] ns including domain checks, classification, conversion to
float and store. It excludes the switch target and arithmetic. It cannot
be subtracted from the combined time. In a separate macOS `sample` run,
the scalar hybrid inference loop spent most sampled time inside its
out-of-line operator. Classification alone costs about 44% of the combined
scalar time on this input. It adds control flow where the full ALN exposes
independent arithmetic. Only 47% of feedback samples even enter slip.

* The largest local expression uses seven pressure lines in three
  branches plus the tangent. On the 14,194 direct slips in those two
  blocks, scalar hybrid took 6.209 [6.196, 6.459] ns versus ALN 6.172
  [6.117, 6.673]. Filtering makes dispatch more predictable.
* The guarded worst path visits five pressure and three moving thresholds
  then runs all 16 candidates. On 8,175 such probes runtime took 15.879
  [15.605, 16.092] ns and static took 20.884 [20.598, 22.517].
* These are throughput measurements on selected paths. They give no
  upper bound on single-sample latency. Hybrid fallback pays a domain
  check and the full ALN outside the certified rectangle.

## Cortex-M7 cross-build and floating point

[Audit script](m7.py) compiles one [raw kernel](m7.cpp) per object with
Arm GNU 15.3.1, Thumb, FPv5-D16 hard float, C++17, `-Os` and contraction
off. The three standalone kernels disable exceptions. The runtime tree
includes the host converter declarations and leaves exception support on.
Sizes count text including inline literals and jump tables, read-only
arrays and required resident model storage. The guarded row includes
168 bytes for the target object plus 836 for its two arrays, assuming
exact capacity. Excludes allocator overhead, stack, unwind metadata,
link padding, contact wrapper, test driver and offline conversion.

| Kernel | Text B | Data B | Total B |
|---|---:|---:|---:|
| ALN | 120 | 140 | 260 |
| Guarded | 320 | 1004 | 1324 |
| Static guarded | 324 | 976 | 1300 |
| Hybrid | 1752 | 140 | 1892 |

The original loops over the branches. The static tree still loads indexed
nodes and follows dependent references. Hybrid uses FP comparisons,
a Thumb table branch and specialized arithmetic. Inspect
`.build/off-*.asm` after `make m7`. No fused multiply-add/subtract sites
appeared with contraction off. The non-fused VMLA/VMLS sites remain.

Unicorn 2.1.4 in Cortex-M7 mode with FPSCR initially zero ran the audited
ALN, static and hybrid objects against 630,399 host raw rows and a fresh
192,000-sample feedback loop each. All matched host bits with contraction
off. The vector-backed runtime tree was sized and tested on host, with
only its size and assembly checked for M7. GCC defaults emitted fused
instructions. All three emulated methods still agreed with each other,
but each differed from the strict host on 197,299 raw rows and 48,362
feedback samples. **Pin contraction off** for these reference outputs.
The replay checks numerical behavior in software only. Hardware timing,
cache placement, device FP state, full plug-in integration and polyphony
remain unmeasured.
