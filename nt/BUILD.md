# Local build and evidence

## Cello Body prototype

From `nt/`, use Apple Clang, Arm GNU 15.3, Python with NumPy and Make:

```sh
make all check sanitize inspect
uv venv .build/env
uv pip install --python .build/env/bin/python unicorn==2.1.4
make emulate
```

The replay exercises both 0% and 100% Cello Body. `make evidence` copies
prototype objects to `.build/evidence`; it does not replace the archived
checkpoint binaries or audition.

The prototype preserves the seven original parameter indices and appends
Cello Body (index 7, default zero) on the Bow page. It retains the BEAU
GUID; it is an alternative build, not a second factory to load alongside
the original. It adds four fixed, damped bandpasses at 99, 157, 181 and
211 Hz on the output of the existing voice, before host-rate interpolation.
The locked 89-pole radiation and bridge feedback are unchanged. Bypass
stops the extra filters, not the original body.

The isolated impulse test checks a peak around 181 Hz, negligible DC and
a decaying tail. Host checks cover active bypass, output and pitch bounds,
32/128-frame identity with coloration on, a 40-second repeated bow with
extreme CV and alternating pressure, release and panic. ASan/UBSan and
44.1/48/96 kHz host tests passed. Each replay matched all 39,680 desktop
samples exactly. The bypassed replay also matched the rebuilt `c2bcfde`
checkpoint byte for byte (`cmp` of the two `nt/.build/native.f32` files).

ARM inspection passed with the same import set as the checkpoint, including
neither `log2f` nor `exp2f`. The prototype object is 16,720 bytes and requests
5,392 bytes of instance SRAM (+36), with no static BSS. Cortex-M7 replay
counted 2,791 instructions/frame bypassed and 2,907 enabled on the second
64-frame callback. These are not hardware CPU or loader measurements.

## Original checkpoint evidence

The [player guide](README.md) covers the mappings. The [student report](../experiments/cello/student/README.md)
covers the fit. The checked-in [Cortex-M7 object](builds/BEAU.o) and
[Apple silicon library](builds/BEAU.dylib) are local development builds.
Check them with `shasum -a 256 -c builds/SHA256SUMS` from this directory.

The [official API header](https://github.com/expertsleepersltd/distingNT_API/blob/c1542ab705ce288a8d3c13bf4aaaa4c88a2c22c4/include/distingnt/api.h)
is vendored verbatim at the [recorded revision](api-revision) with its MIT
notice. It declares API 13 and 64 buses. GUID ThBo, a single factory,
seven parameters and two pages. No minimum firmware version has been
verified. Neal reported good sound on the NT with two sequencers using
`bow.o`; this checkout builds `BEAU.o`. The file loaded on the NT was not
available for a checksum comparison. The checks below do not exercise the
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
