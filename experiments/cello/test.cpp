#include "player.hpp"
#include <cassert>
#include <iostream>

using namespace cello;

// The same schedule with too little or too much slip must drive opposite trims.
void checkPlayer(bool slipping) {
    Player player;
    double previous = 0;
    for (int i = 0; i < rate; ++i) {
        double change = player.correction((rate - i) * dt);
        assert(std::abs(change) <= Player::limit);
        assert(std::abs(change - previous) < 1.0 * dt);
        if (i < 3 * Player::block || i >= rate - Player::block)
            assert(change == 0);
        else
            assert(slipping ? change < 0 : change > 0);
        if (i == 16 * Player::block)
            assert(std::abs(change) > .029);
        previous = change;
        player.observe(i, .11, slipping);
    }
}

int main() {
    checkPlayer(true);
    checkPlayer(false);
    int checks = 0;
    for (double z : {.55, .74}) {
        double m = .5 / z + .5 / (1.8 * z / .55);
        for (int p = 0; p <= 130; p++) {
            double load = p * .01;
            Rosin bow;
            for (int j = 0; j < 16000; j++) {
                double d = 4 * std::sin(tau * j / 16000);
                double f = bow.solve(d, load, m), x = d - m * f;
                assert(std::abs(f) <= load * 1.2 + 1e-10 && x * f >= -1e-10);
                if (bow.slipping) {
                    assert(std::abs(std::abs(f) - load * (.32 + .88 * std::exp(-std::abs(x) / .08))) <
                           1e-9);
                } else
                    assert(load == 0 || std::abs(x) < 1e-10);
                ++checks;
            }
        }
        // The same relative velocity gives two different forces on entry
        // and exit. Test branch memory separately from the residual.
        Rosin bow;
        double load = .65;
        assert(bow.solve(.9 * load * m, load, m) > .8 * load);
        bow.solve(1.4 * load * m, load, m);
        assert(bow.solve(.9 * load * m, load, m) < .5 * load);
        // Unit incident impulse. Include the whole reflected tail.
        Body body;
        double energy = 0, tail = 0;
        for (int i = 0; i < rate; i++) {
            double y = body.step(!i, z);
            energy += body.reflected * body.reflected;
            if (i > rate * .95)
                tail = std::max(tail, std::abs(y));
        }
        std::cout << z << " reflected energy " << energy << " tail " << tail << "\n";
        assert(energy < 1 && tail < 1e-7);
    }
    std::cout << checks << " checks\n";
}
