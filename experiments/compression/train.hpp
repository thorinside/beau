#pragma once

#include "contact.hpp"
#include <vector>

namespace beau {
template<int D, int P>
void train(Table<D,P>& t) {
    for (int j=0; j<P; ++j)
        for (int i=0; i<D; ++i)
            t.data[j][i] = float(teacher(double(i)*maxSpeed/((1+maxSpeed)*(D-1)-maxSpeed*i),double(j)/(P-1)));
}

constexpr int nx = 256, ny = 128;
using Grid = std::array<std::array<float,nx+1>,ny+1>;
inline float excess(int i) { return maxSpeed*i/nx; }
inline float load(int j) { return float(j)/ny; }

// For a given slope m, fit the intercept b(p) from below by taking
// min_d (teacher(d,p)-m*d). Approximate the concave intercept by
// three chords, repeatedly splitting at the largest vertical gap.
inline Branch fit(const Grid& labels, float m) {
    std::array<float,ny+1> b;
    for (int j=0; j<=ny; ++j) {
        b[j] = 1;
        for (int i=0; i<=nx; ++i)
            b[j] = std::min(b[j], labels[j][i]-m*excess(i));
    }
    auto chord = [&](int l, int r) {
        float slope = (b[r]-b[l])/(load(r)-load(l));
        return Line{slope,b[l]-slope*load(l)};
    };
    std::vector<int> knots{0,ny};
    while (knots.size()<4) {
        float gap = -1;
        int split = 0;
        for (size_t k=1; k<knots.size(); ++k) {
            int l = knots[k-1], r = knots[k];
            auto line = chord(l,r);
            for (int j=l+1; j<r; ++j) {
                float error = b[j]-line(load(j));
                if (error>gap) { gap=error; split=j; }
            }
        }
        knots.insert(std::lower_bound(knots.begin(),knots.end(),split),split);
    }
    return {m,{chord(0,knots[1]),chord(knots[1],knots[2]),chord(knots[2],ny)}};
}

// Greedily grow a max tree from a dictionary of slopes. Score every
// proposed branch against all previously selected branches on the grid.
inline void train(Tree& t) {
    Grid labels, best;
    for (int j=0; j<=ny; ++j)
        for (int i=0; i<=nx; ++i) {
            labels[j][i] = float(teacher(excess(i),load(j)));
            best[j][i] = std::max((1-drop)*load(j), load(j)-drop/(1-drop)*excess(i));
        }
    std::vector<Branch> pool;
    for (int k=0; k<=80; ++k) {
        const float u = k/80.f;
        pool.push_back(fit(labels,-2.5f*u*u*u));
    }
    for (auto& branch : t.branches) {
        double least = 1e9;
        size_t winner = 0;
        for (size_t k=0; k<pool.size(); ++k) {
            double loss = 0;
            for (int j=0; j<=ny; ++j)
                for (int i=0; i<=nx; ++i) {
                    float f = std::max(best[j][i],pool[k](excess(i),load(j)));
                    double e = f-labels[j][i];
                    loss += e*e*e*e;
                }
            if (loss<least) { least=loss; winner=k; }
        }
        branch = pool[winner];
        pool.erase(pool.begin()+winner);
        for (int j=0; j<=ny; ++j)
            for (int i=0; i<=nx; ++i)
                best[j][i] = std::max(best[j][i],branch(excess(i),load(j)));
    }

    // Chords and supporting planes systematically underestimate force.
    // Alternate active-branch assignment and bias correction on this grid.
    for (int pass=0; pass<6; ++pass) {
        std::array<double,Tree::width> residual{};
        std::array<int,Tree::width> count{};
        for (int j=0; j<=ny; ++j)
            for (int i=0; i<=nx; ++i) {
                const float f = t(excess(i),load(j));
                if (f >= load(j) || f <= (1-drop)*load(j)) continue;
                for (size_t k=0; k<t.branches.size(); ++k) {
                    if (t.branches[k](excess(i),load(j))==f) {
                        residual[k] += labels[j][i]-f;
                        ++count[k];
                        break;
                    }
                }
            }
        for (size_t k=0; k<t.branches.size(); ++k)
            if (count[k])
                for (auto& line : t.branches[k].lines)
                    line.bias += float(residual[k]/count[k]);
    }
}
} // namespace beau
