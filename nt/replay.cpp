#include <distingnt/api.h>
#ifndef HOST
extern "C" int *__errno() {
    static int err;
    return &err;
}
#endif
const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};

extern "C" uint32_t play(float *output, unsigned blocks, unsigned bodyMix) {
    auto *f = reinterpret_cast<const _NT_factory *>(pluginEntry(kNT_selector_factoryInfo, 0));
    _NT_algorithmRequirements req{};
    f->calculateRequirements(req, nullptr);
    alignas(8) static uint8_t memory[8192];
    static float buses[64 * 64];
    const int16_t v[8] = {100, 350, 80, 1, 1, 13, 1, static_cast<int16_t>(bodyMix)};
    if (!req.sram || req.sram > sizeof memory || req.numParameters != 8)
        return 0;
    auto a = f->construct({memory, nullptr, nullptr, nullptr}, req, nullptr);
    a->v = v;
    f->midiMessage(a, 0x90, 50, 105);
    for (unsigned b = 0; b < blocks; b++) {
        if (b == 140)
            f->midiMessage(a, 0xb0, 74, 110);
        if (b == 310)
            f->midiMessage(a, 0x90, 57, 90);
        if (b == 480)
            f->midiMessage(a, 0x80, 57, 0);
        if (b == 600)
            f->midiRealtime(a, 0xfc);
        for (int j = 0; j < 64; j++)
            buses[j] = b < 75 ? -2.5f : 0;
        f->step(a, buses, 16);
        for (int j = 0; j < 64; j++)
            output[64 * b + j] = buses[12 * 64 + j];
    }
    return req.sram;
}
#ifdef HOST
#include <cstdio>
int main(int argc, char **) {
    static float buffer[620 * 64];
    if (!play(buffer, 620, argc > 1 ? 100 : 0))
        return 1;
    std::fwrite(buffer, sizeof(buffer), 1, stdout);
}
#endif
