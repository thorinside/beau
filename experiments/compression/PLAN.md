# BEAU compression experiment

Test whether a small min/max affine tree can approximate a synthetic implicit
bow contact at lower desktop cost than solving per sample. Compare with a
similar storage budget for bilinear lookup. Treat accuracy and speed as separate
outcomes.

- Train on a static grid only. Score off-grid sweeps and held-out 48 kHz
  trajectories including pressure changes, reversals and release. Inspect
  worst errors and stability with feedback. Keep the same bounds for all paths.
- Measure scalar contact alone and inside a small feedback loop, in an
  optimized desktop build. Warm up, rotate method order and report medians
  and ranges across at least five trials. Consume and check the outputs.
- Count numeric payload bytes separately from code or working memory.
  This experiment cannot establish cello fidelity or NT performance.
