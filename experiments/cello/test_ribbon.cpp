#include "musician.hpp"
#include "ribbon.hpp"
#include <cassert>
#include <iostream>
using namespace cello;
using namespace cello::v4;

int main() {
    // Thermal step conserves heat except for the prescribed cold boundary.
    Film f;
    f.advance(.3);
    auto energy = [&]() {
        double e = 0;
        for (int j = 0; j < f.layers; j++) {
            assert(f.heat[j] >= 0);
            e += (j + 1) * f.heat[j];
        }
        return e;
    };
    assert(std::abs(energy() - .3 * h * 32000) < 1e-14);
    double initial = energy();
    for (int i = 0; i < 100000; i++) {
        double before = energy();
        f.advance(0);
        assert(energy() <= before + 1e-14);
    }
    assert(energy() < initial * .05);

    // Check work against compliance, including reversal and detachment.
    Hair hair;
    bool stuck = false, sliding = false;
    for (int i = 0; i < 20000; i++) {
        double delta = std::sin(i * .001);
        double old = hair.stretch;
        double load = i < 15000 ? .03 : 0;
        double force = hair.contact(delta, load, 1.1);
        double slip = delta - 1.1 * force - (hair.stretch - old) / h;
        assert(force * slip >= -1e-11 && hair.work >= -1e-11);
        assert(std::abs(hair.work - force * slip) < 1e-10);
        if (!load)
            assert(force == 0);
        else if (hair.rosin.slipping)
            sliding = true;
        else {
            stuck = true;
            assert(std::abs(slip) < 1e-10);
        }
    }
    assert(stuck && sliding);

    // Both propagation directions traverse the unloaded patch, with distinct
    // torsional and transverse travel. A DC block exits without gain.
    Ribbon ribbon;
    for (int i = 0; i <= 11; i++) {
        auto w = ribbon.advance(i ? Waves{} : Waves{1, -2, 3, -4}, .55, 0, 0);
        assert(w.b == (i == 10 ? 1 : 0) && w.n == (i == 10 ? -2 : 0));
        assert(w.r == (i == 2 ? 3 : 0) && w.t == (i == 2 ? -4 : 0));
    }

    Musician a, b;
    for (int i = 0; i < rate; i++) {
        double time = i * dt, speed = 1, load = 1, other = 1, weight = 1;
        a.move(1, time, 1 - time, .1 * time, speed, load);
        b.move(1, time, 1 - time, .1 * time, other, weight);
        if (time <= .150 || time >= .950)
            assert(speed == 1 && load == 1);
        if (time > .35 && time < .7)
            assert(speed < other && load > weight);
        assert(std::abs(speed - 1) <= .26001 && std::abs(load - 1) <= .08501);
        a.observe(i, 0, .1, .4, .5);
        b.observe(i, .5, .1, 0, .5);
    }
    std::cout << "v4 heat, contact work, propagation and Player passed\n";
}
