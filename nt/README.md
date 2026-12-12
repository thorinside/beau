# BEAU · playing guide

BEAU is a single bowed voice. Start on MIDI channel 1 with note 50
(D3, 146.83 Hz) at velocity 100. Listen on bus 13. It adds to the bus
by default. Hold for at least five seconds to hear the bow turn.

The newest held note wins. Releasing it returns to the last held note.
Repeating a note retriggers it and one note-off releases it. Sustain
holds the last sound after all keys lift. Notes outside 43–60 (98–262 Hz)
move by octaves into that range. The pitch wheel bends up to two semitones.
New pitches fade the old voice for 6 ms before starting. Normal key release
takes 40 ms. CC120, CC123, Stop, System Reset and a MIDI channel change
clear notes, pedals and expression immediately.

| Control | Default | Behavior |
| --- | --- | --- |
| Player | 100% | Hand response from off to full. CC2 scales this setting from zero to unity. |
| Player CV | None | Pick a bus. Add 20 percentage points per volt after CC2, clipped to 0–100%. Set Player to zero for 0–5 V, or 50% for ±2.5 V. |
| Stroke | 4000 ms | 350–5000 ms per stroke, captured at the next bow change. |
| Level | 80% | Scales this voice's contribution. |
| Cello Body (prototype) | 0% | Adds low cello-body color to the existing voice. Zero is the original sound; try 25–50% for comparison. |
| MIDI channel | 1 | 1–16 |
| Output | 13 | 1–64, Add or Replace. The ±5 V ceiling applies only to BEAU. |

CC1 sets vibrato depth (0–full, initially full). CC11 sets expression
(silent to full, initially full). CC71 moves the contact toward the
fingerboard as it rises. CC74 increases pressure. Both start at 64.
CC64 is sustain. Crossing 64 upwards on CC68 requests a reversal.
Return it below 64 before the next request. Player CV changes how much the
player adjusts bow speed and pressure over the stroke. It is not direct
pressure CV; use CC74 for base bow pressure. For a repeated D3 figure try
Stroke at 800 ms, Player at half, then lean on CC74 and vary CC11.

Cello Body is an output-only experiment, not a room effect or a change to
the bow feedback. It adds four low resonances and may ring briefly after
release. Changes fade in or out over up to 5.3 ms; MIDI Stop clears the
ringing immediately. The archived demo below is the original sound.

[Hear the MIDI take](../listening/cello-aln/midi.wav) ·
[Compare with V4](../listening/cello-aln/README.md) ·
[Local builds and verification](BUILD.md)

This is an API 13 development build. The voice runs at 48 kHz internally.
The live controller uses the selected stroke duration while the key is
down. The matched offline scores know the release time in advance, so
their phrasing will differ. Hardware loading and headroom remain unverified.
