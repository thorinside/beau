# Locked reduced-model evaluation

Use the untouched group only after validation selects a candidate. Evaluate
the six performances as a pool. Require all V4-passing pitch windows to
pass at 35 cents, correlation above .65 and AC above −38 dBFS. Report every
teacher failure. Require a finite output below clipping, decayed rests
below −60 dBFS, mean absolute 100 ms contour and median absolute joined
turn-depth error each within 1 dB. Report maxima and tails too. Check
the exposed full Player regression for a rise/fall of at least 2 dB, and
per-note residual spread within 10% of V4. Require the previously weak
D to pass. Stress continuous state for ten minutes and verify independence
of external block size. No listening equivalence or speedup attributed to
ALN alone. The reduced model has no physical slip bit, so report acoustic
attack differences separately. Keep test data out of all subsequent fitting.
