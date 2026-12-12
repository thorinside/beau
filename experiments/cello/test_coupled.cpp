#include "coupled.hpp"
#include <cassert>
#include <iostream>

using namespace cello;

int main() {
    // Reconstruct endpoint velocities directly from modal state and force,
    // independent of the factored scatter solve. Exercise all eight ports.
    BridgeBank bridge;
    assert(bridge.modes.size() == 416);
    for (int n = 0; n < 1024; ++n) {
        Ports incident{}, force{}, velocity = bridge.past;
        for (int j = 0; j < 8; ++j)
            incident[j] = std::sin(.037 * (j+1) * n);
        double radiation = bridge.scatter(incident);
        assert(std::isfinite(radiation));
        for (int j = 0; j < 8; ++j)
            force[j] = impedance[j] * (incident[j] - bridge.outgoing[j]);
        for (const auto &m : bridge.modes) {
            assert(m.pole.g > 0);
            double change = dot(m.shape, force) * m.pole.g;
            for (int j = 0; j < 8; ++j)
                velocity[j] += m.shape[j] * change;
        }
        for (int j = 0; j < 8; ++j)
            assert(std::abs(velocity[j] - incident[j] - bridge.outgoing[j]) < 1e-12);
    }

    for (int bow : {2, 4}) {
        CoupledBody body;
        double energy = 0, tail = 0, sympathetic = 0;
        for (int i = 0; i < rate; ++i) {
            double y = body.step(i == 0, impedance[bow], rate / openHz[bow], .992);
            assert(std::isfinite(y));
            energy += body.reflected * body.reflected;
            if (i > rate * .95)
                tail = std::max(tail, std::abs(y));
            // A fixed nut inverts the wave. Verify an actual C-string
            // return after one trip, including the orthogonal polarization.
            if (i == 0)
                assert(body.bank.outgoing[0] != 0 && body.bank.outgoing[1] != 0);
            if (i > 2900)
                sympathetic += std::abs(body.returns[0].loss.state) +
                               std::abs(body.returns[1].loss.state);
        }
        std::cout << "v3 " << impedance[bow] << " reflected energy " << energy
                  << " tail " << tail << " C return L1 " << sympathetic << "\n";
        assert(energy > .9 && energy < 1 && tail < 1e-7 && sympathetic > 1e-4);
    }
}
