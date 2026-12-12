#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace beau {
constexpr int rate = 48000;
constexpr float maxSpeed = 3;
constexpr float drop = 0.72f;

// Units are normalized. v = bow velocity minus free string velocity.
// Unit admittance makes force and contact velocity correction numerically equal.
// The caller supplies finite values, |v| <= 3 and pressure in [0,1].
template<class Model>
inline float contact(const Model& model, float v, float p) {
    const float speed = std::abs(v);
    if (speed <= p) return v;
    if (p == 0) return 0;
    const float f = std::clamp(model(speed - p, p), (1-drop)*p, p);
    return std::copysign(f, v);
}

// Slip excess d = |v|-p. Solve for the loss h = p-|force|.
// Independent double-precision labels for training and scoring.
inline double teacher(double d, double p) {
    double lo = 0, hi = 0.72*p;
    for (int i=0; i<48; ++i) {
        const double h = (lo+hi)*0.5;
        if (h + 0.72*p*std::expm1(-d-h) > 0) hi = h;
        else lo = h;
    }
    return p-(lo+hi)*0.5;
}

inline float newton(float d, float a, float h) {
    const float e = a*std::exp(-d-h);
    return h-(h-a+e)/(1-e);
}

// Timed reference. Start at an upper bound and take four Newton steps.
struct Solve {
    float operator()(float d, float p) const {
        const float a = drop*p;
        float h = std::min(a, a*d/(1-a));
        for (int i=0; i<4; ++i) h = newton(d,a,h);
        return p-h;
    }
};

struct Line {
    float slope, bias;
    float operator()(float p) const { return slope*p + bias; }
};

// Each branch is the minimum of three planes sharing the same d slope.
// Topology is static. No learned parameters other than these floats.
struct Branch {
    float slope;
    std::array<Line,3> lines;
    float operator()(float d, float p) const {
        return slope*d + std::min(lines[0](p), std::min(lines[1](p), lines[2](p)));
    }
};

struct Tree {
    static constexpr size_t width = 5;
    std::array<Branch,width> branches;
    [[gnu::always_inline]] float operator()(float d, float p) const {
        // Lower tangent enforces continuity with the exact stick branch.
        float f = p - (drop/(1-drop))*d;
        for (const auto& b : branches) f = std::max(f,b(d,p));
        return f;
    }
};

// One Newton update from the approximate force.
template<class Base>
struct Corrected {
    const Base& base;
    float operator()(float d, float p) const {
        const float a = drop*p;
        const float h = p-std::clamp(base(d,p),(1-drop)*p,p);
        return p-newton(d,a,h);
    }
};

// Warp the excess coordinate to put more cells near the stick boundary.
template<int D, int P>
struct Table {
    std::array<std::array<float,D>,P> data;
    float operator()(float d, float p) const {
        const float x = d*((1+maxSpeed)*(D-1)/maxSpeed)/(1+d), y = p*(P-1);
        const int i = std::min(int(x),D-2), j = std::min(int(y),P-2);
        const auto row = [&](int k) {
            const float a = data[k][i];
            return a+(x-i)*(data[k][i+1]-a);
        };
        const float a = row(j);
        return a+(y-j)*(row(j+1)-a);
    }
};
using Small = Table<7,5>;
using Dense = Table<33,17>;
static_assert(sizeof(Tree)==140 && sizeof(Tree)==sizeof(Small));
static_assert(sizeof(Dense)==2244);
} // namespace beau
