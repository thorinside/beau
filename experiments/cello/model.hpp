#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace cello {
constexpr int rate = 192000;
constexpr double tau = 6.283185307179586, dt = 1. / rate;

inline double smooth(double x) {
    x = std::clamp(x, 0., 1.);
    return x * x * (3 - 2 * x);
}

struct Delay {
    std::array<double, 4096> line{};
    int pos = 0;
    double read(double age) const {
        if (!(age >= 1 && age < line.size() - 1))
            throw std::runtime_error("delay out of range");
        int i = int(age);
        double f = age - i;
        auto at = [&](int k) { return line[(pos - i - k) & 4095]; };
        return at(0) + f * (at(1) - at(0));
    }
    void send(double x) {
        line[pos] = x;
        pos = (pos + 1) & 4095;
    }
};

struct Filter {
    double state = 0;
    double loss(double x, double delay) { return state += (x - state) / (1 + delay); }
    double disperse(double x, double delay) {
        double a = (1 - delay) / (1 + delay);
        double y = state + a * x;
        state = x - a * y;
        return y;
    }
};

// Driving-point mobility and signed radiation share the same damped poles.
// Bilinear transform of Y(s) = peak * bw*s / (s^2 + bw*s + w^2).
struct Mode {
    double a, b, g, weight, u = 0, v = 0;
    Mode(double hz, double q, double peak, double radiation) {
        double w = std::tan(.5 * tau * hz * dt), den = 1 + w / q + w * w;
        a = 2 * (1 - w * w) / den;
        b = -(1 - w / q + w * w) / den;
        g = peak * w / q / den;
        weight = radiation / peak;
    }
    double advance(double force) {
        double y = u + g * force;
        u = v + a * y;
        v = b * y - g * force;
        return weight * y;
    }
};

struct Body {
    // Hz, Q, peak mobility (m/s/N), relative radiation. Synthetic resonances.
    // clang-format off
    std::vector<Mode> modes{
        {99,18,.008,.78}, {134,14,.006,-.53}, {157,19,.014,1.24},
        {181,24,.038,-1.4}, {211,22,.021,1.08}, {237,20,.013,-.79},
        {264,23,.012,.64}, {294,22,.008,-.9}, {321,19,.011,1.4},
        {357,26,.009,-.8}, {379,23,.012,1.15}, {417,21,.008,-.52},
        {446,27,.012,.96}, {481,25,.009,-.74}, {518,30,.008,1.1},
        {548,24,.008,-.81}, {592,27,.007,.62}, {633,31,.007,.81},
        {691,26,.006,-.56}, {733,27,.005,.85}, {782,26,.007,-.54},
        {833,29,.005,.83}, {891,26,.008,-.78}, {940,23,.006,.61},
        {1014,19,.008,-1.1}, {1064,27,.009,.67}, {1125,24,.008,.78},
        {1174,26,.006,-.77}, {1242,28,.006,.65}, {1311,22,.004,-.5},
        {1390,25,.006,.66}, {1485,21,.004,-.45}, {1540,22,.005,.59},
        {1678,23,.004,-.5}, {1764,20,.005,.55}, {1863,19,.006,-.74},
        {1997,21,.006,.79}, {2116,24,.007,-.82}, {2235,20,.007,1.0},
        {2374,18,.006,-.91}, {2493,17,.006,.8}, {2671,19,.005,-.69},
        {2830,16,.004,.61}, {3031,17,.004,-.58}, {3250,13,.003,.42},
        {3499,15,.003,-.39}, {3798,15,.003,.39}, {4065,14,.002,-.34},
        {4374,12,.002,.23}, {4785,12,.002,-.24}, {5290,11,.002,.21},
        {5830,11,.001,-.14}, {6462,10,.001,.13}, {7201,9,.001,-.1},
        {8182,8,.001,.07}, {9325,8,.001,-.05}
    };
    // clang-format on
    double admittance = 0, past = 0, reflected = 0;
    Body() {
        for (auto &m : modes)
            admittance += m.g;
    }
    double step(double incident, double z, double = 0, double = 0) {
        // v_bridge = past + admittance*force = 2*incident - force/z.
        double force = z * (2 * incident - past) / (1 + z * admittance);
        reflected = incident - force / z;
        double sound = 0;
        past = 0;
        for (auto &m : modes) {
            sound += m.advance(force);
            past += m.u;
        }
        return sound;
    }
};

struct Rosin {
    int slipping = 0;
    double solve(double delta, double load, double mobility) {
        int sign = delta > 0 ? 1 : -1;
        double d = std::abs(delta), p = load * mobility;
        if (load == 0) {
            slipping = 0;
            return 0;
        }
        if (sign != slipping && d <= 1.2 * p) {
            slipping = 0;
            return delta / mobility;
        }
        // Follow the large-slip root until its fold. A single exponential
        // has a convex x + p*mu(x). Start above the root and step down
        // while the slope is positive. Re-stick if no positive root remains.
        constexpr double scale = .08, dynamic = .32, drop = 1.2 - dynamic;
        double u = d - dynamic * p, h = drop * p;
        if (u > 0) {
            double x = u;
            for (int j = 0; j < 24; ++j) {
                double e = h * std::exp(-x / scale);
                if (e >= scale)
                    break;
                double residual = x + e - u;
                if (residual < 1e-11) {
                    slipping = sign;
                    return sign * (dynamic * load + e / mobility);
                }
                x -= residual / (1 - e / scale);
                if (x <= 0)
                    break;
            }
        }
        if (d > 1.2 * p)
            throw std::runtime_error("missed slip root");
        slipping = 0;
        return delta / mobility;
    }
};

struct String {
    Delay out, back, finger, twistB, twistF;
    Filter high, low, tb, tf;
    Filter stiffness[4];
    Rosin rosin;
    double z = .55;
    uint32_t seed = 987654321;
    Filter rough, hand, drift;
    double noise() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return seed * (2. / 4294967296.) - 1.;
    }
    template <class Bridge>
    double step(Bridge &body, double period, double beta, double speed, double load, double damp) {
        double zr = 1.8 * z / .55, ratio = 5.2;
        // Roughness perturbs contact controls only, never the output.
        double hair = rough.loss(noise(), 8);
        speed *= 1 + .11 * hair + 1.3 * hand.loss(noise(), 2400);
        load *= 1 + .13 * hair + 1.4 * drift.loss(noise(), 1500);
        // Round-trip times in samples, with DC group delays removed.
        double half = .5 * beta * period, far = (1 - beta) * period;
        double sound = body.step(out.read(half), z, period, damp);
        double b = .998 * high.loss(back.read(half - 2), 2);
        back.send(body.reflected);
        double n = finger.read(far - 4 * 8 - 4);
        for (auto &s : stiffness)
            n = s.disperse(n, 8);
        n = -damp * low.loss(n, 4);
        double r = -.94 * tb.loss(twistB.read(2 * half / ratio - 2), 2);
        double t = -.86 * tf.loss(twistF.read(far / ratio - 6), 6);
        double force = rosin.solve(speed - (b + n + r + t), load, .5 / z + .5 / zr);
        out.send(n + .5 * force / z);
        finger.send(b + .5 * force / z);
        twistB.send(t + .5 * force / zr);
        twistF.send(r + .5 * force / zr);
        return sound;
    }
};

} // namespace cello
