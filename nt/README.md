# BEAU playing guide

BEAU plays one bowed cello voice on the Expert Sleepers disting NT.
Use a keyboard, a CV sequencer, or both. A held note can last for one
continuous bow or a series of timed strokes.

## Getting started

### Install BEAU

1. Download `Beau.o` from the [BEAU releases](https://github.com/thorinside/beau/releases).
2. Copy it to `/programs/plug-ins/` on the microSD card. If you downloaded
   the ZIP instead, extract it at the root of the card. When upgrading,
   replace the old BEAU file so the card has only one copy of the plugin.
3. Start the NT with the card inserted. Choose **Add algorithm** and
   select **BEAU**. Check that **Bypass** is off.
4. Connect **Output 1** to your mixer. Start with the mixer level low.

BEAU uses plugin API 13, introduced in [firmware 1.15.0](https://www.expert-sleepers.co.uk/distingNTfirmwareupdates.html).
If BEAU is missing, check **Misc → Plug-ins → View info** for the scan result.

### Play with MIDI

Leave **Pitch** and **Gate** at **None**. Send MIDI note 50 at velocity 100
on channel 1. Hold this D3 at 146.83 Hz for five seconds. You'll hear the bow
turn after four seconds. Release the key to stop.

### Play with CV

1. Patch a 1 V/oct pitch signal into **Input 1** and a gate into **Input 2**.
2. On **Routing**, set **Pitch** to Input 1 and **Gate** to Input 2.
3. Start with the gate low. Raise it above 1 V. With pitch at 0 V,
   you'll hear MIDI note 48 at 130.81 Hz.
4. Keep the gate high and slide the pitch up by 1 V. The note rises
   an octave without a new attack. Lower the gate to release the note.

### Hear the body

The initial sound is the dry string. On the **Body** page, turn **Body**
up to 50%. Try G2, MIDI note 43 at 98 Hz. It excites the lowest resonance
at 99 Hz. Save your NT preset to keep the settings.

### How the sound was made

BEAU began with a simulation of 21 bundles of bow hair gripping and
slipping against a string. A smaller model learned the wave shape at
the bridge from thousands of simulated cycles. It generates the sound
as you play. Listening tests on the NT led to a shorter bow brush that
tracks the pitch of each note.

## Bow

Use **Stroke Type** to decide what happens while you hold a key or gate.
**Stroke** changes direction at regular intervals. **Gate** keeps one bow
going until release. Both choices work with MIDI and CV.

| Control | Default | Range and effect |
| --- | --- | --- |
| Player | 100% | 0–100%. Sets how strongly the simulated hand adjusts speed and pressure during a stroke. |
| Stroke Type | Stroke | Stroke or Gate. Gate greys out the time control and keeps its setting. |
| Stroke | 4000 ms | 350–5000 ms per stroke. A change takes effect at the next turn or new note. |
| Attack | 0 ms | 0–2000 ms of extra time for bow pressure to build. |
| Vibrato Delay | 105 ms | 0–2000 ms before vibrato begins on each stroke. |
| Vibrato Fade | 230 ms | 0–2000 ms to reach the selected depth after the delay. |
| Vibrato Depth | 50% | 0–100%. Zero removes vibrato unless a CV adds it back. |
| Level | 80% | 0–100%. Adjusts the volume of both outputs. |

### A slow entrance

Select **Gate**. Set **Attack** and **Vibrato Delay** to 500 ms each.
Set **Vibrato Fade** to 300 ms. Play D3. The pressure builds for half a
second. The vibrato then grows to full depth by 800 ms.

With **Attack** above zero, you hear a brief brush that follows the
string's pitch. It fades in over 20 ms and ends by 120 ms. A longer
attack stretches the pressure ramp alone. Play a fresh note to hear a change.

### Repeated bows

Choose **Stroke**, set **Stroke** to 500 ms, and hold D3. Each reversal
restarts the vibrato delay. At a delay of 500 ms the note stays straight.
Lower the delay to 100 ms to let vibrato through on each stroke.

A reversal leaves the attack ramp running. The same applies to a pitch
slide under a held CV gate. Below 100 Hz, BEAU suppresses vibrato.
Use D3 to check the effect.

## Routing

The NT numbers its inputs as buses 1–12 and outputs as buses 13–20.
Buses 21–64 are internal. Choose **None** to disconnect an optional input.

| Control | Default | What to connect |
| --- | --- | --- |
| Pitch | None | A 1 V/oct pitch source. The input tracks continuously between semitones. |
| Gate | None | A gate opens at 1 V and closes at 0.5 V. It triggers at velocity 100. |
| MIDI channel | 1 | Choose channel 1–16 for notes and controllers. |
| Player CV | None | An envelope or pedal to vary the hand response. |
| Vibrato CC | 1 | Choose Off or CC1–119 to control vibrato depth. |
| Vibrato CV | None | An envelope or pedal to vary vibrato depth. |
| Playback mode | Separate | Separate or Stereo. Assign two distinct output buses to hear the difference. |
| Separation | 33% | 0–100% stereo width. Separate greys it out and retains the value. |
| Output A | Output 1 | Bus 13 by default. Choose any bus from 1 to 64. |
| Output A mode | Add | Add or Replace. |
| Output B | None | Optional second output on any bus from 1 to 64. |
| Output B mode | Add | Add or Replace. |

### Combine MIDI and CV

| Assigned inputs | What starts the bow | What sets the pitch |
| --- | --- | --- |
| Neither | MIDI notes and sustain | MIDI note |
| Pitch only | MIDI notes and sustain | Pitch CV |
| Gate only | Gate | MIDI note 48 at 130.81 Hz |
| Pitch and Gate | Gate | Pitch CV |

With **Gate** assigned, MIDI notes and sustain have no effect. Pitch bend
and other expression controls still work. After a gate bus change or panic,
let the gate go low before the next rise.

Pitch CV spans MIDI notes 0 to 127 before pitch bend, from −4 V to about
+6.583 V. A voltage of −1 V plays MIDI note 36 at 65.41 Hz. At +2 V you'll
hear MIDI note 72 at 523.25 Hz. Very high notes grow quieter as the upper
harmonics fall away.

## Body and outputs

The **Body** page adds four resonances to the string. Each one responds
most strongly when a note or one of its harmonics lands near that frequency.
The body can ring briefly after you release a note.

| Control | Default | Range and effect |
| --- | --- | --- |
| Body | 0% | 0–100%. Raises the resonator level. At zero the resonator is silent. |
| Body Tuning | 100% | 75–125%. Shifts all four resonances together. The string stays in tune. |
| Body Q | 50% | 50–150%. Lower values give a broad, short response. Higher values give a narrower, longer ring. |
| 99, 157, 181 and 211 Hz Mode | 100% each | 0–150% per mode. Set a mode to zero to mute it. The labels show the frequencies at 100% tuning. |

### Mono

Leave **Output B** at **None**. Output A carries the combined sound in
either playback mode. Assigning A and B to the same bus also produces a
single mix.

### Mix the string and body yourself

On **Routing**, assign **Output A** to Output 7, bus 19, and **Output B**
to Output 8, bus 20. Choose **Separate**. Raise **Body** to 50% and play G2.

Listen to A for the dry string. Solo B to hear the resonator and its tail.
Try a long reverb on B while keeping A dry. Changing **Body** affects B alone.

### Stereo

Keep those outputs and switch to **Stereo**. Pan A left and B right.
At 0% **Separation** both sides sound identical. Raise it to 75%.
The string stays centred. The 99 and 181 Hz modes lean left, while
the 157 and 211 Hz modes lean right. The width cancels when you sum
the channels to mono.

### Share a bus

**Add** preserves audio already on the bus. **Replace** overwrites that
audio even while BEAU is silent. BEAU limits its own contribution to
±5 V. Other sounds on a shared bus can raise the total above that level.
The mono mix has its own peak protection, so an external sum can differ
on loud peaks.

## MIDI and expression

The newest held note takes priority. Release it to return to the previous
held note. Playing the same note twice retriggers it. One note-off releases
it. BEAU covers MIDI notes 0–127 in their original octaves. A note change
fades the old voice over 6 ms. A normal release takes up to 40 ms.

| Message | What you hear |
| --- | --- |
| Pitch wheel | Bend up or down by two semitones. |
| CC1 by default | Scales **Vibrato Depth** from zero to the knob setting. Change **Vibrato CC** on Routing to use another controller. |
| CC2 | Scales **Player** from zero to the knob setting. |
| CC11 | Expression controls both outputs from silence to full level. |
| CC64 | Values of 64 and above sustain the last note after you lift the keys. |
| CC68 | In Stroke mode, cross 64 upwards to reverse the bow. Return below 64 before the next request. |
| CC71 | Higher values move the contact point toward the fingerboard. Starts at 64. |
| CC74 | Higher values increase bow pressure. Starts at 64. |

Player, vibrato and expression controllers start at full scale.
Reassigning **Vibrato CC** resets its scale to full. Choose **Off** for
knob and CV control alone. If you choose a CC already in use, both
functions respond.

### Control depth with an envelope

Set **Vibrato Depth** to 0% and patch a 0–5 V envelope to **Vibrato CV**.
Each volt adds 20 percentage points after the CC. The result stays
between 0% and 100%. For a bipolar signal of ±2.5 V, start at 50%
with the controller at full scale. **Player CV** follows the same rule.

### If a note sticks or goes silent

- **Stuck note**. Send CC120 or CC123 on the selected channel. MIDI Stop,
  System Reset and a channel change also clear notes, sustain, expression
  state and the body tail.
- **Silent keyboard**. Set **Gate** to **None**. Check the MIDI channel,
  Level, CC11 and Bypass. Monitor A first.
- **Silent B or no width**. Choose distinct output buses and raise **Body**.
  Use **Stereo** for width or **Separate** to hear the body alone on B.
