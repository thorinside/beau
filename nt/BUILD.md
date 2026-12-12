# Local build and evidence

The [player guide](README.md) covers the mappings. The [student report](../experiments/cello/student/README.md)
covers the fit. The checked-in [Cortex-M7 object](builds/BEAU.o) and
[Apple silicon library](builds/BEAU.dylib) are local development builds.
Check them with `shasum -a 256 -c builds/SHA256SUMS` from this directory.

The [official API header](https://github.com/expertsleepersltd/distingNT_API/blob/c1542ab705ce288a8d3c13bf4aaaa4c88a2c22c4/include/distingnt/api.h)
is vendored verbatim at the [recorded revision](api-revision) with its MIT
notice. It declares API 13 and 64 buses. GUID ThBo, a single factory,
seven parameters and two pages. No minimum firmware version has been
verified. No device, firmware loader, Rack or nt_emu test was performed.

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
provide NT_globals and resolve PIC addressing plus memset, sinf, expf,
exp2f and log2f. Firmware resolution is untested. There are 10,385 bytes
of code and read-only data together, 236 bytes of relocation-backed
metadata and zero BSS. The instance requests 5,356 bytes SRAM and no
additional DTC, ITC or DRAM. GCC reported a maximum individual static
frame of 160 bytes in Voice::update, excluding callers and library code.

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
At 48 kHz, 64-frame callbacks measured 9.58 µs median, 15.96 µs p99
and 75.63 µs worst, zero misses in 30,000. An initial 44.1 kHz run
had 23 wall-time misses with an 18.9 ms maximum. Three additional runs
with wall and thread CPU clocks had zero misses in 90,000 callbacks and
a maximum thread time of 64.67 µs. The initial spike remains unexplained.
The 96 kHz runs had no misses. These loops run unpaced without audio I/O.

[Replay](replay.cpp) links the actual ARM object into a standalone host.
Unicorn in M7 mode could not execute a double conversion in the first
runtime library. The harness therefore links single-precision FPU multilib
math and supplies errno storage. The plugin object stays unchanged.
All 39,680 samples matched the desktop library exactly over pressure,
CV, note priority and Stop. Counting executed Thumb instructions on the
second 64-frame block gave 2,771 per frame. An O3 comparison gave 3,025
and 13,483 bytes versus 10,621 at Os, so the local build uses Os.
Instruction counts include the replay wrapper and linked math. They
cannot establish hardware CPU load or available headroom.
