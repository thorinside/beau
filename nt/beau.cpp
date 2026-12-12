#include <distingnt/api.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <new>

namespace beau_std {
using std::exp;
using std::sin;

// IEEE-754 float32 log2 avoiding libm log2f (absent from disting NT firmware).
inline float log2(float x) noexcept {
    if (!(x > 0.f))
        return -126.f;
    uint32_t bits = std::bit_cast<uint32_t>(x);
    int exp = int((bits >> 23) & 0xffu) - 127;
    if (exp == -127) {
        x *= 16777216.f;
        bits = std::bit_cast<uint32_t>(x);
        exp = int((bits >> 23) & 0xffu) - 151;
    }
    float m = std::bit_cast<float>((bits & 0x007fffffu) | 0x3f800000u);
    if (m >= 1.41421356f) {
        m *= 0.5f;
        exp += 1;
    }
    float u = (m - 1.f) / (m + 1.f);
    float u2 = u * u;
    return float(exp) + 2.88539008f * u *
                            (1.f + u2 * (0.33333334f +
                                         u2 * (0.2f + u2 * (0.14285714f + u2 * 0.11111111f))));
}
} // namespace beau_std

#define std beau_std
#include "nt_voice.hpp"
#undef std
#include "cello_body.hpp"

namespace {
using namespace beau;
constexpr Model model = {
#include "model.inc"
};
enum Param {
    Player, Stroke, Level, Channel, CV, OutputA, ModeA, BodyMix,
    BodyTune, BodyQ, Body99, Body157, Body181, Body211, OutputB, ModeB, Playback, Separation,
    PitchInput, GateInput, StrokeType, VibratoDelay, VibratoFade, VibratoDepth, VibratoCC, VibratoCV,
    Attack, Count
};
constexpr const char *playbackNames[] = {"Separate", "Stereo"};
constexpr const char *strokeTypes[] = {"Stroke", "Gate"};
constexpr _NT_parameter parameters[] = {{"Player", 0, 100, 100, kNT_unitPercent, 0, nullptr},
                                        {"Stroke", 350, 5000, 4000, kNT_unitMs, 0, nullptr},
                                        {"Level", 0, 100, 80, kNT_unitPercent, 0, nullptr},
                                        {"MIDI channel", 1, 16, 1, kNT_unitNone, 0, nullptr},
                                        NT_PARAMETER_CV_INPUT("Player CV", 0, 0)
                                        NT_PARAMETER_AUDIO_OUTPUT_WITH_MODE("Output A", 1, 13)
                                        {"Body", 0, 800, 0, kNT_unitHasStrings, 0, nullptr},
                                        {"Body Tuning", 75, 125, 100, kNT_unitPercent, 0, nullptr},
                                        {"Body Q", 50, 150, 50, kNT_unitPercent, 0, nullptr},
                                        {"99 Hz Mode", 0, 150, 100, kNT_unitPercent, 0, nullptr},
                                        {"157 Hz Mode", 0, 150, 100, kNT_unitPercent, 0, nullptr},
                                        {"181 Hz Mode", 0, 150, 100, kNT_unitPercent, 0, nullptr},
                                        {"211 Hz Mode", 0, 150, 100, kNT_unitPercent, 0, nullptr},
                                        NT_PARAMETER_AUDIO_OUTPUT_WITH_MODE("Output B", 0, 0)
                                        {"Playback mode", 0, 1, 0, kNT_unitEnum, 0, playbackNames},
                                        {"Separation", 0, 100, 33, kNT_unitPercent, 0, nullptr},
                                        NT_PARAMETER_CV_INPUT("Pitch", 0, 0)
                                        NT_PARAMETER_CV_INPUT("Gate", 0, 0)
                                        {"Stroke Type", 0, 1, 0, kNT_unitEnum, 0, strokeTypes},
                                        {"Vibrato Delay", 0, 2000, 105, kNT_unitMs, 0, nullptr},
                                        {"Vibrato Fade", 0, 2000, 230, kNT_unitMs, 0, nullptr},
                                        {"Vibrato Depth", 0, 200, 100, kNT_unitHasStrings, 0, nullptr},
                                        {"Vibrato CC", 0, 119, 1, kNT_unitHasStrings, 0, nullptr},
                                        NT_PARAMETER_CV_INPUT("Vibrato CV", 0, 0)
                                        {"Attack", 0, 2000, 0, kNT_unitMs, 0, nullptr}
};
static_assert(sizeof(parameters) / sizeof(*parameters) == Count && kNT_apiVersionCurrent == 13);
constexpr uint8_t performance[] = {Player, StrokeType, Stroke, Attack, VibratoDelay, VibratoFade, VibratoDepth, Level};
constexpr uint8_t route[] = {PitchInput, GateInput, Channel, CV, VibratoCC, VibratoCV,
                             Playback, Separation, OutputA, ModeA, OutputB, ModeB};
constexpr uint8_t resonator[] = {BodyMix, BodyTune, BodyQ, Body99, Body157, Body181, Body211};
constexpr _NT_parameterPage pages[] = {{"Bow", sizeof(performance), 0, {}, performance},
                                       {"Routing", sizeof(route), 0, {}, route},
                                       {"Body", sizeof(resonator), 0, {}, resonator}};
constexpr _NT_parameterPages menu = {sizeof(pages) / sizeof(*pages), pages};

// Unique held notes in press order. One current voice, never two during a change.
struct Keys {
    uint8_t order[128]{}, velocity[128]{};
    int count = 0, wanted = -1;
    bool pedal = false, change = false, lever = false;
    void note(int key, int value) {
        for (int i = 0; i < count; i++)
            if (order[i] == key) {
                for (int j = i + 1; j < count; j++)
                    order[j - 1] = order[j];
                --count;
                break;
            }
        if (value) {
            order[count++] = key;
            velocity[key] = value;
            wanted = key;
            change = true;
        } else if (wanted == key) {
            if (count > 0) {
                wanted = order[count - 1];
                change = true;
            } else if (!pedal)
                wanted = -1;
        }
    }
};

float noteHz(float note) {
    return 440 * std::exp(((note - 69) / 12.f) * 0.6931471805599453f);
}

struct BowContact {
    static constexpr int frames = int(.120f * fs);
    // Keep the noise stream across notes, but reset it on panic.
    uint32_t rng = 0x915a4b37u;
    float from = 0, to = 0, position = 0;
    float randomLevel() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return int32_t(rng) * (1.f / 2147483648.f);
    }
    float sample(int frame, const Voice &voice) {
        if (frame == 0) {
            from = randomLevel();
            to = randomLevel();
            position = 0;
        }
        // Vary contact smoothly over two string cycles. Modulating the
        // actual string phase keeps the noise centred on the played pitch.
        const float texture = mix(from, to, smooth(position));
        position += .5f / voice.period;
        if (position >= 1) {
            position -= 1;
            from = to;
            to = randomLevel();
        }
        const float envelope = smooth(frame / (.020f * fs)) * (1 - smooth(float(frame) / frames));
        // The string radiates less at the top of its range. Roll the brush
        // off by 6 dB per octave above 1 kHz so it stays behind the note.
        const float level = .004f * bound(voice.period * (1000.f / fs), 0, 1);
        return level * envelope * texture * std::sin(2 * pi * voice.phase);
    }
};

