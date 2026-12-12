#include "voice.hpp"
#include <cstdio>
#include <algorithm>
#include <array>
#include <chrono>
#include <vector>
#include <cassert>

using namespace beau;
constexpr Model m = {
#include "model.inc"
};
using Clock = std::chrono::steady_clock;
static volatile float sink;

struct Stroke {
    int count;
    Controls control;
};
using Score = std::vector<Stroke>;

Score score(bool mixed) {
    Score score;
    auto add = [&](int frames, int key, float velocity, float player, bool join) {
        float hz = 440 * std::exp2((key - 69) / 12.f);
        float load = hz < 140 ? .871f : hz > 190 ? .74f : .65f;
        score.push_back({frames, {hz, velocity, .106f, .17f, load, frames / fs, player, join}});
    };
    if (mixed) {
        for (int j = 0; j < 60; j++) {
            float player = (j % 11) * .1f;
            add(192000, 43 + j % 18, .76f + .02f * (j % 5), player, false);
            for (int i = 0; i < 8; i++)
                add(24000, 50 + j % 10, .73f + .03f * i, player, i < 7);
            for (int i = 0; i < 4; i++)
                add(12000, 60 - (i * 5 + j) % 18, .86f, player, false);
            add(48000, 50, 0, player, false);
        }
    } else {
        for (int i = 0; i < 120; i++)
            add(24000, 50, .76f + .03f * (i % 6), float(i % 21) / 20, i < 119);
        add(48000, 50, 0, 0, false);
    }
    return score;
}

struct Run {
    Voice voice;
    int i = 0, remaining = 0;
    bool join = false;
    Controls c{};
    void block(float *out, int count, const Model &m, const Score &score) {
        for (int j = 0; j < count; j++) {
            if (!remaining) {
                voice.start(join);
                auto e = score[i++];
                c = e.control;
                join = c.join;
                remaining = e.count;
            }
            out[j] = voice.sample(m, c);
            remaining--;
        }
    }
};

void stability(const Model &m, bool mixed) {
    Score s = score(mixed);
    Run a, b;
    float x[128], y[128], peak = 0, tail = 0, minimum = 1;
    int frames = (mixed ? 600 : 61) * 48000;
    double energy = 0;
    for (int i = 0; i < frames; i += 128) {
        int n = std::min(128, frames - i);
        a.block(x, n, m, s);
        b.block(y, 17, m, s);
        b.block(y + 17, n - 17, m, s);
        for (int j = 0; j < n; j++) {
            assert(x[j] == y[j] && std::isfinite(x[j]));
            peak = std::max(peak, std::abs(x[j]));
            if (i + j >= frames - 2400)
                tail = std::max(tail, std::abs(x[j]));
            energy += x[j] * x[j];
            if ((i + j + 1) % 48000 == 0) {
                int second = (i + j) / 48000;
                if (mixed ? second % 10 != 9 : second < 60)
                    minimum = std::min(minimum, float(std::sqrt(energy / 48000)));
                energy = 0;
            }
        }
    }
    printf(
        "%d seconds identical segmentation, max %.6f min sounding second RMS %.6f rest peak %.8f\n",
        frames / 48000, peak, minimum, tail);
    assert(peak < 1 && tail < .001f && minimum > .01f);
}

void bench(const Model &m) {
    auto s = score(true);
    for (int frames : {32, 64, 128}) {
        std::vector<double> samples, totals;
        float x[128];
        for (int n = -1; n < 15; n++) {
            Run r;
            double total = 0;
            for (int i = 0; i < 480000; i += frames) {
                auto t = Clock::now();
                r.block(x, frames, m, s);
                sink += x[frames - 1];
                double elapsed =
                    std::chrono::duration<double, std::micro>(Clock::now() - t).count();
                total += elapsed;
                if (n >= 0)
                    samples.push_back(elapsed);
            }
            if (n >= 0)
                totals.push_back(total / 1e7);
        }
        std::sort(samples.begin(), samples.end());
        std::sort(totals.begin(), totals.end());
        auto q = [&](double f) { return samples[size_t((samples.size() - 1) * f)]; };
        auto late = std::count_if(samples.begin(), samples.end(),
                                  [&](double t) { return t > frames * 1e6 / fs; });
        printf("%d frames median wall/audio %.6f [%.6f %.6f] ns/frame %.2f block us "
               "med/p95/p99/max %.3f %.3f %.3f %.3f late %ld/%zu\n",
               frames, totals[7], totals.front(), totals.back(), totals[7] * 1e9 / fs, q(.5),
               q(.95), q(.99), q(1), long(late), samples.size());
    }
}

int main() {
    printf("voice %zu model %zu poles %zu bytes\n", sizeof(Voice), sizeof(Model), sizeof(poles));
    stability(m, false);
    stability(m, true);
    bench(m);
    printf("checksum %.7g\n", sink);
}
