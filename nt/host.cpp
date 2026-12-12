#include <distingnt/api.h>
#include "cello_body.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
#include <chrono>
#include <ctime>
#include <limits>
#ifndef RATE
#define RATE 48000
#endif
const _NT_globals NT_globals = {RATE, 128, nullptr, 0, 0, 0};
using Audio = std::vector<float>;
struct Host {
    const _NT_factory *f;
    _NT_algorithm *a;
    alignas(16) uint8_t memory[8192];
    int16_t v[8]{};
    Host() {
        assert(pluginEntry(kNT_selector_version, 0) == 13);
        assert(pluginEntry(kNT_selector_numFactories, 0) == 1);
        assert(!pluginEntry(kNT_selector_factoryInfo, 1));
        f = reinterpret_cast<const _NT_factory *>(pluginEntry(kNT_selector_factoryInfo, 0));
        assert(f->guid == NT_MULTICHAR('T', 'h', 'B', 'o'));
        _NT_algorithmRequirements req{};
        f->calculateRequirements(req, nullptr);
        assert(req.sram <= sizeof(memory) && req.numParameters == 8);
        std::fill_n(memory, sizeof memory, 0x5a);
        a = f->construct({memory, nullptr, nullptr, nullptr}, req, nullptr);
        a->v = v;
        for (uint32_t i = 0; i < req.numParameters; i++)
            v[i] = a->parameters[i].def;
        assert(v[0] == 100 && v[1] == 4000 && v[2] == 80 && v[3] == 1 && v[4] == 0 && v[5] == 13 &&
               v[6] == 0 && v[7] == 0);
        assert(a->parameterPages->numPages == 2);
    }
    void event(int status, int b, int c) { f->midiMessage(a, status, b, c); }
    void on(int key, int vel = 105) { event(0x90, key, vel); }
    void cc(int key, int value) { event(0xb0, key, value); }
    Audio render(int frames, int block = 64, float cv = 0, float init = 0) {
        Audio x;
        float bus[64 * 128];
        for (int i = 0; i < frames; i += block) {
            int n = std::min(frames - i, block);
            assert(n % 4 == 0);
            std::fill_n(bus, n * 64, init);
            std::fill_n(bus, n, cv);
            f->step(a, bus, n / 4);
            int output = (v[5] - 1) * n;
            for (int j = n; j < n * 64; j++)
                if (j < output || j >= output + n)
                    assert(bus[j] == init);
            for (int j = 0; j < n; j++) {
                float y = bus[output + j];
                assert(std::isfinite(y) && std::abs(y) <= 5 + std::abs(init));
                x.push_back(y);
            }
        }
        return x;
    }
};
float peak(const Audio &x) {
    float p = 0;
    for (auto y : x)
        p = std::max(p, std::abs(y));
    return p;
}
float pitch(const Audio &x) {
    float best = -1;
    int pos = 0;
    for (int lag = RATE / 300; lag < RATE / 85; lag++) {
        double xy = 0, xx = 0;
        for (int i = int(x.size()) - RATE / 10; i < int(x.size()); i++) {
            float a = x[i], b = x[i - lag];
            xy += a * b;
            xx += a * a + b * b;
        }
        float c = 2 * xy / xx;
        if (c > best) {
            pos = lag;
            best = c;
        }
    }
    assert(best > .8f);
    return float(RATE) / pos;
}
void check() {
    Host h;
    assert(peak(h.render(128)) == 0);
    h.event(0x91, 50, 100);
    assert(peak(h.render(128)) == 0);
    h.on(50);
    assert(std::abs(pitch(h.render(RATE)) - 146.83f) < 2);
    h.on(57);
    assert(std::abs(pitch(h.render(RATE)) - 220) < 2);
    h.on(57, 0);
    assert(std::abs(pitch(h.render(RATE)) - 146.83f) < 2);
    h.cc(64, 127);
    h.on(50, 0);
    assert(peak(h.render(8192)) > .1f);
    h.cc(64, 0);
    h.render(8192);
    assert(!peak(h.render(512)));
    h.on(50);
    h.on(50);
    h.render(4096);
    h.on(50, 0);
    h.render(8192);
    assert(!peak(h.render(512)));
    for (int b : {120, 123, 252, 255}) {
        h.on(50);
        h.cc(64, 127);
        h.render(4096);
        if (b > 127)
            h.f->midiRealtime(h.a, b);
        else
            h.cc(b, 0);
        assert(!peak(h.render(512)));
    }
    h.on(50);
    h.render(4096);
    h.v[3] = 2;
    h.f->parameterChanged(h.a, 3);
    assert(!peak(h.render(512)));
    Host left, right;
    left.v[4] = 1;
    left.v[0] = 0;
    left.on(52);
    right.on(52);
    assert(left.render(RATE, 32, 5) == right.render(RATE, 128));
    assert(left.render(RATE, 64, -100) != right.render(RATE));
    left.render(RATE, 64, std::numeric_limits<float>::quiet_NaN());
    Host cv, cc;
    cv.v[4] = 1;
    cc.cc(2, 0);
    cv.on(52);
    cc.on(52);
    assert(cv.render(RATE, 64, -5) == cc.render(RATE));
    Host bipolar, midpoint, pressure;
    bipolar.v[4] = 1;
    midpoint.v[0] = pressure.v[0] = 50;
    for (auto *p : {&bipolar, &midpoint, &pressure})
        p->on(50);
    pressure.cc(74, 127);
    auto half = midpoint.render(RATE);
    assert(bipolar.render(RATE, 64, -2.5f) == half);
    assert(pressure.render(RATE) != half);
    Host add, replace;
    add.v[5] = 64;
    replace.v[6] = 1;
    add.on(50);
    replace.on(50);
    auto x = add.render(24000, 64, 0, 1), y = replace.render(24000, 64, 0, 1);
    for (size_t i = 0; i < x.size(); i++)
        assert(x[i] == 1 + y[i]);
    Host edge;
    edge.v[1] = 350;
    edge.on(50);
    edge.render((RATE * 350 / 1000) & ~3);
    edge.on(57);
    assert(std::abs(pitch(edge.render((RATE / 4) & ~3)) - 220) < 2);
    edge.event(0xe0, 127, 127);
    assert(std::abs(pitch(edge.render((RATE / 4) & ~3)) - 246.94f) < 3);
    edge.event(0xe0, 0, 0);
    assert(std::abs(pitch(edge.render((RATE / 4) & ~3)) - 196.00f) < 3);
    edge.event(0xe0, 0, 64);
    Host range;
    range.on(43);
    assert(std::abs(pitch(range.render(RATE)) - 98.00f) < 2);
    range.on(60);
    assert(std::abs(pitch(range.render(RATE)) - 261.63f) < 3);
    for (int i = 0; i < 128; i++) {
        edge.on(i);
        edge.on(i);
    }
    for (int i = 127; i >= 0; i--) {
        edge.on(i, 0);
        edge.render(16);
    }
    edge.render(8192);
    assert(!peak(edge.render(512)));
    for (int id : {1, 2, 11, 68, 71, 74}) {
        Host a, b;
        a.on(52);
        b.on(52);
        a.render(8192);
        b.render(8192);
        a.cc(id, id == 68 ? 127 : 0);
        assert(a.render(RATE) != b.render(RATE));
    }
    puts("API, bus, note priority, turn boundary, bend, pedal, panic, CC and CV tests passed");
}

