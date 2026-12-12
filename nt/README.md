# BEAU · playing guide

BEAU is a single bowed voice. Start on MIDI channel 1 with note 50
(D3, 146.83 Hz) at velocity 100. Listen on bus 13. It adds to the bus
by default. Hold for at least five seconds to hear the bow turn.

The newest held note wins. Releasing it returns to the last held note.
Repeating a note retriggers it and one note-off releases it. Sustain
holds the last sound after all keys lift. MIDI notes 0–127 play in their
requested octaves. The pitch wheel bends up to two semitones.
New pitches fade the old voice for 6 ms before starting. Normal key release
takes 40 ms. CC120, CC123, Stop, System Reset and a MIDI channel change
clear notes, pedals and expression immediately.

| Control | Default | Behavior |
| --- | --- | --- |
| Player | 100% | Hand response from off to full. CC2 scales this setting from zero to unity. |
| Player CV | None | Pick a bus. Add 20 percentage points per volt after CC2, clipped to 0–100%. Set Player to zero for 0–5 V, or 50% for ±2.5 V. |
| Stroke Type | Stroke | Stroke repeats timed bow strokes while held. Gate bows continuously until release. |
| Stroke | 4000 ms | 350–5000 ms per stroke, captured at the next bow change. Greyed out in Gate mode. |
| Attack | 0 ms | 0–2000 ms of extra time for bow pressure to build on a new note. Zero keeps the original attack. |
| Vibrato Delay | 105 ms | Wait 0–2000 ms after each stroke starts. |
| Vibrato Fade | 230 ms | Take 0–2000 ms to reach the selected depth. Zero starts at full depth after the delay. |
| Vibrato Depth | 50% | 0–100%. The previous maximum is now 50%. At 100% the pitch excursion doubles. |
| Vibrato CC | 1 | Off or CC1–119 on the selected MIDI channel. Scales Depth from zero to full. |
| Vibrato CV | None | Bus 1–64. Adds 20 percentage points per volt after the CC, limited to 0–100%. |
| Pitch | None | 1 V/oct input, bus 1–64. 0 V is MIDI 48 (130.81 Hz). |
| Gate | None | Gate input, bus 1–64. A rising edge starts a note and a falling edge releases it. |
| Level | 80% | Scales this voice's contribution. |
| MIDI channel | 1 | 1–16 |
| Playback mode | Separate | Separate sends string to A and resonator to B. Stereo centres the string and spreads the body modes. |
| Separation | 33% | Stereo width, 0–100%. Greyed out in Separate, with the last value retained. |
| Output A | 13 | First bus, 1–64, with its own Add or Replace mode. |
| Output B | None | Optional second bus, 1–64, with its own Add or Replace mode. |

## Bow attack

Try **Attack** at 500 ms on a sustained D3. The bow brushes the string
briefly as the note starts. With Attack above zero, the contact sound
follows the pitch and varies from note to note. It eases in over 20 ms
and fades out by 120 ms. Attack sets how gradually the pressure builds
toward the level set by the player and CC74. The voice captures Attack
at note start, including a new gate. Bow reversals and pitch changes
under a held CV gate continue the same attack. Short notes can end
before full pressure is reached.

## Vibrato

On **Bow**, try a sustained D3 (MIDI 50) with Delay at 500 ms and Fade at
300 ms. The pitch starts straight and reaches the selected depth after 800 ms.
Each timed bow reversal restarts the delay. A stroke shorter than the
delay stays straight. Choose Gate for an uninterrupted swell. Vibrato
is suppressed below 100 Hz, including unbent G2 (MIDI 43).

On **Routing**, assign **Vibrato CV** and set Depth to 0% for a 0–5 V
envelope, or 50% for ±2.5 V. Existing knob and CC settings keep their
sound. The same CV now adds twice as much vibrato, so halve the incoming
voltage to match an older modulation amount. The selected **Vibrato CC**
starts at full scale and resets to full when reassigned. Its other functions still apply
if you select a CC already in use. Choose Off for knob and CV control alone.

## Playing with CV

At the top of **Routing**, assign **Pitch** and **Gate** to your sequencer's buses.
For example, patch pitch into Input 1 and gate into Input 2. On **Bow**, choose
**Stroke Type → Stroke** and set Stroke to 500 ms to hear a reversal every
half second while the gate is high. Choose **Gate** for one continuous
bow, even beyond five seconds. Both modes release on gate low and
retain the Stroke setting. These modes also apply to held MIDI notes.

