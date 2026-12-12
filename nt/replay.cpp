#include <distingnt/api.h>
#ifndef HOST
extern "C" int *__errno() {
    static int err;
    return &err;
}
#endif
const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};

extern "C" uint32_t play(float *output, unsigned blocks, unsigned profile) {
    auto *f = reinterpret_cast<const _NT_factory *>(pluginEntry(kNT_selector_factoryInfo, 0));
    _NT_algorithmRequirements req{};
    f->calculateRequirements(req, nullptr);
    alignas(8) static uint8_t memory[8192];
    static float buses[64 * 64];
    int16_t v[14];
    if (!req.sram || req.sram > sizeof memory || req.numParameters != sizeof(v) / sizeof(*v))
        return 0;
    auto a = f->construct({memory, nullptr, nullptr, nullptr}, req, nullptr);
    a->v = v;
    for (unsigned i = 0; i < req.numParameters; ++i)
        v[i] = a->parameters[i].def;
    v[1] = 350;
    v[4] = v[6] = 1;
    v[7] = profile ? 100 : 0;
    f->midiMessage(a, 0x90, 50, 105);
    for (unsigned b = 0; b < blocks; b++) {
        if (profile == 2 && b % 31 == 8) {
            bool high = (b / 31) & 1;
            v[8] = high ? 125 : 75;
            v[9] = high ? 50 : 150;
            for (int i = 10; i < 14; ++i)
                v[i] = ((i & 1) == high) ? 150 : 0;
            for (int i = 8; i < 14; ++i)
                f->parameterChanged(a, i);
        }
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
int main(int argc, char **argv) {
    static float buffer[620 * 64];
    if (!play(buffer, 620, argc < 2 ? 0 : argv[1][0] == 's' ? 2 : 1))
        return 1;
    std::fwrite(buffer, sizeof(buffer), 1, stdout);
}
#endif
