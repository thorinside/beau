#include "musician.hpp"
#include "ribbon.hpp"
#include <charconv>
#include <iostream>
#include <string_view>

namespace {
using namespace cello;

struct Event {
    int count;
    double hz, level, beta, speed, force;
    int join;
};

void render(const std::vector<Event> &events, double amount) {
#ifdef V4_PROFILE
    auto start = v4::Profile::Clock::now();
#endif
    v4::Instrument instrument;
    auto &string = instrument.guide;
    int sign = 1;
    std::vector<float> audio;
    size_t samples = 0;
    for (const auto &event : events)
        samples += 4 * event.count;
    audio.reserve(samples);
    bool joined = false;
    double phase = 0, previousLoad = 0, previousBeta = 0, previousPeriod = 0;
    int idx = 0;
    for (auto e : events) {
        double travel = 0;
        int first = -1, breaks = 0, slips = 0, held = 0;
        double phrase = std::sin(2.1 * idx);
        double duration = e.count * 4 * dt;
        v4::Musician player;
        bool active = amount && e.level && duration > .300;
        double minimum = 0, maximum = 0, maxLoad = 0, maxHeat = 0, partial = 0;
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
            double speed = e.level * e.speed * sign * bow *
                           (.83 + .17 * swell + .035 * std::sin(tau * x + idx));
            double load = e.level * e.force * press * (1 + .14 * std::exp(-time / .043) - .13 * x);
            double beta = e.beta * (1 - .055 * swell + .022 * sign * (x - .5));
            if (duration > 2 && e.level) {
                speed *= .69 + .45 * swell;
                load *= .68 * (1 - .10 * (1 - smooth(time / .095))) +
                        .5 * smooth(time / (duration * .56)) - .46 * smooth((x - .65) / .35);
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
            int was = (instrument.bow.duty > .5);
            if (active) {
                double before = speed, base = load;
                player.move(amount * (.5 + .5 * smooth((duration - 1.5) / 1.5)), time, left, travel,
                            speed, load);
                double change = before ? speed / before - 1 : 0;
                minimum = std::min(minimum, change);
                maximum = std::max(maximum, change);
                if (base)
                    maxLoad = std::max(maxLoad, std::abs(load / base - 1));
            }
            double y = instrument.step(period, beta, speed, load, damp);
            auto &bowState = instrument.bow;
            if (active)
                player.observe(i, bowState.duty, beta, sign * bowState.force, load);
            maxHeat = std::max(maxHeat, bowState.hair[v4::sites / 2].film.heat[0]);
            if (bowState.duty > 0 && bowState.duty < 1)
                ++partial;
            travel += std::abs(speed) * dt;
            if ((instrument.bow.duty > .5) && first < 0 && load > .1)
                first = i;
            if (time > .06 && left > .05) {
                ++held;
                slips += !!(instrument.bow.duty > .5);
                breaks += !was && (instrument.bow.duty > .5);
            }
            if (!(std::abs(y) < 30))
                throw std::runtime_error("runaway");
            audio.push_back(y);
        }
        if (e.level) {
            std::cerr << idx << " " << first / 192. << " " << double(slips) / held << " "
                      << double(breaks) * rate / (e.hz * held) << " " << travel;
            std::cerr << " " << minimum << " " << maximum << " " << maxLoad << " " << maxHeat << " "
                      << partial / (4 * e.count);
            std::cerr << "\n";
        }
        sign = -sign;
        joined = e.join;
        ++idx;
    }
#ifdef V4_PROFILE
    using Seconds = std::chrono::duration<double>;
    std::cerr << "profile simulation " << Seconds(v4::Profile::Clock::now() - start).count()
              << " body " << Seconds(instrument.profile.body).count() << " ribbon "
              << Seconds(instrument.profile.contact).count() << "\n";
#endif
    std::cout.exceptions(std::ios::badbit | std::ios::failbit);
    std::cout.write(reinterpret_cast<const char *>(audio.data()), audio.size() * sizeof(float));
}
} // namespace

int main(int argc, char **argv) {
    double amount = 1;
    if (argc != 1) {
        if (argc != 3 || std::string_view(argv[1]) != "--player") {
            std::cerr << "usage: teacher [--player 0..1] < score > audio.f32\n";
            return 2;
        }
        std::string_view arg = argv[2];
        auto end = arg.data() + arg.size();
        auto result = std::from_chars(arg.data(), end, amount);
        if (result.ec != std::errc{} || result.ptr != end || !(amount >= 0 && amount <= 1))
            return 2;
    }
    std::vector<Event> events;
    Event e;
    while (std::cin >> e.count) {
        if (!(std::cin >> e.hz >> e.level >> e.beta >> e.speed >> e.force >> e.join) ||
            e.count < 9600 || e.count > 480000 || e.hz < 90 || e.hz > 300 || e.beta < .07 ||
            e.beta > .15 || e.speed < 0 || e.speed > .3 || e.force < 0 || e.force > 2 ||
            e.level < 0 || e.level > 1 || (e.join != 0 && e.join != 1) ||
            (!events.empty() && events.back().join && (events.back().hz != e.hz || !e.level)))
            throw std::runtime_error("invalid cello stroke");
        events.push_back(e);
    }
    if (events.empty() || !std::cin.eof() || events.back().join)
        throw std::runtime_error("incomplete score");
    render(events, amount);
}
