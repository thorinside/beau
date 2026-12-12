#pragma once

#include "contact.hpp"
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace beau {
// Generalize the audio exporter's balanced intervals and tagged child refs.
// Pressure chooses a band. Within a band, excess thresholds move with p.
struct Decision {
    using Ref = uint16_t;
    static constexpr Ref leaf = 0x8000, fallback = 0xffff;
    static constexpr float guard = 0.0001f;
    struct Pressure { float cut; Ref low, high; };
    struct Excess { Line cut; Ref low, high; };
    Tree model;
    std::vector<Pressure> pressure;
    std::vector<Excess> excess;
    Ref root;
    static_assert(sizeof(Pressure)==8 && sizeof(Excess)==12);

    // ID zero is the fixed tangent. All other IDs index the original lines.
    float plane(Ref id, float d, float p) const {
        if (id==0) return p - (drop/(1-drop))*d;
        const auto& b = model.branches[(id-1)/3];
        return b.slope*d + b.lines[(id-1)%3](p);
    }

    struct Work { int bands=0, splits=0; bool full=false; };
    template<bool trace>
    float evaluate(float d, float p, Work& work) const {
        Ref r = root;
        while (!(r & leaf)) {
            const auto& n = pressure[r];
            if constexpr (trace) ++work.bands;
            r = p > n.cut ? n.high : n.low;
        }
        if (r != fallback) {
            r ^= leaf;
            while (!(r & leaf)) {
                const auto& n = excess[r];
                if constexpr (trace) ++work.splits;
                const float cut = n.cut(p);
                if (std::abs(d-cut) <= guard) {
                    r = fallback;
                    break;
                }
                r = d > cut ? n.high : n.low;
            }
            if (r != fallback) return plane(r ^ leaf,d,p);
        }
        if constexpr (trace) work.full = true;
        return model(d,p);
    }
    float operator()(float d, float p) const {
        Work unused;
        return evaluate<false>(d,p,unused);
    }
};

namespace convert {
using Ref = Decision::Ref;
struct Plane {
    Ref id;
    double m, a, b;
    double at(double d, double p) const { return m*d + (a*p+b); }
};
using Planes = std::vector<Plane>;

inline double crossing(Plane left, Plane right, double p) {
    return (left.at(0,p)-right.at(0,p))/(right.m-left.m);
}

// For each branch select its minimum pressure line. Sort by increasing
// excess slope, then maintain the upper envelope in order of activation.
inline Planes envelope(const Planes& all, double p) {
    Planes active{all.front()}, hull;
    for (size_t i=1; i<all.size(); i+=3) {
        auto first = all.begin()+i;
        active.push_back(*std::min_element(first,first+3,[p](Plane x, Plane y) {
            return x.at(0,p)<y.at(0,p);
        }));
    }
    std::sort(active.begin(),active.end(),[](Plane x, Plane y) { return x.m<y.m; });
    for (auto x : active) {
        while (hull.size()>1 &&
               crossing(hull[hull.size()-2],hull.back(),p)>=crossing(hull.back(),x,p))
            hull.pop_back();
        hull.push_back(x);
    }
    return hull;
}

// Each selected pressure line must remain minimal throughout the band.
// For each excluded branch find ONE line below the hull at every vertex
// at both ends. Its minimum is then bounded even between vertices.
// The extreme slopes always remain on the hull, covering both outer rays.
inline bool certified(const Planes& all, const Planes& hull, double lo, double hi) {
    constexpr double margin = 4e-6;
    for (size_t i=1; i<all.size(); i+=3) {
        auto selected = std::find_if(hull.begin(),hull.end(),[i](Plane x) {
            return x.id>=i && x.id<i+3;
        });
        if (selected!=hull.end()) {
            for (size_t j=i; j<i+3; ++j)
                for (double p : {lo,hi})
                    if (all[j].id!=selected->id &&
                        all[j].at(0,p)-selected->at(0,p)<margin) return false;
        } else {
            bool bounded = false;
            for (size_t j=i; j<i+3; ++j) {
                bool below = true;
                for (size_t k=1; k<hull.size(); ++k)
                    for (double p : {lo,hi}) {
                        double d = crossing(hull[k-1],hull[k],p);
                        if (hull[k].at(d,p)-all[j].at(d,p)<margin) below = false;
                    }
                bounded |= below;
            }
            if (!bounded) return false;
        }
    }
    for (size_t k=2; k<hull.size(); ++k)
        for (double p : {lo,hi})
            if (crossing(hull[k-2],hull[k-1],p)>=crossing(hull[k-1],hull[k],p))
                return false;
    return true;
}

struct Band { float upper; Planes hull; };
using Bands = std::vector<Band>;

inline void partition(const Planes& all, Bands& bands, float lo, float hi, int depth) {
    float mid = (lo+hi)*0.5f;
    auto hull = envelope(all,mid);
    if (!certified(all,hull,lo,hi)) {
        if (depth>0) {
            partition(all,bands,lo,mid,depth-1);
            partition(all,bands,mid,hi,depth-1);
            return;
        }
        hull.clear(); // ambiguous pressure interval
    }
    if (!bands.empty()) {
        const auto& prev = bands.back().hull;
        if (std::equal(prev.begin(),prev.end(),hull.begin(),hull.end(),
                       [](Plane x, Plane y) { return x.id==y.id; })) {
            bands.back().upper = hi;
            return;
        }
    }
    bands.push_back({hi,std::move(hull)});
}

// Half-open index ranges, lower half gets floor(n/2) intervals.
template<class Nodes, class Terminal, class Cut>
Ref balance(Nodes& nodes, size_t l, size_t r, Terminal terminal, Cut cut) {
    if (r-l==1) return terminal(l);
    if (nodes.size()>=Decision::leaf-1) throw std::overflow_error("decision node limit");
    const Ref index = Ref(nodes.size());
    nodes.emplace_back();
    const size_t mid = (l+r)/2;
    const Ref low = balance(nodes,l,mid,terminal,cut);
    const Ref high = balance(nodes,mid,r,terminal,cut);
    nodes[index] = {cut(mid),low,high};
    return index;
}

inline Decision compile(const Tree& tree) {
    Planes all{{0,-(drop/(1-drop)),1,0}};
    for (const auto& b : tree.branches) {
        // Guard margins below are specific to this normalized model.
        if (!(std::abs(b.slope)<=1)) throw std::domain_error("excess slope");
        for (auto x : all)
            if (std::abs(b.slope-x.m)<0.039) throw std::domain_error("slope separation");
        for (auto l : b.lines) {
            if (!(std::abs(l.slope)<=1 && std::abs(l.bias)<=1))
                throw std::domain_error("pressure line");
            all.push_back({Ref(all.size()),b.slope,l.slope,l.bias});
        }
    }
    Bands bands;
    partition(all,bands,0,1,18);
    Decision out{tree,{},{},0};
    auto band = [&](size_t i) -> Ref {
        const auto& h = bands[i].hull;
        if (h.empty()) return Decision::fallback;
        auto terminal = [&](size_t k) { return Ref(Decision::leaf | h[k].id); };
        auto cut = [&](size_t k) {
            Plane x=h[k-1], y=h[k];
            double dm=y.m-x.m;
            Line threshold{float((x.a-y.a)/dm),float((x.b-y.b)/dm)};
            if (std::abs(threshold.slope)+std::abs(threshold.bias)>32)
                throw std::domain_error("threshold range");
            return threshold;
        };
        return Decision::leaf | balance(out.excess,0,h.size(),terminal,cut);
    };
    out.root = balance(out.pressure,0,bands.size(),band,
                       [&](size_t k) { return bands[k-1].upper; });
    out.pressure.shrink_to_fit();
    out.excess.shrink_to_fit();
    return out;
}
} // namespace convert
} // namespace beau
