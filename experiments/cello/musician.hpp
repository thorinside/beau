#pragma once
#include "model.hpp"

namespace cello::v4 {

// One directed recovery of bow speed as the player transfers weight.
// The hand feels completed windows of traction and slip after a reaction delay.
struct Musician {
    static constexpr int window = rate / 20;
    double slips = 0, expected = 0, drag = 0, normal = 0;
    double nextResistance = 0, nextExcess = 0, resistance = 0, excess = 0;
    double intent = 0, velocity = 0, pressure = 0;

    void observe(int i, double duty, double beta, double force, double load) {
        if (i < window)
            return;
        slips += duty;
        expected += beta;
        drag += force;
        normal += load;
        if ((i + 1) % window == 0) {
            resistance = nextResistance;
            excess = nextExcess;
            nextResistance = std::clamp(drag / (normal + 1e-9), -1., 1.);
            nextExcess = std::clamp((slips - expected) / window - .04, -.2, .2);
            slips = expected = drag = normal = 0;
        }
    }

    void move(double amount, double time, double left, double travel, double &speed, double &load) {
        // Ease, then lean into the string. The hand crosses these distances
        // only once. Short strokes use just the delayed correction.
        double reach = smooth((time + left - .60) / 1.6);
        double shift = -.22 * smooth((travel - .065) / .075) +
                       .39 * smooth((travel - .155) / .078) - .26 * smooth((travel - .285) / .132);
        double goal =
            std::clamp(reach * shift - .38 * (resistance - .32) + .72 * excess, -.26, .26);
        intent += (goal - intent) * (dt / .060);
        velocity += (intent - velocity) * (dt / .083);
        pressure +=
            (std::clamp(.32 * velocity - .55 * excess, -.085, .085) - pressure) * (dt / .115);
        double mix = amount * smooth((time - .150) / .085) * smooth((left - .050) / .130);
        speed *= 1 + mix * velocity;
        load *= 1 + mix * pressure;
    }
};

} // namespace cello::v4
