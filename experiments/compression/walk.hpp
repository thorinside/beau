#pragma once

#include "contact.hpp"
#include <cstdint>

namespace beau {
// Generalize the audio exporter's balanced intervals and tagged child refs.
// Pressure chooses a band. Within a band, excess thresholds move with p.
struct DecisionTypes {
    using Ref = uint16_t;
    static constexpr Ref leaf = 0x8000, fallback = 0xffff;
    static constexpr float guard = 0.0001f;
    struct Pressure { float cut; Ref low, high; };
    struct Excess { Line cut; Ref low, high; };
    static_assert(sizeof(Pressure)==8 && sizeof(Excess)==12);

    struct Work { int bands=0, splits=0; bool full=false; };
};

// Identical traversal for vector-backed and generated storage.
template<class Storage>
struct Walk : DecisionTypes {
    // ID zero is the fixed tangent. All other IDs index the original lines.
    float plane(Ref id, float d, float p) const {
        if (id==0) return p - (drop/(1-drop))*d;
        const auto& b = static_cast<const Storage&>(*this).model.branches[(id-1)/3];
        return b.slope*d + b.lines[(id-1)%3](p);
    }

    template<bool trace>
    float evaluate(float d, float p, Work& work) const {
        const auto& data = static_cast<const Storage&>(*this);
        Ref r = data.root;
        while (!(r & leaf)) {
            const auto& n = data.pressure[r];
            if constexpr (trace) ++work.bands;
            r = p > n.cut ? n.high : n.low;
        }
        if (r != fallback) {
            r ^= leaf;
            while (!(r & leaf)) {
                const auto& n = data.excess[r];
                if constexpr (trace) ++work.splits;
                const float cut = n.cut(p);
                if (std::abs(d-cut) <= guard) {
                    r = fallback;
                    break;
                }
                r = d > cut ? n.high : n.low;
            }
            if (r != fallback) return plane(r ^ leaf,d,p);
        }
        if constexpr (trace) work.full = true;
        return data.model(d,p);
    }
    float operator()(float d, float p) const {
        Work unused;
        return evaluate<false>(d,p,unused);
    }
};

} // namespace beau
