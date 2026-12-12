#pragma once

namespace beau {
// Additional output coloration only. Frequencies and Q are four low modes
// from the synthetic cello in experiments/cello/model.hpp; gains are for audition.
// At 48 kHz, w = 2*pi*f/48000, a = sin(w)/(2*Q). The normalized bandpass
// numerator is gain*a/(1+a) * (1 - z^-2); the denominator is
// 1 - (2*cos(w)/(1+a))*z^-1 + ((1-a)/(1+a))*z^-2.
struct CelloBody {
    struct Mode { float b, a1, a2; };
    static constexpr Mode modes[] = {
        {0.0001079503666f, 1.999112456f, -0.9992803309f}, // 99 Hz, Q18, gain .30
        {0.0001297180946f, 1.998496905f, -0.9989190159f}, // 157 Hz, Q19, gain .24
        {0.0001775920585f, 1.998452330f, -0.9990133775f}, // 181 Hz, Q24, gain .36
        {0.0001756300099f, 1.997983172f, -0.9987454999f}, // 211 Hz, Q22, gain .28
    };
    struct State { float s1, s2; };
    State states[4]{};
    float amount = 0;

    float step(float dry, float target) {
        if (amount == 0 && target == 0)
            return dry;
        // Move at most 1/256 per internal tick; reach exact bypass on the last tick.
        constexpr float delta = 1.f / 256;
        if (amount < target)
            amount = target - amount <= delta ? target : amount + delta;
        else if (amount > target)
            amount = amount - target <= delta ? target : amount - delta;
        if (amount == 0) {
            *this = {};
            return dry;
        }
        float wet = 0;
        for (unsigned i = 0; i < sizeof(modes) / sizeof(*modes); ++i) {
            const Mode &p = modes[i];
            State &s = states[i];
            const float x = p.b * dry;
            const float y = x + s.s1;
            s.s1 = s.s2 + p.a1 * y;
            s.s2 = p.a2 * y - x;
            // Flush inaudible state rather than paying for long subnormal tails.
            if (s.s1 * s.s1 + s.s2 * s.s2 < 1e-30f)
                s = {};
            wet += y;
        }
        const float y = dry + amount * wet;
        return y < -5.f ? -5.f : y > 5.f ? 5.f : y;
    }
};
}
