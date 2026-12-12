#include "coupled.hpp"
#include "player.hpp"
#include <iostream>
#include <string_view>

namespace {
using namespace cello;

struct Event {
    int count;
    double hz, level, beta, speed, force;
    int join;
};

template <class Bridge>
void render(const std::vector<Event> &events, bool feedback) {
    String string;
    Bridge body;
    int sign = 1;
    std::vector<float> audio;
    bool joined = false;
    double phase = 0, previousLoad = 0, previousBeta = 0, previousPeriod = 0;
    int idx = 0;
    for (auto e : events) {
        double travel = 0;
        int first = -1, breaks = 0, slips = 0, held = 0;
        double phrase = std::sin(2.1 * idx);
        double duration = e.count * 4 * dt;
        Player player;
        bool active = feedback && e.level && duration > .300;
        double minimum = 0, maximum = 0, squared = 0, peakChange = 0;
        double accel = (.014 + .002 * phrase) * 170 / e.hz;
        if (!joined && e.level)
            string.z = e.hz < 140 ? .74 : .55;
        for (int i = 0; i < e.count * 4; ++i) {
            double time = i * dt, left = duration - time, x = time / duration;
            double swell = std::sin(tau * .5 * x);
            double bow = smooth(time / accel) * smooth(left / (e.join ? .026 : .034));
            double press = (joined ? .52 + .48 * smooth(time / .023) : smooth(time / .006)) *
                           (e.join ? 1 - .48 * smooth(1 - left / .028) : smooth(left / .023));
            double vibrato = smooth((time - .105) / .23) * smooth(left / .08);
            phase += dt * tau * (5.05 + .37 * std::sin(3 * time + idx));
            double cents = (e.hz < 100 ? 0 : vibrato * (13 + 3 * phrase) * std::sin(phase)) -
                           (joined ? 0 : 6 * (1 - smooth(time / .077)));
            double period = rate / e.hz * std::exp2(-cents / 1200);
            double speed =
                e.level * e.speed * sign * bow * (.83 + .17 * swell + .035 * std::sin(tau * x + idx));
            double load = e.level * e.force * press * (1 + .14 * std::exp(-time / .043) - .13 * x);
            double beta = e.beta * (1 - .055 * swell + .022 * sign * (x - .5));
            if (duration > 2 && e.level) {
                speed *= .69 + .45 * swell;
                load *= .68 + .5 * smooth(time / (duration * .56)) - .46 * smooth((x - .65) / .35);
                beta *= 1.13 - .25 * smooth(x / .65) + .19 * smooth((x - .65) / .35);
            }
            if (joined && time < .045) {
                double w = smooth(time / .045);
                beta = previousBeta * (1 - w) + beta * w;
                load = previousLoad * (1 - w) + load * w;
            }
            if (!joined && previousPeriod && time < .005)
                period = previousPeriod + (period - previousPeriod) * smooth(time / .005);
            if (i == e.count * 4 - 1) {
                previousPeriod = period;
                previousLoad = load;
                previousBeta = beta;
            }
            double damp = .992 - (e.join ? 0 : .45 * smooth((.018 - left) / .014));
            if (!e.level)
                damp = .80;
            int was = string.rosin.slipping;
            double adjusted = load;
            if (active) {
                double change = player.correction(left);
                adjusted *= 1 + change;
                minimum = std::min(minimum, change);
                maximum = std::max(maximum, change);
                squared += change * change;
                peakChange = std::max(peakChange, std::abs(adjusted - load));
            }
            double y = string.step(body, period, beta, speed, adjusted, damp);
            if (active)
                player.observe(i, beta, string.rosin.slipping);
            travel += std::abs(speed) * dt;
            if (string.rosin.slipping && first < 0 && adjusted > .1)
                first = i;
            if (time > .06 && left > .05) {
                ++held;
                slips += !!string.rosin.slipping;
                breaks += !was && string.rosin.slipping;
            }
            if (!(std::abs(y) < 30))
                throw std::runtime_error("runaway");
            audio.push_back(y);
        }
        if (e.level) {
            std::cerr << idx << " " << first / 192. << " " << double(slips) / held << " "
                      << double(breaks) * rate / (e.hz * held) << " " << travel;
            if (feedback)
                std::cerr << " " << minimum << " " << maximum << " "
                          << std::sqrt(squared / (4 * e.count)) << " " << peakChange;
            std::cerr << "\n";
        }
        sign = -sign;
        joined = e.join;
        ++idx;
    }
    std::cout.exceptions(std::ios::badbit | std::ios::failbit);
    std::cout.write(reinterpret_cast<const char *>(audio.data()), audio.size() * sizeof(float));
}
} // namespace

int main(int argc, char **argv) {
    std::string_view option = argc > 1 ? argv[1] : "";
    if (argc > 2 || (argc == 2 && option != "--feedback" && option != "--v3")) {
        std::cerr << "usage: cello [--feedback|--v3] < score > audio.f32\n";
        return 2;
    }
    std::vector<Event> events;
    Event e;
    while (std::cin >> e.count) {
        if (!(std::cin >> e.hz >> e.level >> e.beta >> e.speed >> e.force >> e.join) ||
            e.count < 9600 || e.count > 480000 || e.hz < 90 || e.hz > 300 || e.beta < .07 ||
            e.beta > .15 || e.speed < 0 || e.speed > .3 || e.force < 0 || e.force > 2 || e.level < 0 ||
            e.level > 1 || (e.join != 0 && e.join != 1) ||
            (!events.empty() && events.back().join && (events.back().hz != e.hz || !e.level)))
            throw std::runtime_error("invalid cello stroke");
        events.push_back(e);
    }
    if (events.empty() || !std::cin.eof() || events.back().join)
        throw std::runtime_error("incomplete score");
    if (option == "--v3")
        render<CoupledBody>(events, false);
    else
        render<Body>(events, option == "--feedback");
}
