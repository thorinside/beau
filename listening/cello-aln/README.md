# BEAU · V4 and the trained ALN

Start with [the actual MIDI plug-in](midi.wav). A held E3 opens the
17-second take. At 5 s a D3 reverses every second, with Player CV moving
from off to half to full every two seconds. At 12 s the line climbs
through B3 and C4. The capture maps 5 V to full scale.

The comparison files below put **V4 first, then ALN** with one second
of silence between them. Keep playback gain fixed. Both sides use the
same score and −4 dB trim. These are 48 kHz mono PCM16, with the trained
core receiving complete score durations. The MIDI version must react to
unknown note lengths and uses its own key-release fade.

| Compare | ALN starts | Listen for |
| --- | ---: | --- |
| [Four long tones](tone100.wav) | 21 s | The E3 gathers weight at 10 and 31 s. |
| [Six D3 strokes](turn100.wav) | 8 s | The scratch at 1–5 and 9–13 s. |
| [Three Blind Mice](song100.wav) | 21 s | Quick high C and B at 8 and 9.25 s, then 29 and 30.25 s. |
| [Melody at half Player](song50.wav) | 21 s | The soft D3 at 2.50 and 23.50 s. |
| [Slowing turns](slower.wav) | 6.28 s | V4 jumps an octave near 0.67 s. |
| [Hold into short turns](hot.wav) | 7 s | The first reversal at 3.6 and 10.6 s. |
| [Quiet turns](quiet.wav) | 5.58 s | Compare how much each catch recedes. |

[Player sweep](player.wav) is ALN alone. The E3 and reversal excerpt
starts at 0, 13 and 26 s with Player full, half and off.

The ALN often settles into a cleaner periodic tone than V4. Turn texture
and the strength of individual catches still differ. The scratch in this
version comes from filtered noise exciting the bridge and variation in the
wave phase. [Measurements and limitations](../../experiments/cello/student/README.md)
cover the full set.