void checkBody() {
    // Isolated bank: unity dry path plus a peak near the 181 Hz body mode.
    beau::CelloBody response;
    for (int i = 0; i < 256; i++)
        assert(response.step(0, 1) == 0);
    double re = 0, im = 0, dc = 0;
    for (int i = 0; i < 96000; ++i) {
        const float impulse = i == 0 ? 1.f : 0.f;
        const float wet = response.step(impulse, 1) - impulse;
        const double phase = 2 * 3.141592653589793 * 181 * i / 48000;
        re += wet * std::cos(phase);
        im -= wet * std::sin(phase);
        dc += wet;
    }
    assert(std::hypot(re, im) > .30 && std::hypot(re, im) < .45);
    assert(std::abs(dc) < .001);
    assert(response.step(0, 1) == 0);

    Host dry, wet, split;
    wet.v[7] = split.v[7] = 100;
    for (auto *h : {&dry, &wet, &split}) {
        h->v[1] = 350;
        h->on(50);
    }
    auto x = wet.render(RATE, 32);
    assert(x == split.render(RATE, 128));
    assert(x != dry.render(RATE));
    assert(std::abs(pitch(x) - 146.83f) < 2);
    wet.v[7] = 0;
    wet.render(1024);
    dry.render(1024);
    assert(wet.render(8192) == dry.render(8192));
    wet.v[7] = 100;
    wet.v[4] = 1;
    // Over 40 seconds with repeated bow reversals and extreme routed CV/pressure.
    for (int i = 0; i < 40; i++) {
        wet.cc(74, i % 2 ? 0 : 127);
        wet.render(RATE, 128, i % 2 ? -100 : 100);
    }
    wet.on(50, 0);
    wet.render(RATE);
    assert(peak(wet.render(512)) < 1e-6f);
    wet.render(RATE);
    assert(peak(wet.render(512)) == 0);
    wet.on(43);
    assert(peak(wet.render(4096)) > .1f);
    wet.f->midiRealtime(wet.a, 0xfc);
    assert(peak(wet.render(512)) == 0);
    puts("Cello Body response, block identity, bypass, long hold, decay and panic passed");
}

