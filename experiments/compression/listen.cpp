#include "train.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace beau;
constexpr double tau = 6.283185307179586;
constexpr int bridge = 34;

struct Note {
    int frames;
    double hz, level;
};

double smooth(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3 - 2 * t);
}

struct Control {
    float speed, pressure, period, damping;
};

Control gesture(Note n, int i, int sign) {
    if (n.level == 0) return {0, 0, float(rate / n.hz), .94f};
    double t = double(i) / rate, left = double(n.frames - i) / rate;
    double swell = std::sin(tau * .5 * i / n.frames);
    double bow = smooth(t / .004) * smooth((left - .018) / .042);
    double vibrato = smooth((t - .16) / .2) * std::sin(tau * 5.4 * t);
    double period = rate / n.hz * (1 - .005 * vibrato);
    double level = n.level * (.83 + .17 * swell);
    // Scale speed by fractional bow position to keep slip in the trained domain.
    double speed = sign * bow * level * .94 * bridge / period;
    double pressure = .9 * bow * (.33 + .27 * level);
    return {float(speed), float(pressure), float(period),
            float(.992 - .55 * smooth((.036 - left) / .018))};
}

// Round-trip velocity waves, with one centered loss filter per reflection.
struct Arm {
    static constexpr int size = 512;
    float wave[size]{};
    int pos = 0;
    float at(int age) const { return wave[(pos + size - age) % size]; }
    float filtered(int age) const { return .75f * at(age) + .125f * (at(age + 1) + at(age - 1)); }
    float incoming(float delay, float gain) const {
        int k = int(delay);
        float a = filtered(k);
        return -gain * (a + (delay - k) * (filtered(k + 1) - a));
    }
    void send(float x) {
        wave[pos] = x;
        pos = (pos + 1) % size;
    }
};

struct String {
    Arm shortArm, longArm;
    float maxDelta = 0;
    template <class Model> float step(const Model &model, Control c) {
        float b = shortArm.incoming(bridge, c.damping);
        float n = longArm.incoming(c.period - bridge, c.damping);
        float delta = c.speed - (b + n);
        if (!(std::abs(delta) <= maxSpeed)) throw std::runtime_error("contact out of range");
        maxDelta = std::max(maxDelta, std::abs(delta));
        float kick = contact(model, delta, c.pressure);
        // Normalized 2Z = 1. Read incident minus reflected velocity at the bridge.
        float force = .5f * (shortArm.at(bridge / 2) + c.damping * shortArm.filtered(bridge / 2));
        shortArm.send(n + kick);
        longArm.send(b + kick);
        return force;
    }
};

// First difference of the exact damped step response from BEAU body.
struct Mode {
    double a, b, gain;
    double prev = 0, older = 0;
    Mode(double hz, double loss, double residue) {
        double w = tau * hz / rate, alpha = w * loss / 2;
        double wd = std::sqrt(w * w - alpha * alpha), r = std::exp(-alpha);
        a = 2 * r * std::cos(wd);
        b = -r * r;
        gain = residue * r * std::sin(wd) / (rate * wd);
    }
    double step(double change) {
        double y = a * prev + b * older + gain * change;
        older = prev;
        prev = y;
        return y;
    }
};

struct Body {
    std::vector<Mode> modes;
    double dc = 0, last = 0, low = 0;
    double step(double force) {
        double response = 0;
        for (auto &m : modes)
            response += m.step(force - last);
        last = force;
        // Retain the direct bridge harmonics above the body's 1.6 kHz taper.
        double mix = force + 9 * response;
        dc += .006 * (mix - dc);
        low += .41 * (mix - dc - low);
        return low;
    }
};

template <class Model>
float render(const Model &model, const std::vector<Note> &score, Body body, std::vector<float> &out) {
    String string;
    int sign = 1;
    size_t frame = 0;
    for (auto note : score) {
        for (int i = 0; i < note.frames; ++i) {
            auto c = gesture(note, i, sign);
            out[frame++] = body.step(string.step(model, c));
        }
        sign = -sign;
    }
    return string.maxDelta;
}
} // namespace

int main() {
    Body body;
    std::ifstream file("nominal.csv");
    double hz, loss, residue;
    char comma;
    while (file >> hz >> comma >> loss >> comma >> residue)
        body.modes.emplace_back(hz, loss, residue);
    if (body.modes.size() != 126) throw std::runtime_error("missing body modes");
    std::vector<Note> score;
    Note n;
    size_t frames = 0;
    while (std::cin >> n.frames >> n.hz >> n.level) {
        if (n.frames <= 0 || !(n.hz >= 100 && n.hz <= 400) || !(n.level >= 0 && n.level <= 1))
            throw std::runtime_error("invalid note or delay");
        score.push_back(n);
        frames += n.frames;
    }
    if (score.empty() || !std::cin.eof()) throw std::runtime_error("invalid score");

    Tree tree;
    Small table;
    train(tree);
    train(table);
    const char *names[] = {"solve", "aln", "lookup"};
    constexpr int rounds = 6;
    double times[3][rounds]{};
    float peaks[3]{};
    std::vector<float> out(frames), first[3];
    for (int trial = -1; trial < rounds; ++trial) {
        for (int i = 0; i < 3; ++i) {
            int k = (trial + 3 + i) % 3;
            auto start = std::chrono::steady_clock::now();
            if (k == 0) peaks[k] = render(Solve{}, score, body, out);
            if (k == 1) peaks[k] = render(tree, score, body, out);
            if (k == 2) peaks[k] = render(Corrected<Small>{table}, score, body, out);
            double seconds =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (trial < 0)
                first[k] = out;
            else {
                if (out != first[k]) throw std::runtime_error("render changed between trials");
                times[k][trial] = seconds;
            }
        }
    }
    for (int k = 0; k < 3; ++k) {
        auto &t = times[k];
        std::sort(t, t + rounds);
        double median = (t[2] + t[3]) / 2;
        std::cout << names[k] << "  max |delta| " << peaks[k] << "  median " << median << " s [" << t[0]
                  << ", " << t[rounds - 1] << "]  RTF " << median * rate / frames << "\n";
        std::ofstream raw(std::string(".build/") + names[k], std::ios::binary);
        raw.exceptions(std::ios::failbit | std::ios::badbit);
        raw.write(reinterpret_cast<char *>(first[k].data()), frames * sizeof(float));
        raw.close();
    }
}
