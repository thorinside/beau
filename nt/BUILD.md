# Local build and evidence

## Building and checking BEAU

From `nt/`, run `make hardware inspect` to build and inspect
`.build/Beau.o`. You need Arm GNU C++ with C++20 support, Python 3,
Make and patch. The build verifies the model files before compiling.

For host and replay checks, use Clang on macOS or Ubuntu 24.04.
On Linux, set `CXX=clang++`. On macOS, `make all` also builds the
native library. The following commands use uv for the replay environment.

```sh
make all check sanitize inspect
uv venv .build/env
uv pip install --python .build/env/bin/python unicorn==2.1.4
make emulate
```

On macOS, `make evidence` copies the hardware object and native library
to `.build/evidence`. Git ignores the build directory and object files.

## Release package

Run `make release-package` with Pandoc, WeasyPrint, DejaVu Sans and
Poppler installed. Check the files with
`(cd .build/release && sha256sum -c SHA256SUMS)`.
The ZIP contains only `programs/plug-ins/Beau.o`. The standalone object,
playing guide PDF, build provenance and checksums accompany it.

The [release workflow](../.github/workflows/release.yml) verifies pushes to
main and dev, pull requests and manual builds. A version tag must match
[VERSION](../VERSION) with a leading `v`. Only a tag push publishes the
verified artifacts. The vendored API header matches [this revision](api-revision).

## Performance controls and verification

Vibrato Delay, Fade, Depth, CC and CV append plug-in indices 21–25.
Vibrato Depth retains its original gain per raw step. The display maps
0–200 to 0–100%, with raw 100 (50%) as the default. CC scales the knob
before the CV is added. A 5 V input spans the extended range.

Attack uses index 26. The build verifies the locked model, then applies
`performance.patch` to produce a header in `.build`. Attack ramps the
periodic string and the load seen by the hand across joined strokes.
For nonzero Attack, a quiet contact sound follows the string phase
outside the feedback loop. Its amplitude moves smoothly between random
values every two cycles, with a separate noise stream that continues
across notes. The 20 ms rise and 120 ms total duration are independent
of the pressure ramp. Above 1 kHz the brush falls by 6 dB per octave.
The vibrato envelope restarts at each turn and advances at 3 kHz
up to four seconds, even
when the held bow stops advancing its reference envelope at two seconds.
The original seven native replays and MIDI demo matched `3ce91b3`
byte for byte at the new controls' defaults.

Pitch, Gate and Stroke Type append plug-in indices 18–20. The two CV buses
default to None and Stroke Type defaults to Stroke. The gate detector runs
at the host rate. Pitch tracks at the voice's 3 kHz control rate. For an
open-ended bow the 4 s reference envelope holds at its midpoint while the
string, hand and vibrato continue. Gate release uses the voice fade.
Tests cover both extreme Stroke times during a six-second hold, timed
reversals, pitch tracking, hysteresis, bus changes and panic while high.

Pitch uses the fractional MIDI note directly across 0–127. The gain
table still uses its endpoint values outside MIDI 43–60. The 8,192-sample
delay covers MIDI 0 at full downward bend (about 6,600 samples at 48 kHz).
The voice counts valid taps so note changes and panic discard history
without clearing the entire delay during playback.

From ten to seven samples per cycle (4.8 to 6.86 kHz), the bridge wave
crossfades to its fundamental to reduce aliasing. The 0.28576 amplitude
is the first sine coefficient of the selected model, measured by sampling
the bridge wave at 65,536 equally spaced phases over one period.

Playback mode and Separation use plug-in indices 16 and 17. Output A
and B retain the original Output and Body Output indices 5 and 14, with
their modes at 6 and 15. The default Separate mode preserves existing
two-bus presets. The NT UI uses `NT_algorithmIndex`, `NT_parameterOffset`
and `NT_setParameterGrayedOut` for the Separation and Stroke controls.

With Output B at None, 60
renders matched `7513839` byte for byte across MIDI 43/50/54/60, mixes
0/50/100/250/400 (raw) and Q 50/100/150%. The split taps the scaled resonator
before the combined peak limiter. Dry, body and combined samples share
one 48 kHz clock and interpolation phase. Stereo uses the same two stems
for its centre and a weighted sum of the four mode responses for its side.
Width scales the side within the remaining headroom on both channels.

Body (index 7) retains the original raw gain steps for preset
compatibility. Raw 0–800 displays as 0–100% via `parameterString`.
Raw 400 is 50% and keeps the old maximum gain. The limiter knee stays
at 4 V through the new upper half. Body Q (index 9) defaults to
50% for a broader response. At 100% tuning and Q the four bandpasses use the
prototype's original coefficients verbatim. The resonator operates before host-rate
interpolation and does not alter the locked 89-pole radiation or bridge
feedback. Tuning and Q edits crossfade two fixed-coefficient banks instead
of moving the poles of a ringing filter.

Host checks at 44.1/48/96 kHz cover the page layout, per-control response,
block-size independence, fast automation, 40 seconds at tuning/Q corners,
malformed values, decay and panic. They check the rounded coefficients for
stability at all 5,151 tuning/Q combinations. They also verify the 8×
contribution at moderate levels and drive a resonant sine into the soft
knee. Split tests cover live route changes, shared and invalid buses,
independent Add/Replace modes, recombination, tails and panic. Playback
checks cover width endpoints, intermediate balances, sum preservation,
mode transitions and the Separation grey state. ASan/UBSan
passed. Cortex-M7 replay matched the desktop bit for bit for 39,680
samples each in dry, 50%, automated 50%, body-only, automated stereo
and gate-duration CV setups. The ARM instance requests 1,560 bytes of
SRAM and 32,768 bytes of DRAM.

