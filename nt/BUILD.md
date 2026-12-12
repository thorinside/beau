# Local build and evidence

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

Use Apple Clang, Arm GNU 15.3, Python with NumPy, FFmpeg and Make. The
two builds use C++20, strict warnings, PIC, no exceptions or RTTI and
disabled floating-point contraction. On macOS run from this directory

```sh
make all check sanitize inspect
uv venv .build/env
uv pip install --python .build/env/bin/python unicorn==2.1.4
make emulate
python3 -B demo.py
```

The default build writes to `.build`. Use `make evidence` to refresh the
two build copies and hashes after setting up Unicorn. The [test log](builds/results.txt)
starts with the sanitizer run. Subsequent callbacks were measured in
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
