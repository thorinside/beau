# Dry cello · v4 first

**Start with [the exposed long tones](01-long-tones-v4-then-v3.wav)**.
Keep playback gain fixed. Listen to the way E3 gathers weight around
12 s and compare it with 34 s. Does the bow seem to respond to the
string, or does it sound like another repeated swell?

| Comparison | v4 starts | v3 starts | v4 alone |
| --- | --- | --- | --- |
| [Long tones](01-long-tones-v4-then-v3.wav) | 0:00 | 0:22 | [G2, C3, E3, A3](04-v4-long-tones.wav) |
| [Bow reversals](02-bow-reversals-v4-then-v3.wav) | 0:00 | 0:09 | [Six D3 strokes](05-v4-bow-reversals.wav) |
| [Three Blind Mice](03-Three-Blind-Mice-v4-then-v3.wav) | 0:00 | 0:22 | [Melody](06-v4-Three-Blind-Mice.wav) |

* **Long tones** begin at 0, 5, 10, 15 s and 22, 27, 32, 37 s. Compare
  the shoulder before the crest and the way the sound falls away.
* **Turns** occur at 1–5 and 10–14 s. Listen especially to the fifth
  change at 5 and 14 s. The v4 dip there is 0.37 dB deeper.
* **Melody** — compare the quiet D at 2.5 and 24.5 s, high C at 8
  and 30 s and quick B at 9.25 and 31.25 s. Check whether the new
  contact still speaks clearly when the player has little time to react.

Then try [Player full, half, off](07-Player-full-half-off.wav). The same
v4 E3 and D3 turns start at **0, 13 and 26 s**, with the first D3 at
5, 18 and 31 s. Use this to choose how much response you want. Zero
keeps the physical ribbon and score motion. My recommendation is full
for judging the change and half if the rise on E3 feels exaggerated.

The main v4 takes use Player 1. Same score, pitch trajectory, note times,
direction changes, body and output filter as v3. V4 replaces the point
bow and control noise with a compliant ribbon, thermal history and
responsive hand. It also eases initial pressure for the slow long tones.
One fixed **−4 dB** trim applies to every raw take including v3. There is
no loudness matching, limiting, note gain, added sound or room. V4 is
0.9–1.3 LU quieter overall. The original v3 files retain their old trims.

## What passed

Mono 48 kHz PCM16. Each pair contains the full new take, exactly
96,000 zero samples and the full old take. Python wave and FFmpeg
decoded the same samples. Fresh v3 reproduced the archived PCM at its
original trims. The main pairs use the common gain above instead.

| Take | LUFS | dBTP | Peak dBFS | AC RMS dBFS | Worst absolute cents | Min correlation |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Tones v4 | −17.9 | −5.3 | −5.31 | −17.84 | 13.7 | .891 |
| Tones v3 | −16.6 | −4.5 | −4.52 | −16.87 | 11.3 | .741 |
| Turns v4 | −19.2 | −9.5 | −9.52 | −19.23 | 13.3 | .899 |
| Turns v3 | −18.3 | −8.0 | −8.01 | −18.28 | 11.3 | .889 |
| Melody v4 | −19.5 | −8.0 | −7.98 | −19.07 | 13.3 | .839 |
| Melody v3 | −18.6 | −6.0 | −5.98 | −18.32 | 11.5 | .717 |

Both main versions passed 612 tone, 198 reversal and 444 melody windows.
The estimator chooses pitch independently of the target in 100 ms windows
every 25 ms, excluding the first and last 50 ms of each stroke. Limits
are 35 cents, correlation above .65 and AC RMS above −38 dBFS. Rest tails
fell below −60 dBFS over the last 50 ms. V4 peaked at .5074 m of bow
travel per stroke. No nonfinite output or runaway occurred.

**Limitation** — the separate half-Player melody test had one weak
reattack at 2.55 s (.594 correlation, +2.7 cents). All three scores passed
with Player off and at .25. The half-Player tones and turns passed.
The 38 s Player excerpt measured −18.0 LUFS and −5.5 dBTP.

## Does the sustain move?

For each four-second tone, take 32 nonoverlapping 100 ms AC RMS levels
over 0.4–3.6 s. Fit a quadratic to those dB values and measure the standard
deviation left over. This discounts a simple broad swell. It also counts
asymmetry and changes in tone color. It cannot decide naturalness.

| Tone | v4 full dB | v4 half dB | v4 off dB | v3 dB | v4 full rise / fall dB | v3 rise / fall dB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| G2 | .941 | .552 | .263 | .707 | +5.79 / −6.60 | +3.80 / −5.81 |
| C3 | 1.170 | .652 | .266 | .268 | +5.72 / −7.08 | +4.81 / −5.48 |
| E3 | 1.287 | .813 | .401 | .268 | +7.89 / −8.57 | +5.63 / −5.98 |
| A3 | 1.063 | .515 | .116 | .377 | +6.09 / −8.10 | +5.57 / −5.91 |

Rise and fall compare 0.25–0.75, 2–2.5 and 3.5–4 s. Across tones the
peak window centers moved from a common 2.25 s to 2.45, 2.45, 2.25 and
2.35 s. Full Player changed commanded speed by −26.0% to +9.2% and
pressure by up to 8.1% on this score. The control accounts for most of
the added movement. The physical patch alone gave a smoother sustain.

Reversal levels compare ±15 ms at each turn with 150–50 ms before it.
V4 gave −1.65, −1.87, −1.70, −2.04 and −2.39 dB. V3 gave −1.39,
−1.73, −1.85, −1.87 and −2.02 dB.

[Model, sources, corrections and commands](../../experiments/cello/V4.md) ·
[ALN plan after audition](../../experiments/cello/V4-ALN.md)

The optimized M1 Max renderer took a median **60.013 s for 47 s** of
audio across three rounds. [Timing and profile](../../experiments/cello/V4.md#timing-protocol)
include the file-write cost and separate the body and ribbon.
