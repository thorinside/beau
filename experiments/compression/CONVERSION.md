# From audio intervals to BEAU contact

**The conversion preserved the tested outputs and lost on size and time.**
On this host the guarded tree took 13.43 ns per isolated scalar slip and
8.54 ns per feedback sample. Full ALN took 6.26 and 5.07 ns respectively.
See the [accuracy and timing tables](README.md) and [raw trials](results.txt).

## Earlier implementation

Local project paths below are relative to `/Users/nealsanche/nosuch/`.
These are read-only references. Reproduction needs only this experiment.

* `aln-disting-nt` at `b3cc20c` documents the separation in README.md,
  “Source boundary”. It ships generated interval tables and audio inference.
  Under `plugins/` the actual pairs are
  * `aln_fold_wavefolder/aln_fold_core.h` and
    `aln_fold_wavefolder/generated/aln_fold_models.h`
  * `aln_distortion_bank/aln_distortion_core.h` and
    `aln_distortion_bank/generated/aln_distortion_models.h`
  * `aln_saturation/aln_saturation_core.h` and
    `aln_saturation/generated/aln_saturation_models.h`

  `foldLeafIndex` or `leafIndex` follows the upper reference only on strict
  greater-than. The high bit of a 16-bit reference marks an affine leaf.
  The raw leaf evaluator uses slope and intercept. These shipping tables
  also carry integration constants for the antialiasing wrapper.
* `aln-prototype` at `a8696f7` has `aln/tree.py::MaxMinNode.forward`
  evaluating both children, `aln/adaptive.py` for growth and
  `aln/pruning.py::AlphaBetaPruner` for run-time cutoffs on the original
  expression. No audio interval exporter surfaced in either project's
  sources or tracked filename history.
* The electronic-sim-aln skill pointed to `aln_wrapper_aug_2026` at
  `4abedd5`. In `src/aln_sklearn/dtree_audio_export.py`,
  `flatten_wrapper_state` normalizes single-input splits and folds centering
  into the leaf intercept. It explicitly rejects multiple inputs.
  `build_interval_dtree` instead bisects ordered affine intervals at their
  upper endpoints, emitting flat nodes and tagged references.
  `evaluate_flat_tree` and
  `prototypes/aln_dtree_disting/aln_dsp_core.h::evaluateTree` walk one path.
  The prototype README distinguishes this from canonical `ALNConvertDtree`.
  In the same Python package, `wavefolder_distillation.py::fit_and_distill`
  detects breakpoints in wrapper predictions, refines them and fits a
  continuous hinge representation, then constructs the affine intervals.
  `parametric_dtree_export.py` uses the driven input for Fold.
  `distortion_dtree_export.py::build_distortion_model` extracts split
  points and fits continuous splines on alternating training samples.
  `tube_saturation_dtree_export.py` reuses that builder.

The old trainer was an affine-leaf regression tree. A single list of scalar
breakpoints cannot encode this two-input max of minima. In particular, two
branches with different excess and pressure slopes exchange winners at an
excess that varies with pressure. Refitting a spline would change the model.

## Conversion and safeguards

[decision.hpp](decision.hpp) adapts the balanced interval algorithm and
tagged layout in C++17. It consumes the already trained `Tree` once. There
are no teacher calls, new fits or trajectory inputs during conversion. The
35 floats match the original branch rows at `bf74feb`. The fixed tangent
is candidate zero. All other IDs select existing lines and preserve the
original arithmetic order with contraction disabled.

1. At the midpoint of a proposed pressure band, select the minimum line
   of each branch. This choice is independent of excess because the three
   lines share one excess slope. Sort the five resulting planes and tangent
   by excess slope. Pop planes whose activation interval is empty to get
   the upper envelope. For neighboring planes `m*d+a*p+b`, the next cut is
   `d = ((a_left-a_right)*p + b_left-b_right)/(m_right-m_left)`.
2. Check both pressure endpoints in double. Selected lines must stay
   minimal, adjacent crossings must stay ordered, and for each excluded
   branch one fixed line must stay below the hull at all its vertices.
   These tests extend across the band because the crossings and differences
   there are affine in pressure. Between vertices a single bounding line
   suffices. The extreme slopes cover both outer rays. A 4e-6 margin
   protects line selection and exclusion. Bisect uncertain bands to depth
   18, mark unresolved bands for full evaluation and merge consecutive
   bands with identical ordered plane IDs.
3. Balance the pressure intervals and each excess interval list separately.
   The second walk compares excess to float affine thresholds. Within 1e-4
   of a visited cut, use the full model. This deliberately conservative
   guard covers rounding in the threshold and the two competing outputs.
   For these normalized coefficients the sum of absolute threshold
   coefficients is bounded by 32, so float storage and evaluation errors
   are below 1e-5 in excess. The minimum slope gap of 0.039 leaves over
   3e-6 separation in output outside the guard. Plane magnitudes and
   intermediate terms are below 9 on the rectangle. The compiler rejects
   unsupported coefficient or slope bounds. This is a specialized conversion
   with empirical float checks, without a claim of exhaustive equivalence.

## How much work actually ran

The full ALN evaluates 15 pressure lines, five shared excess terms and a
tangent with 10 min and five max operations. The lookup reads four entries
and performs three interpolations after coordinate mapping. The decision
tree evaluates one output plane on ordinary paths. Each excess node also
evaluates a moving threshold and checks the guard. A fallback pays the
visited node cost **plus the entire ALN**. The longest observed fallback
visited eight nodes, also the upper bound from five pressure and three
excess decisions. The traces count executed nodes outside timed runs.

| Trace | Slips | Mean pressure nodes | Mean excess nodes | One plane | Full fallback |
|---|---:|---:|---:|---:|---:|
| Direct | 108747 | 4.6954 | 2.7501 | 108665 | 82 |
| Feedback | 90467 | 4.6857 | 2.6763 | 90383 | 84 |
| Held-out chirp | 35605 | 4.5431 | 2.8177 | 35582 | 23 |
| Chirp feedback | 34795 | 4.5540 | 2.7487 | 34771 | 24 |

The 23 pressure bands use 22 nodes of 8 bytes. Excess trees use 55 nodes
of 12 bytes. Adding the original 140 bytes and 2-byte root gives **978
bytes**. Leaf IDs are already stored in references. On this build the
200-byte C++ object plus 836 bytes of vector capacity totals **1036
bytes**, excluding allocator bookkeeping, code and offline workspace.
There are no allocations on the inference path.

[checks.inc](checks.inc) compares float bits before clamping. It probes
the original line intersections, generated pressure cuts, moving cuts and
guard edges at and around adjacent representable values. The boundary
sweep made 220,352 raw calls including 68,560 full fallbacks, plus 2,208
signed stick probes. A second rectangle and the speed/pressure contact
grid each added 127,759 comparisons. Both normal and instrumented paths
matched the full ALN on the direct and independently evolving feedback
renders, including the held-out chirp. Zero observed bit mismatches.
This isolates conversion error from the substantial shared error against
the independent bisection oracle.