struct Performance {
    static constexpr float heldEnvelope = 4.f;
    static constexpr int sustainFrame = int(fs * heldEnvelope / 2);
    Voice voice;
    BowContact brush;
    CelloBody bodyColor;
    Keys keys;
    Controls c{};
    int current = -1;
    float gain = 0, player = 1, expression = 1, bend = 0, point = 0, pressure = 0;
    float vibratoScale = 1, vibratoDelay = 0, vibratoFade = 0;
    int vibratoFrame = 0;
    int attackMs = 0, attackFrames = 0, noteFrame = 0;
    float smoothedPlayer = 1, smoothedLevel = 0, smoothedBend = 0;
    float base = 0, lastNote = -1, velocity = 0, clock = 0;
    CelloBody::Sample old{}, next{};
    float stereo = -1.f, width = 0; // Initialize from the preset on the first block.
    bool turn = false, gateHigh = false;
    int duration = 0;
    void gate(float volts) {
        if (!gateHigh && volts >= 1.f) {
            gateHigh = true;
            keys.note(48, 100);
        } else if (gateHigh && volts <= .5f) {
            gateHigh = false;
            keys.note(48, 0);
        }
    }
    void cc(int which, int value) {
        float unit = value / 127.f;
        switch (which) {
        case 2:
            player = unit;
            break;
        case 11:
            expression = unit;
            break;
        case 64:
            keys.pedal = value >= 64;
            if (!keys.pedal && !keys.count)
                keys.wanted = -1;
            break;
        case 68:
            if (value >= 64 && !keys.lever && current >= 0)
                turn = true;
            keys.lever = value >= 64;
            break;
        case 71:
            point = (value - 64) / 64.f;
            break;
        case 74:
            pressure = (value - 64) / 64.f;
            break;
        }
    }
    void begin(int ms, bool joined) {
        if (!joined) {
            attackFrames = 48 * attackMs;
            noteFrame = 0;
            current = keys.wanted;
            velocity = keys.velocity[current] / 127.f;
            smoothedBend = bend;
        }
        if (voice.event > 10000)
            voice.event = 0;
        voice.start(joined);
        vibratoFrame = 0;
        turn = keys.change = false;
        duration = 48 * ms;
        c.seconds = duration ? duration / fs : heldEnvelope;
        c.join = true;
    }
    float tick(int ms, float cv, float level, bool trackPitch, float volts, float vibratoDepth,
               Voice::Delay &delay) {
        bool fading = keys.wanted < 0 || keys.change;
        if (current >= 0 && fading) {
            gain = bound(gain - (keys.wanted < 0 ? 1.f / 1920 : 1.f / 288), 0, 1);
            if (!gain) {
                current = -1;
                new (&voice) Voice{};
            }
        }
        if (current < 0) {
            if (keys.wanted < 0)
                return 0;
            begin(ms, false);
            smoothedPlayer = cv;
        } else if (!fading && ms && (turn || voice.frame >= duration))
            begin(ms, true);
        // With no scheduled turn, hold the middle of the bow envelope. The
        // string, hand and vibrato keep advancing until the actual falling edge.
        if (!ms) {
            turn = false;
            duration = 0;
            c.seconds = heldEnvelope;
            if (voice.frame >= sustainFrame + 16) {
                // Repeat one 16-sample control interval and keep the hand's
                // 150-tick observation cadence bounded for arbitrarily long gates.
                voice.frame = sustainFrame;
                if (voice.hand.tick >= 300)
                    voice.hand.tick = 150 + voice.hand.tick % 150;
            }
        }
        if (keys.wanted >= 0 && !keys.change)
            gain = bound(gain + 1.f / 240, 0, 1);
        smoothedPlayer += (cv - smoothedPlayer) * .004f;
        smoothedLevel += (level * expression - smoothedLevel) * .004f;
        smoothedBend += (bend - smoothedBend) * .006f;
        if (!(voice.frame & 15)) {
            const float note = trackPitch ? bound(48 + 12 * volts, 0, 127) : current;
            if (keys.wanted >= 0 && !keys.change && note != lastNote) {
                lastNote = note;
                base = noteHz(note);
            }
            c.hz = base * std::exp((smoothedBend / 12.f) * 0.6931471805599453f);
            c.level = .51f + .45f * velocity;
            c.beta =
                (base > 240 && base < 250 ? .115f : base >= 190 ? .109f : .106f) + .014f * point;
            c.speed = .17f;
            c.weight = (base < 140 ? .871f : base >= 190 ? .74f : .65f) * (1 + .26f * pressure);
            c.player = smoothedPlayer;
            c.contact = noteFrame < attackFrames ? smooth((noteFrame + 8.f) / attackFrames) : 1.f;
            // The held bow freezes its reference envelope at 2 s. Let the
            // vibrato clock run through the longest delay plus fade (4 s).
            const float elapsed = (vibratoFrame + 8) / fs - vibratoDelay;
            c.vibratoOnset = vibratoFade > 0 ? smooth(elapsed / vibratoFade) : float(elapsed >= 0);
            c.vibrato = vibratoDepth;
            if (vibratoFrame < 4 * fs)
                vibratoFrame += 16;
        }
        float string = voice.sample(model, c, delay);
        if (attackFrames && noteFrame < BowContact::frames)
            string += brush.sample(noteFrame, voice);
        if (noteFrame < attackFrames || noteFrame < BowContact::frames)
            ++noteFrame;
        float y = string * (gain * smoothedLevel * (.25f + .75f * velocity));
        return bound(y * 5, -5, 5);
    }
};
struct Instrument : _NT_algorithm {
    Performance p;
    Voice::Delay *delay;
    int gateBus = -1;
};
bool validBus(int bus) { return bus > 0 && bus <= kNT_lastBus; }
void panic(_NT_algorithm *a) {
    auto &p = static_cast<Instrument *>(a)->p;
    new (&p) Performance{};
    p.gateHigh = validBus(a->v[GateInput]);
}
void realtime(_NT_algorithm *a, uint8_t b) {
    if (b == 0xfc || b == 0xff)
        panic(a);
}
void midi(_NT_algorithm *a, uint8_t status, uint8_t key, uint8_t value) {
    if (status >= 0xf0) {
        realtime(a, status);
        return;
    }
    if ((status & 15) + 1 != a->v[Channel] || key >= 128 || value >= 128)
        return;
    auto &p = static_cast<Instrument *>(a)->p;
    if ((status & 0xf0) == 0xb0 && key > 0 && key <= 119 && key == a->v[VibratoCC])
        p.vibratoScale = value / 127.f;
    // A patched gate owns the single bow. Expression and panic still work.
    if (validBus(a->v[GateInput]) &&
        ((status & 0xf0) == 0x80 || (status & 0xf0) == 0x90 || ((status & 0xf0) == 0xb0 && key == 64)))
        return;
    switch (status & 0xf0) {
    case 0x80:
        p.keys.note(key, 0);
        break;
    case 0x90:
        p.keys.note(key, value);
        break;
    case 0xb0:
        if (key == 120 || key == 123)
            panic(a);
        else
            p.cc(key, value);
        break;
    case 0xe0:
        p.bend = ((value * 128 + key) - 8192) / 4096.f;
        break;
    }
}
void updateControlUi(_NT_algorithm *a) {
    const int slot = NT_algorithmIndex(a);
    if (slot < 0)
        return;
    const auto offset = NT_parameterOffset();
    NT_setParameterGrayedOut(slot, Separation + offset, a->v[Playback] != 1);
    NT_setParameterGrayedOut(slot, Stroke + offset, a->v[StrokeType] == 1);
}
void step(_NT_algorithm *a, float *bus, int blocks) {
    if (blocks <= 0 || uint32_t(blocks) > NT_globals.maxFramesPerStep / 4)
        return;
    const int n = blocks * 4, busA = a->v[OutputA], busB = a->v[OutputB];
    if (!validBus(busA))
        return;
    auto &instrument = *static_cast<Instrument *>(a);
    auto &p = instrument.p;
    instrument.gateBus = a->v[GateInput];
    float *outA = bus + (busA - 1) * n;
    const bool pair = validBus(busB) && busB != busA;
    float *outB = pair ? bus + (busB - 1) * n : nullptr;
    auto input = [&](Param param) -> const float * {
        const int route = a->v[param];
        return validBus(route) ? bus + (route - 1) * n : nullptr;
    };
    const float *player = input(CV), *pitch = input(PitchInput), *gate = input(GateInput);
    float depth = bound(a->v[Player] * .01f, 0, 1) * p.player;
    float level = bound(a->v[Level] * .01f, 0, 1);
    auto read = [a](Param i) {
        const auto &p = parameters[i];
        int v = a->v[i];
        return v < p.min ? int(p.min) : v > p.max ? int(p.max) : v;
    };
    const float bodyMix = read(BodyMix) * .01f;
    p.attackMs = read(Attack);
    const float *vibratoCV = input(VibratoCV);
    const float vibratoBase = read(VibratoDepth) * .01f * p.vibratoScale;
    p.vibratoDelay = read(VibratoDelay) / 1000.f;
    p.vibratoFade = read(VibratoFade) / 1000.f;
    const float stereo = a->v[Playback] == 1 ? 1.f : 0.f;
    const float width = read(Separation) * .01f;
    if (p.stereo < 0)
        updateControlUi(a);
    if (p.stereo < 0 || !pair) {
        p.stereo = stereo;
        p.width = width;
    }
    const CelloBody::Settings body = {read(BodyTune), read(BodyQ),
                                     {read(Body99), read(Body157), read(Body181), read(Body211)}};
    const int ms = a->v[StrokeType] == 1 ? 0 : read(Stroke);
    float ratio = fs / bound(NT_globals.sampleRate, 32000, 192000);
    for (int i = 0; i < n; i++) {
        if (gate)
            p.gate(std::isfinite(gate[i]) ? gate[i] : 0);
        const float volts = pitch && std::isfinite(pitch[i]) ? pitch[i] : 0;
        float v = player && std::isfinite(player[i]) ? player[i] : 0;
        float amount = bound(depth + .2f * v, 0, 1);
        const float mod = vibratoCV && std::isfinite(vibratoCV[i]) ? vibratoCV[i] : 0;
        const float vibrato = bound(vibratoBase + .4f * mod, 0, 2);
        p.clock += ratio;
        for (int j = 0; j < 2 && p.clock >= 1; j++) {
            p.old = p.next;
            const float dry = p.tick(ms, amount, level, pitch != nullptr, volts, vibrato, *instrument.delay);
            p.next = p.bodyColor.step(dry, bodyMix, body);
            p.clock -= 1;
        }
        if (!pair) {
            // An absent or shared B keeps the original peak-protected mono mix.
            outA[i] = (a->v[ModeA] ? 0 : outA[i]) + mix(p.old.mixed, p.next.mixed, p.clock);
            continue;
        }
        const float string = mix(p.old.dry, p.next.dry, p.clock);
        const float resonator = mix(p.old.body, p.next.body, p.clock);
        p.stereo = CelloBody::ramp(p.stereo, stereo, ratio / 256.f);
        p.width = CelloBody::ramp(p.width, width, ratio / 256.f);
        // Keep the string centred. Only the four resonances contribute to the side.
        const float mid = .5f * (string + resonator);
        const float room = 5.f - std::abs(mid);
        const float side = bound(p.width * mix(p.old.side, p.next.side, p.clock), -room, room);
        const float left = (1 - p.stereo) * string + p.stereo * (mid + side);
        const float right = (1 - p.stereo) * resonator + p.stereo * (mid - side);
        outA[i] = (a->v[ModeA] ? 0 : outA[i]) + left;
        outB[i] = (a->v[ModeB] ? 0 : outB[i]) + right;
    }
}
// Preserve the gain of stored values and display each extended range as 0–100%.
int parameterString(_NT_algorithm *, int index, int value, char *out) {
    if (index == VibratoCC && value == 0) {
        out[0] = 'O';
        out[1] = 'f';
        out[2] = 'f';
        out[3] = 0;
        return 3;
    }
    if ((index != BodyMix && index != VibratoDepth) || value < 0 || value > parameters[index].max)
        return 0;
    const int maximum = parameters[index].max;
    const int tenths = (value * 1000 + maximum / 2) / maximum;
    int n = 0;
    if (tenths >= 1000)
        out[n++] = '1';
    if (tenths >= 100)
        out[n++] = '0' + tenths / 100 % 10;
    out[n++] = '0' + tenths / 10 % 10;
    if (tenths % 10) {
        out[n++] = '.';
        out[n++] = '0' + tenths % 10;
    }
    out[n++] = '%';
    out[n] = 0;
    return n;
}
constexpr _NT_factory makeFactory() {
    _NT_factory f{};
    f.guid = NT_MULTICHAR('T', 'h', 'B', 'o');
    f.name = "BEAU";
    f.description = "Monophonic bowed cello";
    f.tags = kNT_tagInstrument;
    f.calculateRequirements = [](_NT_algorithmRequirements &req, const int32_t *) {
        req = {Count, sizeof(Instrument), sizeof(Voice::Delay), 0, 0};
    };
    f.construct = [](const _NT_algorithmMemoryPtrs &mem, const _NT_algorithmRequirements &,
                     const int32_t *) -> _NT_algorithm * {
        Instrument *a = new (mem.sram) Instrument{};
        a->delay = new (mem.dram) Voice::Delay;
        a->parameters = parameters;
        a->parameterPages = &menu;
        return a;
    };
    f.parameterChanged = [](_NT_algorithm *a, int index) {
        if (index == Channel)
            panic(a);
        if (index == VibratoCC)
            static_cast<Instrument *>(a)->p.vibratoScale = 1;
        if (index == Playback || index == StrokeType)
            updateControlUi(a);
        if (index == GateInput) {
            auto &instrument = *static_cast<Instrument *>(a);
            if (instrument.gateBus != a->v[GateInput]) {
                auto &p = instrument.p;
                new (&p.keys) Keys{};
                p.gateHigh = instrument.gateBus >= 0 && validBus(a->v[GateInput]);
                instrument.gateBus = a->v[GateInput];
            }
        }
    };
    f.step = step;
    f.parameterString = parameterString;
    f.midiRealtime = realtime;
    f.midiMessage = midi;
    return f;
}
constexpr auto factory = makeFactory();
} // namespace

uintptr_t pluginEntry(_NT_selector selector, uint32_t data) {
    switch (selector) {
    case kNT_selector_version:
        return kNT_apiVersionCurrent;
    case kNT_selector_numFactories:
        return 1;
    case kNT_selector_factoryInfo:
        return data ? 0 : reinterpret_cast<uintptr_t>(&factory);
    }
    return 0;
}
