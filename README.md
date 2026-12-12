# BEAU

BEAU is a monophonic bowed cello for the Expert Sleepers disting NT.
Play it with MIDI or a pitch CV and gate. Hold a note and listen for the
bow to change direction, or play a whole phrase in one stroke by moving
the pitch CV under a steady gate.

[Download BEAU](https://github.com/thorinside/beau/releases/latest) ·
[Player's guide](nt/README.md) ·
[Hear a 17-second MIDI performance](listening/cello-aln/midi.wav)

## Play your first note

1. Copy `Beau.o` from the release to `/programs/plug-ins/` on the NT's microSD card.
   If you use the ZIP, extract it to the card's root instead. Keep one copy of the plugin.
2. Start the NT with the card inserted. Choose **Add algorithm** and select **BEAU**.
3. Monitor **Output 1**. Send D3 at velocity 100 on MIDI channel 1.
   That's MIDI note 50, 146.83 Hz. Hold it for five seconds to hear the first bow change.

**Using a sequencer?** Patch pitch into Input 1 and gate into Input 2.
On **Routing**, assign **Pitch** to Input 1 and **Gate** to Input 2.
Send a fresh gate. At 0 V pitch you'll hear MIDI note 48, 130.81 Hz.

## Three sounds to try

| For this sound | Try these settings |
| --- | --- |
| A slow entrance | On **Bow**, set **Stroke Type** to **Gate**, **Attack** to 500 ms, **Vibrato Delay** to 500 ms, and **Vibrato Fade** to 300 ms. Hold D3. The bow pressure builds before the vibrato comes in. |
| Repeated bows | Choose **Stroke** and set **Stroke** to 500 ms. Hold one note. Listen for a change of direction twice a second. |
| A resonant low G | Hold G2, MIDI note 43 at 98 Hz. On **Body**, raise **Body** from 0% to 50%. The 99 Hz resonance sits just above the note. |

**Body starts at 0%.** Raise it before trying stereo width or listening to
the body on its own. The [routing guide](nt/README.md#routing) shows how to
send the dry string and the resonator to separate effects.

## How BEAU was made

The first step was an [offline cello simulation](experiments/cello/V4.md).
It tracked 21 bundles of bow hair as they gripped and slipped against a
vibrating string. A smaller model learned the shape of the wave arriving
at the bridge from thousands of those simulated cycles. On the NT, BEAU
generates each note in real time. The bow responds to the vibrating string
as you play.

Listening on the NT changed the design. An early bow attack sounded like
a tiny snare hit across different notes. The brush now follows the pitch
of the string and lasts just 120 ms, even when the pressure takes much
longer to build.

[Compare the simulation and the plugin model](listening/cello-aln/README.md)
on the same phrases. In the six-stroke example, the smaller model starts at eight seconds.

## Explore the project

- [Build, test, and package BEAU](nt/BUILD.md)
- [Model training, listening tests, and limitations](experiments/cello/student/README.md)
- [Earlier auditions](listening/cello-v4/README.md) · [Bridge model](experiments/cello/V3.md) · [Physical model](experiments/cello/README.md)
- [Dry cello](listening/cello/README.md) · [Bow pressure feedback](listening/cello-feedback/README.md) · [Third dry cello](listening/cello-v3/README.md) · [Three contact models](listening/three-blind-mice/README.md)

## License

BEAU is licensed under the [MIT License](LICENSE).
The [disting NT API header](nt/include/distingnt/api.h) retains its own MIT notice from Expert Sleepers Ltd.
