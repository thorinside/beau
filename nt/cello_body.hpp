#pragma once

#include <cmath>

namespace beau {
// Output coloration only: four low modes from the synthetic cello, with audition gains.
struct CelloBody {
    struct Settings {
        int tuning = 100, q = 100; // Percent of the original frequencies and Q.
        int balance[4] = {100, 100, 100, 100};
    };
    struct Mode { float b, a1, a2; };
    struct Voicing { float hz, q, gain; Mode original; };
    static constexpr Voicing voicing[] = {
        { 99, 18, .30f, {0.0001079503666f, 1.999112456f, -0.9992803309f}},
        {157, 19, .24f, {0.0001297180946f, 1.998496905f, -0.9989190159f}},
        {181, 24, .36f, {0.0001775920585f, 1.998452330f, -0.9990133775f}},
        {211, 22, .28f, {0.0001756300099f, 1.997983172f, -0.9987454999f}},
    };
    struct State { float s1, s2; };
    struct Response { float sum = 0, side = 0; };
    struct Bank {
        Mode modes[4]{};
        State states[4]{};
        int tuning = 0, q = 0;

        bool matches(const Settings &s) const { return tuning == s.tuning && q == s.q; }

        void prepare(const Settings &s) {
            tuning = s.tuning;
            q = s.q;
            for (unsigned i = 0; i < 4; ++i) {
                const auto &v = voicing[i];
                states[i] = {};
                if (tuning == 100 && q == 100) {
                    modes[i] = v.original;
                } else {
                    // Normalized 48 kHz bandpass. Use 2*cos(w) = 2 - 4*sin²(w/2)
                    // to retain the existing firmware imports.
                    const float w = v.hz * (tuning * .01f) * (6.283185307179586f / 48000);
                    const float a = std::sin(w) / (2 * v.q * (q * .01f));
                    const float half = std::sin(w * .5f);
                    const float norm = 1 + a;
                    modes[i] = {v.gain * a / norm, (2 - 4 * half * half) / norm, (a - 1) / norm};
                }
            }
        }

        Response step(float dry, const float (&levels)[4]) {
            // Alternate directions, with the two outer modes closer to centre.
            constexpr float pan[] = {.5f, -.75f, .75f, -.5f};
            Response wet;
            for (unsigned i = 0; i < 4; ++i) {
                const Mode &p = modes[i];
                State &s = states[i];
                const float x = p.b * dry;
                const float y = x + s.s1;
                s.s1 = s.s2 + p.a1 * y;
                s.s2 = p.a2 * y - x;
                // Flush inaudible state rather than paying for long subnormal tails.
                if (s.s1 * s.s1 + s.s2 * s.s2 < 1e-30f)
                    s = {};
                const float mode = y * levels[i];
                wet.sum += mode;
                wet.side += mode * pan[i];
            }
            return wet;
        }
    };

    Bank banks[2];
    float gains[4] = {1, 1, 1, 1};
    float amount = 0;
    unsigned active = 0;
    int fade = 0;
    static constexpr int fadeTicks = 2048;

    static float ramp(float value, float target, float delta) {
        if (value < target)
            return target - value <= delta ? target : value + delta;
        if (value > target)
            return value - target <= delta ? target : value - delta;
        return value;
    }

    struct Sample {
        float dry, body, mixed, side;
    };

    Sample step(float dry, float target, const Settings &settings) {
        const bool bypassed = amount == 0;
        if (bypassed && target == 0)
            return {dry, 0, dry, 0};
        amount = ramp(amount, target, 1.f / 256);
        if (amount == 0) {
            *this = {};
            return {dry, 0, dry, 0};
        }

        Bank &current = banks[active];
        Bank &next = banks[active ^ 1];
        if (bypassed) {
            current.prepare(settings);
        } else if (!fade && !current.matches(settings)) {
            // Never change the poles of a ringing filter. Crossfade two fixed,
            // stable banks and coalesce further edits until this fade finishes.
            next.prepare(settings);
            fade = fadeTicks;
        }
        for (unsigned i = 0; i < 4; ++i) {
            const float gain = settings.balance[i] * .01f;
            gains[i] = bypassed ? gain : ramp(gains[i], gain, 1.f / 1024);
        }
        Response wet = current.step(dry, gains);
        if (fade) {
            const auto incoming = next.step(dry, gains);
            const float blend = (fadeTicks - fade) * (1.f / fadeTicks);
            wet.sum += (incoming.sum - wet.sum) * blend;
            wet.side += (incoming.side - wet.side) * blend;
            if (--fade == 0)
                active ^= 1;
        }
        // Tap the resonator before the combined output's nonlinear peak protection.
        const float body = amount * wet.sum;
        return {dry, limit(body), limit(dry + body), .5f * amount * wet.side};
    }

    float limit(float y) const {
        if (amount <= 1.f)
            return y < -5.f ? -5.f : y > 5.f ? 5.f : y;

        // Ease the knee from 5 V to 4 V between 12.5% and 50%, then hold it.
        // Above it, approach the 5 V ceiling with unity slope at the join.
        const float headroom = amount >= 4.f ? 1.f : (amount - 1.f) / 3.f;
        const float knee = 5.f - headroom;
        const float excess = std::abs(y) - knee;
        if (excess <= 0.f)
            return y;
        const float limited = knee + headroom * excess / (headroom + excess);
        return y < 0.f ? -limited : limited;
    }
};
}