Pitch tracks continuously at 1 V/oct, including fractional semitones.
Try −1 V for MIDI 36 (65.41 Hz), 0 V for MIDI 48 (130.81 Hz), or +2 V
for MIDI 72 (523.25 Hz). The input stops at MIDI 0 (−4 V) and MIDI 127
(about +6.583 V) before pitch bend. With Pitch alone, MIDI triggers the
bow and CV supplies pitch. With Gate alone, the note is MIDI 48. CV
gates use velocity 100.

Earlier builds shifted notes into MIDI 43–60 by octaves. Sequences
outside that range now play in their original registers. Low notes
can emphasize overtones. Very high notes become quieter and more
sine-like as the upper harmonics roll off.

Gate opens at 1 V and closes at 0.5 V. A patched Gate takes over from
MIDI notes and sustain. MIDI expression, pitch bend and panic still work.
After panic or a live gate bus change, let the gate go low before the
next rise. Set Gate to None to resume MIDI note control.

## Routing and stereo width

On **Routing**, try **Output A** on Output 7 (bus 19, left) and
**Output B** on Output 8 (bus 20, right). Turn up **Body**.
In **Separate**, A carries the dry string and B carries only the
resonator, including its release tail. With **Body** at 0%, B is silent.

In **Stereo**, the dry string stays centred. **Separation** spreads the
99 and 181 Hz modes toward A and the 157 and 211 Hz modes toward B.
At 0% both channels are identical. At 100% the body is widest. Turn up
**Body** to hear the width. Mode and width changes fade over up to
5.3 ms. Level and MIDI expression affect both signals.

With B set to **None** or the same bus as A, either mode sends the
combined sound once via A. Add preserves existing bus audio. Replace
overwrites it even during silence. The ±5 V ceiling applies to BEAU's
contribution. The combined sound has its own peak protection, so loud
peaks can differ when you sum two outputs externally.

## MIDI and Player CV

CC1 scales Vibrato Depth by default. CC11 sets expression
(silent to full, initially full). CC71 moves the contact toward the
fingerboard as it rises. CC74 increases pressure. Both start at 64.
CC64 is sustain. In Stroke mode, crossing 64 upwards on CC68 requests a reversal.
Return it below 64 before the next request. Player CV changes how much the
player adjusts bow speed and pressure over the stroke. It is not direct
pressure CV; use CC74 for base bow pressure. For a repeated D3 figure try
Stroke at 800 ms, Player at half, then lean on CC74 and vary CC11.

## Body page

The resonator colors the output without changing the bow or string pitch.
It can ring briefly after release; MIDI Stop clears the tail immediately.

| Control | Range | Default | What it does |
| --- | --- | --- | --- |
| Body | 0–100% | 0% | Sets the resonator level before routing. 0% bypasses it. 50% is the previous maximum. 100% doubles that contribution before peak protection. |
| Body Tuning | 75–125% | 100% | Shifts all four body frequencies together without retuning the string. |
| Body Q | 50–150% | 50% | Lower for broader, shorter ringing. Raise for narrower, longer ringing. Saved Q values still apply. |
| 99 / 157 / 181 / 211 Hz Mode | 0–150% each | 100% each | Set each mode's contribution; 0% mutes it. The labels are the frequencies at 100% Body Tuning. |

To hear the low mode, hold G2 (MIDI 43) with Body Tuning at 100% and
Body Q at 50%. Sweep **Body** from 0% to 100%. Above 12.5%, BEAU
softens loud peaks as they approach ±5 V. At 50% and above this starts
at ±4 V. Existing presets keep their gain and show the rescaled value.

**Body** ramps by 12.5 percentage points in about 5.3 ms (42.7 ms for
the full range). Mode levels ramp over at most
32 ms, and tuning and Q crossfade over about 43 ms. Rapid tuning and Q
edits use the latest setting on the next fade. For the original voicing,
set Body Tuning, Body Q and each mode to 100%. The archived demo below
uses the original dry sound.

[Hear the MIDI take](../listening/cello-aln/midi.wav) ·
[Compare with V4](../listening/cello-aln/README.md) ·
[Local builds and verification](BUILD.md)

This is an API 13 development build. The voice runs at 48 kHz internally.
The live controller uses the selected stroke duration while the key is
down. The matched offline scores know the release time in advance, so
their phrasing will differ. Hardware CPU headroom remains unverified.