void demo() {
    Host h;
    h.v[4] = 1;
    Audio tape;
    auto take = [&](int frames, float v = 0.f) {
        auto a = h.render(frames, 64, v);
        tape.insert(tape.end(), a.begin(), a.end());
    };
    h.on(52, 114);
    take(4 * RATE);
    h.on(52, 0);
    take(RATE);
    h.v[1] = 1000;
    h.on(50);
    take(2 * RATE, -5);
    take(2 * RATE, -2.5f);
    take(2 * RATE);
    h.on(50, 0);
    take(RATE);
    h.v[1] = 800;
    for (int k : {48, 50, 52, 55, 57, 59, 60, 57}) {
        h.cc(74, k < 54 ? 36 : 92);
        h.on(k, 100);
        take(RATE / 2);
        h.on(k, 0);
    }
    take(RATE);
    FILE *file = std::fopen(".build/midi.f32", "wb");
    assert(file && std::fwrite(tape.data(), sizeof(float), tape.size(), file) == tape.size());
    std::fclose(file);
    printf("MIDI demo peak %.4f V\n", peak(tape));
}

int main() {
    check();
    checkBody();
    if (RATE == 48000)
        demo();
    Host h;
    h.v[7] = 100;
    h.on(50);
    float buf[64 * 64]{};
    using Clock = std::chrono::steady_clock;
    std::vector<double> elapsed;
    elapsed.reserve(30000);
    double maxCPU = 0;
    int cpuMiss = 0;
    auto cpuTime = [] {
        timespec ts{};
        if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts)) std::abort();
        return ts.tv_sec * 1e6 + ts.tv_nsec * .001;
    };
    for (int i = 0; i < 30000; i++) {
        double cpu = cpuTime();
        auto before = Clock::now();
        h.f->step(h.a, buf, 16);
        elapsed.push_back(std::chrono::duration<double, std::micro>(Clock::now() - before).count());
        double used = cpuTime() - cpu;
        maxCPU = std::max(used, maxCPU);
        cpuMiss += used > 64e6 / RATE;
    }
    printf("Thread CPU max %.3f us, missed %d/30000\n", maxCPU, cpuMiss);
    std::sort(elapsed.begin(), elapsed.end());
    printf("Host %d Hz, 64 frames, us median %.3f p95 %.3f p99 %.3f max %.3f missed %ld/30000\n",
           RATE, elapsed[15000], elapsed[28500], elapsed[29700], elapsed.back(),
           long(elapsed.end() - std::upper_bound(elapsed.begin(), elapsed.end(), 64e6 / RATE)));
}
