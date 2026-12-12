#pragma once

#include "model.hpp"

namespace cello {

// C, G, D, A. Each notch has a tangent (bow direction) and normal port.
using Ports = std::array<double, 8>;
using Matrix = std::array<Ports, 8>;
constexpr Ports impedance{1.05, 1.05, .74, .74, .55, .55, .42, .42};
constexpr Ports openHz{65.4064, 65.4064, 97.9989, 97.9989, 146.8324, 146.8324, 220, 220};

inline double dot(const Ports &a, const Ports &b) {
    double sum = 0;
    for (int i = 0; i < 8; ++i)
        sum += a[i] * b[i];
    return sum;
}

struct Resonance {
    Mode pole;
    Ports shape;
};

struct BridgeBank {
    std::vector<Resonance> modes;
    Ports past{}, outgoing{};
    Matrix lower{};

    BridgeBank() {
        // Seeded variation of geometry and modal parameters, once at construction.
        uint32_t seed = 4815;
        auto vary = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return seed * (2. / 4294967296.) - 1.;
        };
        auto add = [&](Mode pole, double hz) {
            // Arc in units of bridge height. Low modes rock about a point
            // near the feet. Upper modes admit local notch deformation.
            double pivot = .36 - .49 * smooth((hz - 160) / 550) + .12 * vary();
            double flex = smooth((hz - 900) / 850);
            Ports s;
            for (int j = 0; j < 4; ++j) {
                double theta = .25 * (j - 1.5), c = std::cos(theta), t = std::sin(theta);
                double x = .92 * t, y = .08 + .92 * c;
                double vx = y + flex * .55 * vary(), vy = pivot - x + flex * .75 * vary();
                s[2*j] = c * vx - t * vy;
                s[2*j+1] = t * vx + c * vy;
            }
            pole.g *= .95; // global mobility scale from the fixed-control trials
            modes.push_back({pole, s});
        };

        // Keep v2's principal resonances. Share their upper-band mobility
        // and acoustic power with a denser population of overlapping modes.
        Body base;
        for (auto pole : base.modes) {
            double hz = std::acos(pole.a / (1 - pole.b)) * rate / tau;
            double share = 1 - .56 * smooth((hz - 450) / 900);
            pole.g *= share;
            pole.weight /= std::sqrt(share);
            add(pole, hz);
        }
        for (int i = 0; i < 360; ++i) {
            double hz = 565 + 25 * i + 10 * vary();
            double q = 36 + 11 * vary();
            auto hill = [hz](double center, double width) {
                double x = (hz - center) / width;
                return 1 / (1 + x*x);
            };
            double envelope = .23 + .62 * hill(1020, 330) + .94 * hill(2230, 540);
            double overlap = hz / (25 * q);
            double peak = .003 * envelope / (1 + overlap);
            double radiation = .77 * envelope * vary() / std::sqrt(1 + overlap);
            add(Mode(hz, q, peak, radiation), hz);
        }

        // Constant SPD system (Z^-1 + G) F = 2 incident - past.
        for (int i = 0; i < 8; ++i) {
            for (int j = 0; j <= i; ++j) {
                double a = i == j ? 1 / impedance[i] : 0;
                for (const auto &m : modes)
                    a += m.pole.g * m.shape[i] * m.shape[j];
                for (int k = 0; k < j; ++k)
                    a -= lower[i][k] * lower[j][k];
                lower[i][j] = i == j ? std::sqrt(a) : a / lower[j][j];
            }
        }
    }

    double scatter(const Ports &incoming) {
        Ports force;
        for (int i = 0; i < 8; ++i) {
            double v = 2 * incoming[i] - past[i];
            for (int j = 0; j < i; ++j)
                v -= lower[i][j] * force[j];
            force[i] = v / lower[i][i];
        }
        for (int i = 7; i >= 0; --i) {
            for (int j = i+1; j < 8; ++j)
                force[i] -= lower[j][i] * force[j];
            force[i] /= lower[i][i];
            outgoing[i] = incoming[i] - force[i] / impedance[i];
        }
        double sound = 0;
        past.fill(0);
        for (auto &m : modes) {
            sound += m.pole.advance(dot(force, m.shape));
            for (int j = 0; j < 8; ++j)
                past[j] += m.shape[j] * m.pole.u;
        }
        return sound;
    }
};

struct ReturnPath {
    Delay delay;
    Filter loss, stiffness[4];
    double read(double period, double gain) {
        double v = delay.read(period - 36);
        for (auto &s : stiffness)
            v = s.disperse(v, 8);
        return -gain * loss.loss(v, 4);
    }
};

struct CoupledBody {
    BridgeBank bank;
    std::array<ReturnPath, 8> returns;
    Ports openGain{};
    CoupledBody() {
        for (int j = 0; j < 8; ++j)
            openGain[j] = std::exp(-13 / openHz[j]);
    }
    double reflected = 0;
    int active = -1;

    double step(double incident, double z, double period, double damp) {
        int bow = z == impedance[2] ? 2 : 4;
        if (z != impedance[bow])
            throw std::runtime_error("unknown bowed register");
        if (active != bow) {
            // The single played guide follows v2's detached register changes.
            // Clear stored returns whose length or role just changed.
            if (active >= 0) {
                returns[bow] = {};
                returns[active] = {};
                returns[active+1] = {};
                returns[bow+1] = {};
            }
            active = bow;
        }
        Ports incoming;
        for (int j = 0; j < 8; ++j) {
            if (j == bow)
                incoming[j] = incident;
            else if (j == bow+1)
                incoming[j] = returns[j].read(period, .97 * damp);
            else
                incoming[j] = returns[j].read(rate / openHz[j], openGain[j]);
        }
        double sound = bank.scatter(incoming);
        for (int j = 0; j < 8; ++j)
            if (j != bow)
                returns[j].delay.send(bank.outgoing[j]);
        reflected = bank.outgoing[bow];
        return sound;
    }
};

} // namespace cello
