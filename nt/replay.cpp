#include <distingnt/api.h>
#ifndef HOST
extern "C" int *__errno() {
    static int err;
    return &err;
}
#endif
const _NT_globals NT_globals = {48000, 64, nullptr, 0, 0, 0};
int32_t NT_algorithmIndex(const _NT_algorithm *) { return 0; }
uint32_t NT_parameterOffset() { return 1; }
void NT_setParameterGrayedOut(uint32_t, uint32_t, bool) {}

extern "C" uint32_t play(float *output, unsigned blocks, unsigned profile) {
    auto *f = reinterpret_cast<const _NT_factory *>(pluginEntry(kNT_selector_factoryInfo, 0));
    _NT_algorithmRequirements req{};
    f->calculateRequirements(req, nullptr);
    alignas(8) static uint8_t memory[8192];
    alignas(8) static uint8_t dram[32768];
    static float buses[64 * 64];
    int16_t v[27];
    if (!req.sram || req.sram > sizeof memory || req.dram != sizeof dram ||
        req.numParameters != sizeof(v) / sizeof(*v))
        return 0;
    auto a = f->construct({memory, dram, nullptr, nullptr}, req, nullptr);
    a->v = v;
    for (unsigned i = 0; i < req.numParameters; ++i)
        v[i] = a->parameters[i].def;
    v[1] = 350;
    v[4] = v[6] = 1;
    v[7] = profile ? 400 : 0;
    if (profile == 3 || profile == 4) {
        v[14] = 20;
        v[15] = 1;
    }
    if (profile == 4)
        v[16] = 1;
    if (profile == 5 || profile == 6) {
        v[18] = 2;
        v[19] = 64;
        v[20] = profile == 6;
    }
    if (profile == 7) {
        v[7] = 800;
        v[21] = 0;
        v[22] = 90;
        v[23] = 200;
        v[24] = 16;
        v[25] = 1;
        f->midiMessage(a, 0xb0, 16, 100);
    }
    if (profile == 8)
        v[26] = 500;
    if (profile == 9) {
        v[18] = 2;
        v[23] = 0;
    }
    const int outputBus = (v[14] ? v[14] : v[5]) - 1;
    f->midiMessage(a, 0x90, 50, 105);
    for (unsigned b = 0; b < blocks; b++) {
        if (profile == 4 && b % 100 == 50) {
            v[17] = (b / 100) % 2 ? 100 : 0;
            f->parameterChanged(a, 17);
        }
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
        for (int j = 0; j < 64; j++) {
            buses[j] = b < 75 ? -2.5f : 0;
            buses[64 + j] = b < 180 ? 0.f : .25f;
            if (profile == 9)
                buses[64 + j] = b < 200 ? -4.f : b < 400 ? 2.f : 7.f;
            buses[63 * 64 + j] = (b >= 4 && b < 400) || b >= 500 ? 5.f : 0.f;
        }
        f->step(a, buses, 16);
        for (int j = 0; j < 64; j++)
            output[64 * b + j] = buses[outputBus * 64 + j];
    }
    return req.sram;
}
#ifdef HOST
#include <cstdio>
int main(int argc, char **argv) {
    static float buffer[620 * 64];
    unsigned profile = 0;
    if (argc > 1) {
        switch (argv[1][0]) {
        case 'b': profile = 3; break;
        case 's': profile = 2; break;
        case 'i': profile = 4; break;
        case 't': profile = 5; break;
        case 'g': profile = 6; break;
        case 'v': profile = 7; break;
        case 'a': profile = 8; break;
        case 'r': profile = 9; break;
        default: profile = 1; break;
        }
    }
    if (!play(buffer, 620, profile))
        return 1;
    std::fwrite(buffer, sizeof(buffer), 1, stdout);
}
#endif
