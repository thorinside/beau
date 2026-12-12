#pragma once

#include "contact.hpp"

namespace beau {
// Closed rectangles for certification. Assign shared edges to the low side.
// The default switch arm evaluates the complete ALN outside this domain.
inline constexpr float pressures[] = {0, .25f, .5f, .75f, 1};
inline constexpr float distances[] = {0, .0625f, .25f, .75f, maxSpeed};

inline int interval(float x, const float (&edges)[5]) {
    return x > edges[2] ? 2 + (x > edges[3]) : int(x > edges[1]);
}

inline int block(float d, float p) {
    if (!(p>=0 && p<=1 && d>=0 && d<=maxSpeed)) return 16;
    return 4*interval(p,pressures) + interval(d,distances);
}
} // namespace beau
