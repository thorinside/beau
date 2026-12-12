// Compile one entry point per object so code, literal pools and read-only
// arrays can be counted together without sharing constants between methods.
#include "generated.hpp"
using namespace beau;

#ifdef REPLAY
extern "C" float predict(float d, float p);
#elif defined(GUARDED)
#include "decision.hpp"
// The caller owns the converted tree and vector backing storage.
extern "C" float predict(const Decision& dt, float d, float p) {
    return dt(d,p);
}
extern "C" const unsigned resident = sizeof(Decision) + sizeof(generated::Static::pressure)
                                   + sizeof(generated::Static::excess);
#else
extern "C" [[gnu::noinline]] float predict(float d, float p) {
#if defined(ORIGINAL)
    return generated::model(d,p);
#elif defined(STATIC)
    return generated::Static{}(d,p);
#elif defined(HYBRID)
    return generated::Hybrid{}(d,p);
#else
#error Select a model
#endif
}

#endif

#ifdef REPLAY
// Host supplies a fresh zeroed delay for every feedback run.
struct Row { float x, p, y; };
extern "C" void run(Row* rows, unsigned count, float* ring) {
    float prev = 0;
    for (unsigned i=0; i<count; ++i) {
        auto& r = rows[i];
        if (ring) {
            const float free = ring[i%109];
            r.y = free + contact(predict,r.x-free,r.p);
            ring[i%109] = -0.985f*0.5f*(prev+r.y);
            prev = r.y;
        } else {
            r.y = predict(r.x,r.p);
        }
    }
}
#endif
