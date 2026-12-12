#include <distingnt/api.h>
#include "cello_body.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <chrono>
#include <ctime>
#include <limits>
#ifndef RATE
#define RATE 48000
#endif
const _NT_globals NT_globals = {RATE, 128, nullptr, 0, 0, 0};
static bool separationGray, strokeGray;
int32_t NT_algorithmIndex(const _NT_algorithm *) { return 3; }
uint32_t NT_parameterOffset() { return 1; }
void NT_setParameterGrayedOut(uint32_t slot, uint32_t parameter, bool gray) {
    assert(slot == 3 && (parameter == 18 || parameter == 2));
    if (parameter == 18)
        separationGray = gray;
    else
        strokeGray = gray;
}
using Audio = std::vector<float>;
struct Host {
    const _NT_factory *f;
    _NT_algorithm *a;
    alignas(16) uint8_t memory[8192];
    alignas(16) uint8_t dram[32768];
    int16_t v[27]{};
    Host() {
        assert(pluginEntry(kNT_selector_version, 0) == 13);
        assert(pluginEntry(kNT_selector_numFactories, 0) == 1);
        assert(!pluginEntry(kNT_selector_factoryInfo, 1));
        f = reinterpret_cast<const _NT_factory *>(pluginEntry(kNT_selector_factoryInfo, 0));
        assert(f->guid == NT_MULTICHAR('T', 'h', 'B', 'o'));
        _NT_algorithmRequirements req{};
        f->calculateRequirements(req, nullptr);
        assert(req.sram <= sizeof(memory) && req.numParameters == std::size(v));
        assert(req.dram == sizeof(dram));
        std::fill_n(memory, sizeof memory, 0x5a);
        std::fill_n(dram, sizeof dram, 0xff);
        a = f->construct({memory, dram, nullptr, nullptr}, req, nullptr);
        a->v = v;
        for (uint32_t i = 0; i < req.numParameters; i++)
            v[i] = a->parameters[i].def;
        constexpr int16_t defaults[] = {100, 4000, 80, 1, 0, 13, 0, 0, 100, 50, 100, 100, 100, 100,
                                        0, 0, 0, 33, 0, 0, 0, 105, 230, 100, 1, 0, 0};
        assert(std::equal(std::begin(v), std::end(v), std::begin(defaults), std::end(defaults)));
        assert(std::strcmp(a->parameters[7].name, "Body") == 0);
        assert(a->parameters[7].unit == kNT_unitHasStrings && a->parameters[7].max == 800);
        assert(a->parameterPages->numPages == 3);
        const auto &bow = a->parameterPages->pages[0];
        constexpr uint8_t bowParams[] = {0, 20, 1, 26, 21, 22, 23, 2};
        assert(!std::strcmp(a->parameters[26].name, "Attack") && a->parameters[26].max == 2000);
        assert(std::equal(bow.params, bow.params + bow.numParams, std::begin(bowParams), std::end(bowParams)));
        const char *names[] = {"Vibrato Delay", "Vibrato Fade", "Vibrato Depth", "Vibrato CC", "Vibrato CV"};
        const int limits[] = {2000, 2000, 200, 119, 64};
        assert(a->parameters[23].unit == kNT_unitHasStrings);
        for (int i = 0; i < 5; ++i) {
            const auto &control = a->parameters[21 + i];
            assert(!std::strcmp(control.name, names[i]) && control.min == 0 && control.max == limits[i]);
        }
        for (int i : {18, 19, 25}) {
            const auto &input = a->parameters[i];
            assert(input.unit == kNT_unitCvInput && input.min == 0 && input.max == 64);
        }
        assert(std::strcmp(a->parameters[20].name, "Stroke Type") == 0);
        assert(a->parameters[20].unit == kNT_unitEnum);
        assert(std::strcmp(a->parameters[20].enumStrings[0], "Stroke") == 0);
        assert(std::strcmp(a->parameters[20].enumStrings[1], "Gate") == 0);
        const auto &routing = a->parameterPages->pages[1];
        constexpr uint8_t routes[] = {18, 19, 3, 4, 24, 25, 16, 17, 5, 6, 14, 15};
        assert(std::strcmp(routing.name, "Routing") == 0);
        assert(std::equal(routing.params, routing.params + routing.numParams, std::begin(routes), std::end(routes)));
        assert(a->parameters[14].unit == kNT_unitAudioOutput && a->parameters[14].min == 0 &&
               a->parameters[14].max == kNT_lastBus && a->parameters[15].unit == kNT_unitOutputMode);
        assert(std::strcmp(a->parameters[5].name, "Output A") == 0);
        assert(std::strcmp(a->parameters[14].name, "Output B") == 0);
        const auto &playback = a->parameters[16];
        assert(playback.unit == kNT_unitEnum && playback.min == 0 && playback.max == 1);
        assert(std::strcmp(playback.enumStrings[0], "Separate") == 0);
        assert(std::strcmp(playback.enumStrings[1], "Stereo") == 0);
        assert(a->parameters[17].unit == kNT_unitPercent && a->parameters[17].min == 0 &&
               a->parameters[17].max == 100);
        const auto &page = a->parameterPages->pages[2];
        constexpr uint8_t indices[] = {7, 8, 9, 10, 11, 12, 13};
        assert(std::strcmp(page.name, "Body") == 0);
        assert(std::equal(page.params, page.params + page.numParams, std::begin(indices), std::end(indices)));
    }
    void set(int index, int value) {
        v[index] = value;
        f->parameterChanged(a, index);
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
    constexpr int first = RATE / 300, last = RATE / 85;
    std::array<double, last + 1> correlation{};
    for (int lag = first; lag <= last; lag++) {
        double xy = 0, xx = 0;
        for (int i = int(x.size()) - RATE / 10; i < int(x.size()); i++) {
            float a = x[i], b = x[i - lag];
            xy += a * b;
            xx += a * a + b * b;
        }
        correlation[lag] = 2 * xy / xx;
    }
    const double best = *std::max_element(correlation.begin() + first, correlation.end());
    assert(best > .8);
    // A multiple can land closer to an integer sample than the fundamental.
    // Prefer the first local peak within 0.2 percentage points of the best.
    for (int lag = first + 1; lag < last; ++lag) {
        const double c = correlation[lag];
        if (c >= best - .002 && c >= correlation[lag - 1] && c > correlation[lag + 1])
            return float(RATE) / lag;
    }
    std::abort();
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

// Drive the first and last buses, with a nonzero offset into the gate block.
Audio bowCV(Host &h, int frames, float volts, float gate, int block = 64, int delay = 0) {
    Audio out;
    for (int i = 0; i < frames; i += block) {
        float buses[64 * 128]{};
        const int n = std::min(block, frames - i);
        assert(n % 4 == 0);
        for (int j = 0; j < n; ++j) {
            buses[j] = volts;
            buses[63 * n + j] = i + j < delay ? 0 : gate;
        }
        h.f->step(h.a, buses, n / 4);
        for (int j = 0; j < n; ++j) {
            float y = buses[12 * n + j];
            assert(std::isfinite(y) && std::abs(y) <= 5);
            out.push_back(y);
        }
    }
    return out;
}

// Measure one spectral line in the settled half of a note. Low notes can
// have a much stronger harmonic than fundamental in the cello response.
double linePower(const Audio &x, double hz) {
    const size_t n = x.size() / 2;
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i) {
        const double angle = 6.283185307179586 * i;
        const double sample = x[n + i] * (1 - std::cos(angle / n));
        re += sample * std::cos(angle * hz / RATE);
        im += sample * std::sin(angle * hz / RATE);
    }
    return (re * re + im * im) / (n * n);
}

void checkRegister() {
    auto checkNote = [](const Audio &x, double note) {
        const double hz = 440 * std::exp2((note - 69) / 12.);
        const double power = linePower(x, hz);
        assert(power > 1.e-8);
        // Reject the former octave crossings and chromatic rounding.
        const double offset = std::max(1., hz * .01);
        assert(power > linePower(x, hz - offset) && power > linePower(x, hz + offset));
    };
    for (int note : {0, 12, 24, 36, 42, 43, 60, 61, 69, 72, 96, 120, 127}) {
        Host midi, cv;
        midi.set(23, 0);
        cv.set(23, 0);
        midi.on(note, 100);
        cv.set(18, 1);
        cv.set(19, 64);
        const auto x = midi.render(RATE);
        assert(x == bowCV(cv, RATE, (note - 48) / 12.f, 5));
        checkNote(x, note);
        if (note == 127)
            assert(linePower(x, 12543.85) > linePower(x, 2175.42));
    }
    Host held;
    held.set(18, 1);
    held.set(19, 64);
    held.set(20, 1);
    held.set(23, 0);
    for (float note : {42.25f, 42.75f, 60.25f, 60.75f, 81.5f})
        checkNote(bowCV(held, RATE, (note - 48) / 12.f, 5), note);
    held.event(0xe0, 0, 0);
    checkNote(bowCV(held, RATE, -10, 5), -2);
    held.event(0xe0, 127, 127);
    checkNote(bowCV(held, RATE, 10, 5), 127 + 8191. / 4096);

    // A panic must invalidate every old delay tap, even after wrapping.
    Host used, fresh;
    used.on(72);
    used.render(20000);
    used.cc(120, 0);
    used.on(0);
    fresh.on(0);
    assert(used.render(RATE) == fresh.render(RATE));
    puts("Full MIDI and fractional CV register, pitch bend extremes and delay reset passed");
}

void checkBowCV() {
    Host timed, midi;
    timed.set(18, 1);
    timed.set(19, 64);
    timed.set(1, 350);
    midi.set(1, 350);
    midi.on(48, 100);
    // Holding a gate in Stroke mode should reproduce the MIDI bow reversals.
    assert(bowCV(timed, RATE, 0, 5, 32) == midi.render(RATE, 128));
    assert(!strokeGray);
    assert(std::abs(pitch(bowCV(timed, RATE, 1, .75f)) - 261.63f) < 3);
    timed.cc(64, 127);
    timed.on(50);
    bowCV(timed, 8192, 1, 0);
    assert(!peak(bowCV(timed, 4096, 0, .75f)));
    assert(peak(bowCV(timed, 4096, 0, 1.1f)) > .01f);
    // Rerouting while high must release the old bow and require a fresh rise.
    timed.set(19, 1);
    bowCV(timed, 8192, 5, 5);
    assert(!peak(bowCV(timed, 1024, 5, 5)));
    bowCV(timed, 64, 0, 0);
    assert(peak(bowCV(timed, 4096, 1, 0)) > .01f);
    bowCV(timed, 512, 0, 0);
    assert(peak(bowCV(timed, 8192, 1, 0)) > .01f);
    timed.set(19, 0);
    bowCV(timed, 8192, 0, 0);
    assert(!peak(bowCV(timed, 1024, 0, 0)));
    timed.on(50);
    assert(std::abs(pitch(bowCV(timed, RATE, 0, 0)) - 130.81f) < 2);

    Host gateOnly;
    gateOnly.set(19, 64);
    gateOnly.set(20, 1);
    assert(std::abs(pitch(bowCV(gateOnly, RATE, 1, 5)) - 130.81f) < 2);
    gateOnly.set(20, 0);
    assert(peak(bowCV(gateOnly, 8192, 1, 5)) > .01f);

    Host shortSetting, longSetting;
    for (auto *h : {&shortSetting, &longSetting}) {
        h->set(18, 1);
        h->set(19, 64);
        h->set(20, 1);
        assert(strokeGray);
    }
    shortSetting.set(1, 350);
    longSetting.set(1, 5000);
    const auto held = bowCV(shortSetting, 6 * RATE, 0, 5, 32, 37);
    assert(held == bowCV(longSetting, 6 * RATE, 0, 5, 128, 37));
    assert(std::all_of(held.begin(), held.begin() + 37, [](float y) { return y == 0; }));
    assert(std::abs(pitch(held) - 130.81f) < 2);
    // The voice must sustain through the 350 ms and 5 s timer boundaries.
    for (int ms : {350, 5000}) {
        const int start = RATE * ms / 1000;
        assert(peak(Audio(held.begin() + start, held.begin() + start + RATE / 100)) > .01f);
    }
    assert(std::abs(pitch(bowCV(shortSetting, RATE, 2.f / 12, 5)) - 146.83f) < 2);
    for (float v : {NAN, INFINITY, -1000.f, 1000.f})
        bowCV(shortSetting, 2048, v, 5);
    bowCV(shortSetting, 8192, 0, NAN);
    assert(!peak(bowCV(shortSetting, 512, 0, 0)));
    for (int panic : {120, 123, 252, 255}) {
        assert(peak(bowCV(shortSetting, 4096, 0, 5)) > .01f);
        if (panic < 128) shortSetting.cc(panic, 0);
        else shortSetting.f->midiRealtime(shortSetting.a, panic);
        assert(!peak(bowCV(shortSetting, 4096, 0, 5)));
        bowCV(shortSetting, 64, 0, 0);
    }
    shortSetting.set(20, 0);
    assert(!strokeGray && shortSetting.v[1] == 350);
    puts("CV pitch, timed and held bows, hysteresis, release and panic passed");
}

void checkVibrato() {
    auto note = [](int delay, int fade, int depth, int key = 50) {
        Host h;
        h.set(21, delay);
        h.set(22, fade);
        h.set(23, depth);
        h.on(key);
        return h.render(RATE);
    };
    const auto straight = note(0, 0, 0), normal = note(105, 230, 100), full = note(105, 230, 200);
    const auto instant = note(0, 0, 100), late = note(500, 0, 100);
    assert(instant != straight && full != normal && normal != straight && note(105, 0, 100) != normal);
    assert(std::equal(straight.begin(), straight.begin() + RATE / 10, full.begin()));
    assert(std::equal(straight.begin(), straight.begin() + RATE / 2, late.begin()));
    assert(late != straight && note(0, 0, 200, 43) == note(0, 0, 0, 43));

    Host remap;
    remap.cc(1, 0);
    remap.set(24, 16);
    remap.cc(1, 0);
    remap.event(0xb1, 16, 0);
    remap.on(50);
    assert(remap.render(RATE) == normal);
    Host assigned, off;
    assigned.set(24, 16);
    assigned.cc(16, 0);
    assigned.on(50);
    assert(assigned.render(RATE) == straight);
    off.set(24, 0);
    off.cc(0, 0);
    off.cc(1, 0);
    off.on(50);
    assert(off.render(RATE) == normal);

    auto modulated = [](int depth, float volts, int wheel = 127) {
        Host h;
        h.set(23, depth);
        h.set(25, 1);
        h.cc(1, wheel);
        h.on(50);
        return h.render(RATE, 32, volts);
    };
    assert(modulated(0, 5) == full && modulated(200, -5) == straight);
    assert(modulated(100, 2.5f) == full && modulated(100, -2.5f) == straight);
    assert(modulated(200, 2.5f, 0) == normal);
    assert(modulated(200, 0, 63) == modulated(100, 0, 126));
    assert(modulated(200, 5) == full && modulated(0, -5) == straight);
    assert(modulated(200, NAN) == full && modulated(0, INFINITY) == straight);

    // Delay restarts at each 350 ms turn. A held gate must get past 2 s.
    Host timed, noVib, held, reference;
    for (Host *h : {&timed, &noVib, &held, &reference}) {
        h->set(19, 64);
        h->set(1, 350);
        h->set(21, 2000);
        h->set(22, 2000);
    }
    noVib.set(23, 0);
    reference.set(23, 0);
    held.set(20, 1);
    reference.set(20, 1);
    assert(bowCV(timed, 3 * RATE, 0, 5) == bowCV(noVib, 3 * RATE, 0, 5));
    assert(bowCV(held, 2 * RATE, 0, 5) == bowCV(reference, 2 * RATE, 0, 5));
    assert(bowCV(held, 3 * RATE, 0, 5) != bowCV(reference, 3 * RATE, 0, 5));
    puts("Vibrato onset, fade, depth, low register, CC routing and depth CV passed");
}

void checkAttack() {
    Host fast, slow;
    slow.set(26, 1000);
    for (Host *h : {&fast, &slow}) {
        h->set(1, 350);
        h->set(23, 0);
        h->on(50);
    }
    auto normal = fast.render(2 * RATE), longNote = slow.render(2 * RATE);
    auto rms = [](const Audio &x, int startMs, int endMs, bool differences = false) {
        const int start = startMs * RATE / 1000, end = endMs * RATE / 1000;
        double energy = 0;
        for (int i = start; i < end; ++i) {
            const double sample = differences ? x[i] - x[i - 1] : x[i];
            energy += sample * sample;
        }
        return std::sqrt(energy / (end - start));
    };
    assert(rms(longNote, 130, 190) < .2 * rms(normal, 130, 190));
    // The pressure ramp finishes across several turns, without restarting.
    assert(rms(longNote, 1540, 1600) > .8 * rms(normal, 1540, 1600));
    assert(std::abs(pitch(longNote) - 146.83f) < 2.f);

    Host held, edited;
    for (Host *h : {&held, &edited}) {
        h->set(19, 64);
        h->set(20, 1);
        h->set(26, 2000);
    }
    auto onset = bowCV(held, RATE / 5, 0, 5, 32);
    assert(onset == bowCV(edited, RATE / 5, 0, 5, 128));
    const double brush = rms(onset, 15, 45);
    assert(brush > .0005 && brush < .008);
    assert(rms(onset, 0, 6) < .1 * brush);
    assert(rms(onset, 55, 75) > .2 * brush);
    assert(rms(onset, 120, 150, true) < .2 * brush);
    // Before full contact the brush should reverse polarity half a string
    // cycle later. Test fractional pitch and a wide interval with the same gate.
    for (float volts : {-.4f, .03f, 1.75f, 3.f}) {
        Host pitched;
        pitched.set(18, 1);
        pitched.set(19, 64);
        pitched.set(26, 2000);
        const auto x = bowCV(pitched, RATE / 5, volts, 5);
        const int lag = int(.5 * RATE / (130.81278265 * std::exp2(volts)) + .5);
        double cross = 0, energy = 0;
        for (int i = RATE / 50; i < RATE * 7 / 100; ++i) {
            const double a = x[i], b = x[i - lag];
            cross += 2 * a * b;
            energy += a * a + b * b;
        }
        assert(cross < -.5 * energy);
    }
    edited.set(26, 0);
    assert(bowCV(held, RATE, 0, 5) == bowCV(edited, RATE, 0, 5));
    for (Host *h : {&held, &edited})
        bowCV(*h, 8192, 0, 0);
    const auto repeat = bowCV(held, 8192, 0, 5);
    assert(repeat != bowCV(edited, 8192, 0, 5));
    assert(!std::equal(repeat.begin() + RATE / 50, repeat.begin() + RATE / 20, onset.begin() + RATE / 50));
    held.cc(123, 0);
    assert(!peak(bowCV(held, 1024, 0, 5)));
    puts("Attack texture, sustained turns, gate retrigger and panic passed");
}

void checkBodyOutput() {
    Host split, dry, combined;
    for (Host *h : {&split, &dry, &combined}) {
        h->set(2, 30);
        h->set(5, 19);
        h->set(7, h == &dry ? 0 : 400);
        h->on(43);
    }
    // Switch routes mid-note. The interpolator must never leak the previous mix.
    constexpr int frames = 64;
    float buses[64 * frames];
    bool heardBody = false, heardTail = false;
    for (int block = 0; block < 300; ++block) {
        if (block == 180)
            for (Host *h : {&split, &dry, &combined})
                h->on(43, 0);
        constexpr int destinations[] = {0, 19, -1, 65, 20, 64, 1};
        const int dest = destinations[block % std::size(destinations)];
        const bool separate = dest == 20 || dest == 64 || dest == 1;
        split.set(14, dest);
        split.set(6, block & 1);
        split.set(15, (block >> 1) & 1);
        std::fill_n(buses, std::size(buses), .25f);
        split.f->step(split.a, buses, frames / 4);
        const auto voice = dry.render(frames);
        const auto mix = combined.render(frames);
        for (int i = 0; i < frames; ++i) {
            float main = separate ? voice[i] : mix[i];
            assert(buses[18 * frames + i] == main + (split.v[6] ? 0.f : .25f));
            if (separate) {
                float body = buses[(dest - 1) * frames + i] - (split.v[15] ? 0.f : .25f);
                assert(std::abs(voice[i] + body - mix[i]) < 1e-5f);
                heardBody |= std::abs(body) > .01f;
                heardTail |= block > 250 && voice[i] == 0 && std::abs(body) > 1e-6f;
            }
        }
        for (int bus = 1; bus <= 64; ++bus)
            if (bus != 19 && bus != dest)
                for (int i = 0; i < frames; ++i)
                    assert(buses[(bus - 1) * frames + i] == .25f);
    }
    assert(heardBody && heardTail);
    split.set(14, 20);
    split.set(15, 1);
    split.set(6, 1);
    split.f->midiRealtime(split.a, 0xfc);
    split.f->step(split.a, buses, frames / 4);
    for (int i = 18 * frames; i < 20 * frames; ++i)
        assert(buses[i] == 0);
}

void checkPlayback() {
    // Isolating each mode lets the Separate outputs serve as a reference.
    constexpr float positions[] = {.5f, -.75f, .75f, -.5f};
    for (int mode = 0; mode < 4; ++mode) {
        Host stems, stereo;
        for (Host *h : {&stems, &stereo}) {
            h->set(14, 20);
            h->set(7, 400);
            for (int m = 0; m < 4; ++m)
                h->set(10 + m, mode == m ? 100 : 0);
            h->on(43);
        }
        stereo.set(16, 1);
        stereo.set(17, 100);
        float bodyPeak = 0;
        for (int block = 0; block < 120; ++block) {
            float inputs[64 * 64]{}, outputs[64 * 64]{};
            stems.f->step(stems.a, inputs, 16);
            stereo.f->step(stereo.a, outputs, 16);
            for (int i = 0; i < 64; ++i) {
                float body = inputs[19 * 64 + i];
                bodyPeak = std::max(bodyPeak, std::abs(body));
                float difference = outputs[12 * 64 + i] - outputs[19 * 64 + i];
                assert(std::abs(difference - positions[mode] * body) < 1e-5f);
            }
        }
        assert(bodyPeak > 1e-5f);
    }

    Host stems, stereo;
    for (Host *h : {&stems, &stereo}) {
        h->set(5, 19);
        h->set(14, 20);
        h->set(7, 400);
        for (int m = 11; m < 14; ++m)
            h->set(m, 0);
        h->on(43);
    }
    constexpr int frames = 64;
    float reference[64 * frames], outputs[64 * frames];
    separationGray = false;
    auto checkWidth = [&](float expectedWidth) {
        // Ten blocks exceed the longest fade (512 host samples at 96 kHz).
        for (int block = 0; block < 10; ++block) {
            std::fill_n(reference, std::size(reference), 0.f);
            std::fill_n(outputs, std::size(outputs), 0.f);
            stems.f->step(stems.a, reference, frames / 4);
            stereo.f->step(stereo.a, outputs, frames / 4);
            for (int i = 0; i < frames; ++i) {
                float string = reference[18 * frames + i], body = reference[19 * frames + i];
                float left = outputs[18 * frames + i], right = outputs[19 * frames + i];
                assert(std::abs((left + right) - (string + body)) < 1e-5f);
                if (block == 0 && i == 0 && expectedWidth == .33f)
                    assert(std::abs(left - string) < .01f);
                if (block != 9)
                    continue;
                if (stereo.v[16] == 0) {
                    assert(left == string && right == body);
                } else {
                    assert(std::abs((left - right) - .5f * expectedWidth * body) < 1e-5f);
                    if (expectedWidth == 0) assert(left == right);
                }
            }
        }
    };
    checkWidth(1);
    assert(separationGray);
    stereo.set(16, 1);
    assert(!separationGray);
    checkWidth(.33f);
    stereo.set(17, 0);
    checkWidth(0);
    stereo.set(17, 100);
    checkWidth(1);
    stereo.set(17, 50);
    checkWidth(.5f);
    stereo.set(16, 0);
    assert(separationGray && stereo.v[17] == 50);
    checkWidth(1);
    stereo.set(16, 1);
    assert(!separationGray);
    checkWidth(.5f);
    stereo.set(7, 0);
    stems.set(7, 0);
    for (int i = 0; i < 4; ++i)
        checkWidth(.5f);
    for (int i = 0; i < frames; ++i)
        assert(outputs[18 * frames + i] == outputs[19 * frames + i]);
}

void checkParameterDisplay() {
    Host ui;
    auto display = [&](int index, int value, const char *expected) {
        char buffer[kNT_parameterStringSize]{};
        const int n = ui.f->parameterString(ui.a, index, value, buffer);
        assert(n == int(std::strlen(expected)) && std::strcmp(buffer, expected) == 0);
    };
    display(24, 0, "Off");
    display(23, 0, "0%");
    display(23, 100, "50%");
    display(23, 199, "99.5%");
    display(23, 200, "100%");
    display(7, 0, "0%");
    display(7, 100, "12.5%");
    display(7, 400, "50%");
    display(7, 799, "99.9%");
    display(7, 800, "100%");
}

void checkBody() {
    // At moderate levels only the resonator contribution scales with the mix.
    auto g2 = [](int mix) {
        Host host;
        host.set(2, 30);
        host.set(7, mix);
        host.on(43);
        host.render(4096);
        return host.render(8192);
    };
    const auto bypass = g2(0), normal = g2(100), boosted = g2(400), maximum = g2(800);
    assert(peak(maximum) > peak(boosted) && peak(boosted) > peak(normal));
    for (size_t i = 0; i < bypass.size(); ++i) {
        assert(std::abs(boosted[i] - bypass[i] - 4 * (normal[i] - bypass[i])) < 1e-5f);
        assert(std::abs(maximum[i] - bypass[i] - 2 * (boosted[i] - bypass[i])) < 1e-5f);
    }

    // Force the high-level peak protection with a resonant sine wave.
    beau::CelloBody loud;
    float maxLevel = 0;
    for (int i = 0; i < 24000; ++i) {
        float sample = 4.f * std::sin(2.f * 3.14159265f * 99 * i / 48000);
        auto y = loud.step(sample, 8, {100, 50, {150, 150, 150, 150}});
        assert(std::abs(y.mixed) < 5.f && std::abs(y.body) < 5.f);
        maxLevel = std::max(maxLevel, std::abs(y.mixed));
    }
    assert(maxLevel > 4.5f);

    // Isolated bank: unity dry path plus a peak near the 181 Hz body mode.
    beau::CelloBody response;
    const beau::CelloBody::Settings original{};
    for (int i = 0; i < 256; i++) {
        const float silent = response.step(0, 1, original).mixed;
        assert(silent == 0);
    }
    double re = 0, im = 0, dc = 0;
    for (int i = 0; i < 96000; ++i) {
        const float impulse = i == 0 ? 1.f : 0.f;
        const float wet = response.step(impulse, 1, original).body;
        const double phase = 2 * 3.141592653589793 * 181 * i / 48000;
        re += wet * std::cos(phase);
        im -= wet * std::sin(phase);
        dc += wet;
    }
    assert(std::hypot(re, im) > .30 && std::hypot(re, im) < .45);
    assert(std::abs(dc) < .001);
    const float settled = response.step(0, 1, original).mixed;
    assert(settled == 0);

    // Check the rounded coefficients for every selectable tuning/Q pair.
    // For 1 - a1*z^-1 - a2*z^-2 these are the second-order Jury conditions.
    beau::CelloBody::Bank bank;
    for (int tune = 75; tune <= 125; ++tune) {
        for (int q = 50; q <= 150; ++q) {
            bank.prepare({tune, q});
            for (const auto &p : bank.modes) {
                assert(std::abs(p.a2) < 1);
                assert(1.0 - p.a1 - p.a2 > 0 && 1.0 + p.a1 - p.a2 > 0);
            }
        }
    }

    // Isolate the 181 Hz mode. Tuning moves its peak; higher Q prolongs ringing.
    auto impulseResponse = [](int tune, int q) {
        beau::CelloBody b;
        const beau::CelloBody::Settings s{tune, q, {0, 0, 100, 0}};
        for (int i = 0; i < 256; ++i)
            b.step(0, 1, s);
        Audio tail;
        for (int i = 0; i < 12000; ++i) {
            const float x = i == 0 ? 1.f : 0.f;
            tail.push_back(b.step(x, 1, s).body);
        }
        return tail;
    };
    auto atHz = [](const Audio &tail, float hz) {
        double re = 0, im = 0;
        for (unsigned i = 0; i < tail.size(); ++i) {
            const double phase = 6.283185307179586 * hz * i / 48000;
            re += tail[i] * std::cos(phase);
            im -= tail[i] * std::sin(phase);
        }
        return std::hypot(re, im);
    };
    const auto tuned = impulseResponse(125, 100);
    assert(atHz(tuned, 226.25f) > .34 && atHz(tuned, 181) < .05);
    const auto shortRing = impulseResponse(100, 50), longRing = impulseResponse(100, 150);
    double shortEnergy = 0, longEnergy = 0;
    for (unsigned i = 2400; i < shortRing.size(); ++i) {
        shortEnergy += shortRing[i] * shortRing[i];
        longEnergy += longRing[i] * longRing[i];
    }
    assert(shortEnergy > 0 && longEnergy > 5 * shortEnergy);

    // Retuning a ringing mode leaves the first sample unchanged.
    beau::CelloBody ringing;
    for (int i = 0; i < 512; ++i)
        ringing.step(i == 256 ? 1.f : 0.f, 1, original);
    auto unchanged = ringing;
    auto low = original, high = original;
    low.tuning = 75;
    high.tuning = 125;
    const float firstEdit = ringing.step(0, 1, high).mixed;
    const float firstUnchanged = unchanged.step(0, 1, original).mixed;
    assert(firstEdit == firstUnchanged);
    for (int i = 1; i < beau::CelloBody::fadeTicks; ++i)
        ringing.step(0, 1, low);
    assert(ringing.banks[ringing.active].matches(high));
    ringing.step(0, 1, low);
    assert(ringing.banks[ringing.active ^ 1].matches(low));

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
    // Each appended index must affect a sounding note while leaving the dry path alone.
    for (int index = 8; index < 14; ++index) {
        Host ref, edited;
        for (auto *h : {&ref, &edited}) {
            h->set(7, 100);
            h->on(50);
        }
        assert(ref.render(8192) == edited.render(8192));
        const auto &param = edited.a->parameters[index];
        edited.set(index, param.def == param.min ? param.max : param.min);
        assert(ref.render(8192) != edited.render(8192));
        ref.set(7, 0);
        edited.set(7, 0);
        ref.render(1024);
        edited.render(1024);
        assert(ref.render(8192) == edited.render(8192));
    }
    Host clamped, invalid;
    for (auto *h : {&clamped, &invalid}) {
        h->set(7, 100);
        h->on(50);
    }
    for (int edge = 0; edge < 2; ++edge) {
        for (int index = 7; index < 14; ++index) {
            const auto &param = clamped.a->parameters[index];
            clamped.set(index, edge ? param.max : param.min);
            invalid.set(index, edge ? INT16_MAX : INT16_MIN);
        }
        assert(clamped.render(8192, 32) == invalid.render(8192, 128));
    }

    wet.set(7, 800);
    wet.v[4] = 1;
    // Hold all four pole corners at maximum gain, then alternate endpoints faster
    // than the crossfade while bowing, before checking that the tail dies out.
    for (int i = 0; i < 40; i++) {
        wet.cc(74, i % 2 ? 0 : 127);
        wet.set(8, i & 1 ? 75 : 125);
        wet.set(9, i & 2 ? 50 : 150);
        for (int index = 10; index < 14; ++index)
            wet.set(index, 150);
        wet.render(RATE, 128, i % 2 ? -100 : 100);
    }
    for (int i = 0; i < 1024; ++i) {
        wet.set(8, i & 1 ? 75 : 125);
        wet.set(9, i & 1 ? 150 : 50);
        wet.set(10 + i % 4, i & 4 ? 0 : 150);
        wet.render(128);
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
    puts("Resonator response, stable poles, control wiring, smoothing, extremes, bypass and panic passed");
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
    checkBowCV();
    checkRegister();
    checkVibrato();
    checkAttack();
    checkBodyOutput();
    checkPlayback();
    checkParameterDisplay();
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
