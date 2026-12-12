#pragma once
#include "coupled.hpp"
#include <chrono>

namespace cello::v4 {
constexpr int sub = 10, sites = 21, flight = 5;
constexpr double h = dt / sub;

// Cell averages in a graded column, surface first. Dimensionless temperature.
// Explicit finite volumes, insulated top except for slip work, cold substrate.
struct Film {
    static constexpr int layers = 12;
    std::array<double, layers> heat{};
    void advance(double watts) {
        double flux = watts * h * 32000;
        for (int j = 0; j < layers; j++) {
            double next = j + 1 < layers ? heat[j + 1] : 0;
            double out = (.115 / (j + 1.5)) * (heat[j] - next);
            heat[j] += (flux - out) * (1. / (j + 1));
            flux = out;
        }
    }
};

struct Hair {
    Rosin rosin;
    Film film;
    double stretch = 0, work = 0;
    double contact(double speed, double normal, double mobility) {
        // Backward Euler Kelvin-Voigt strand: F = K*x_new + C*dx/dt.
        constexpr double k = 280000.0 / sites, c = 1.5 / sites, compliance = 1 / (c + h * k);
        double free = speed + compliance * k * stretch;
        double hot = film.heat[0];
        double grip = 1.6 - 0.45 * hot / (1 + hot);
        double f = rosin.solve(free, normal * grip, mobility + compliance);
        stretch += h * compliance * (f - k * stretch);
        double slip = free - (mobility + compliance) * f;
        work = rosin.slipping ? f * slip : 0;
        film.advance(work * sites);
        return f;
    }
};

struct Waves {
    double b = 0, n = 0, r = 0, t = 0;
    Waves &operator+=(Waves a) {
        b += a.b;
        n += a.n;
        r += a.r;
        t += a.t;
        return *this;
    }
};

struct Ribbon {
    std::array<Hair, sites> hair{};
    // One sample of torsional and five samples of transverse flight per gap.
    std::array<std::array<Waves, sites>, flight> line{};
    double duty = 0, power = 0, force = 0;
    Waves advance(Waves in, double z, double speed, double load) {
        Waves result;
        double ms = .5 / z, mr = .5 / (1.8 * z / .55);
        duty = power = force = 0;
        for (int s = 0; s < sub; s++) {
            auto &rail = line[s % flight];
            auto &twist = line[(s + flight - 1) % flight];
            std::array<Waves, sites> output;
            for (int j = 0; j < sites; j++) {
                double b = j ? rail[j - 1].b : in.b;
                double n = j + 1 < sites ? rail[j + 1].n : in.n;
                double r = j ? twist[j - 1].r : in.r;
                double t = j + 1 < sites ? twist[j + 1].t : in.t;
                double f = hair[j].contact(speed - (b + n + r + t), load / sites, ms + mr);
                output[j] = {b + ms * f, n + ms * f, r + mr * f, t + mr * f};
                duty += !!hair[j].rosin.slipping;
                force += f;
                power += hair[j].work;
            }
            rail = output;
            result += {output.back().b, output.front().n, output.back().r, output.front().t};
        }
        duty /= sites * sub;
        power /= sub;
        force /= sub;
        return {result.b / sub, result.n / sub, result.r / sub, result.t / sub};
    }
};

// Profile in a separate build so no clocks run in the timed renderer.
struct Profile {
    using Clock = std::chrono::steady_clock;
    Clock::duration body{}, contact{};
};

struct Instrument {
#ifdef V4_PROFILE
    Profile profile;
#endif
    String guide;
    CoupledBody body;
    Ribbon bow;
    double step(double period, double beta, double speed, double load, double damp) {
        auto &g = guide;
        double half = .5 * beta * period, far = (1 - beta) * period;
        constexpr double width = (sites - 1.) * flight / sub, twist = (sites - 1.) / sub;
#ifdef V4_PROFILE
        auto start = Profile::Clock::now();
#endif
        double sound = body.step(g.out.read(half - width * .5), g.z, period, damp);
#ifdef V4_PROFILE
        profile.body += Profile::Clock::now() - start;
#endif
        double b = .998 * g.high.loss(g.back.read(half - width * .5 - 2), 2);
        g.back.send(body.reflected);
        double n = g.finger.read(far - width - 36);
        for (auto &f : g.stiffness)
            n = f.disperse(n, 8);
        n = -damp * g.low.loss(n, 4);
        double r = -.94 * g.tb.loss(g.twistB.read(2 * half / 5.2 - twist - 2), 2);
        double t = -.86 * g.tf.loss(g.twistF.read(far / 5.2 - twist - 6), 6);
#ifdef V4_PROFILE
        start = Profile::Clock::now();
#endif
        auto out = bow.advance({b, n, r, t}, g.z, speed, load);
#ifdef V4_PROFILE
        profile.contact += Profile::Clock::now() - start;
#endif
        g.out.send(out.n);
        g.finger.send(out.b);
        g.twistB.send(out.t);
        g.twistF.send(out.r);
        return sound;
    }
};
} // namespace cello::v4
