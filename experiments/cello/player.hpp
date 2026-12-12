#pragma once

#include "model.hpp"

namespace cello {

// One stroke of delayed feedback. The string and body keep their own history.
struct Player {
    static constexpr int block = rate / 20; // 50 ms
    static constexpr double limit = .03;
    int slips = 0;
    double betaSum = 0, pending = 0, target = 0, trim = 0;

    void observe(int i, double beta, bool slipping) {
        if (i < block)
            return; // ignore the catch
        slips += slipping;
        betaSum += beta;
        if ((i + 1) % block == 0) {
            // Give each completed observation another block of reaction time.
            target = pending;
            double excess = (slips - betaSum) / block - .01;
            pending = std::clamp(-.7 * excess, -limit, limit);
            slips = 0;
            betaSum = 0;
        }
    }

    double correction(double left) {
        trim += (target - trim) * (dt / .120);
        return trim * smooth((left - .050) / .100);
    }
};

} // namespace cello