The timed CV replay uses a 350 ms stroke and changes pitch mid-bow.
The vibrato replay exercises a zero delay, 90 ms fade, CC16 and depth
CV with Vibrato Depth and Body at 100%. It matched the desktop bit for bit.
The attack replay uses a 500 ms pressure ramp.
The range replay drives Pitch from −4 V to +2 V and then beyond the
upper limit to +7 V.
The ARM and desktop sine functions can round differently on these phrases.
Each requires a bit-exact second pass with the desktop `sinf`.
With the original libraries, peak and relative errors were 0.146 mV
and −89.34 dB for timed CV. Attack measured 0.043 mV and
−91.05 dB. The range replay measured 0.045 mV and −89.74 dB. All require
peak error below 0.2 mV and relative error below −85 dB.

Against `3464204`, 60 renders matched byte for byte at 48 kHz, 48 frames
per block, two seconds per note. MIDI notes 43, 50, 54 and 60 at velocity
100 crossed mixes 0/25/50/99/100% with Q 50/100/144%. Player was 100%,
Stroke 396 ms, Level 61%, tuning 100%, 99 Hz mode 140% and other modes 100%.

### Earlier Resonator comparison (3464204)

To compare against `0b7bbb9`, build `make .build/native` from `nt/` in both
checkouts and run `.build/native wet > .build/wet.f32` from each `nt/`.
`cmp` both `.build/native.f32` (dry) and `.build/wet.f32` (Body at its original maximum).
Both comparisons matched byte for byte against a fresh prototype build.

ARM inspection passed: ELF32 ARM relocatable, exported `pluginEntry`, no
static BSS, 5,560 bytes instance SRAM, and unchanged imports (`NT_globals`,
`_GLOBAL_OFFSET_TABLE_`, `expf`, `memset`, `sinf`; neither `log2f` nor
`exp2f`). M7 replay measured about 2,782 instructions/frame dry, 3,046 enabled,
and 3,167 in a callback that begins a retune. These are not hardware CPU or
loader measurements.

## Original checkpoint evidence

The [player guide](README.md) covers the mappings. The [student report](../experiments/cello/student/README.md)
covers the fit. The [Apple silicon library](builds/BEAU.dylib) and
inspection logs document an earlier development build. Check the library
with `shasum -a 256 -c builds/SHA256SUMS` from this directory.

The [official API header](https://github.com/expertsleepersltd/distingNT_API/blob/c1542ab705ce288a8d3c13bf4aaaa4c88a2c22c4/include/distingnt/api.h)
is vendored verbatim at the [recorded revision](api-revision) with its MIT
notice. It declares API 13 and 64 buses. The original checkpoint had GUID
ThBo, a single factory, seven parameters and two pages. The checks below do not exercise the
firmware loader, Rack or nt_emu.

To reproduce these archived results, check out `c2bcfde` in a separate
worktree and use the same build commands. `python3 -B demo.py` also needs
FFmpeg. Both versions build with strict warnings, C++20, PIC, no exceptions
or RTTI, and disabled floating-point contraction.

The archived [test log](builds/results.txt) starts with the sanitizer run. Subsequent callbacks were measured in
the dynamic library. [Object inspection](builds/inspection.txt) shows
ELF32 little-endian ARM REL and exported pluginEntry. The loader must
provide NT_globals and resolve PIC addressing plus memset, sinf and
expf (`beau.cpp` implements float32 `log2` inline for the locked voice
header and computes base-2 exponentials via `expf`, avoiding firmware
`log2f` and `exp2f` imports). Firmware resolution is untested. There are
10,597 bytes of code and read-only data together, 236 bytes of
relocation-backed metadata and zero BSS. The instance requests 5,356
bytes SRAM and no additional DTC, ITC or DRAM. GCC reported a maximum
individual static frame of 160 bytes in Voice::update (0 bytes in
`beau_std::log2`), excluding callers and library code.

The host initializes the instance through the factory. It checks
last-note priority, duplicate notes, sustain, wrong channels, velocity
zero, panic, note changes at the exact automatic turn, pitch bend, every
expressive CC, Player CV including NaN and extremes, Add/Replace, bus 64,
and 32/128 frame identity. AddressSanitizer and UBSan passed. cppcheck
flagged aggregate definitions in the frozen voice and API headers as
lacking field defaults and reported unused factory assignments. The
instances are value initialized and the factory is read through the API.
The unmodified headers retain those diagnostics.

The internal rate is 48 kHz. Other rates use linear interpolation.
At 48 kHz, 64-frame callbacks measured 9.38 µs median, 11.63 µs p99
and 54.67 µs worst. The recorded native runs had zero wall-time and thread
CPU misses in 30,000 callbacks per sample rate (44.1, 48 and 96 kHz).
These loops run unpaced without audio I/O.

[Replay](replay.cpp) links the actual ARM object into a standalone host.
Unicorn in M7 mode could not execute a double conversion in the first
runtime library. The harness therefore links single-precision FPU multilib
math and supplies errno storage. The plugin object stays unchanged.
All 39,680 samples matched the desktop library exactly over pressure,
CV, note priority and Stop. Counting executed Thumb instructions on the
second 64-frame block gave 2,768 per frame. An earlier O3 comparison gave
3,025 and 13,483 bytes versus 10,621 at Os, so the local build uses Os.
Instruction counts include the replay wrapper and linked math. They
cannot establish hardware CPU load or available headroom.
