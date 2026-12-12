#pragma once
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace student {
inline FILE *trace, *samples;
inline double incident;
inline bool enabled;
inline unsigned long long calls, slides, fallback, accepted;
struct Plane { double slope, bias; };
inline Plane lines[64];
inline int size;
inline void open() {
    if (auto p = getenv("NETWORK")) {
        std::ifstream net(p);
        while (size<64 && net >> lines[size].slope >> lines[size].bias) ++size;
        if (!size) throw std::runtime_error("empty network");
        enabled=true;
    }
    if (auto p = getenv("TRACE")) trace = fopen(p,"wb");
    if (auto p = getenv("ROOTS")) samples = fopen(p,"wb");
}
inline void close() {
    if (trace) fclose(trace);
    if (samples) fclose(samples);
    fprintf(stderr,"counts %llu %llu %llu %llu\n",calls,slides,accepted,fallback);
}
inline void record(double d,double load,double mobility,int prev,int slip,double f) {
    ++calls;
    slides += slip!=0;
    if (samples && calls%1559==0) {
        double row[]={d,load,mobility,double(prev),double(slip),f};
        fwrite(row,sizeof row,1,samples);
    }
}
template<typename Exact>
double predict(double delta, double load, double m, int& slip, Exact exact) {
    const int sign = delta>0 ? 1 : -1;
    const double d=std::abs(delta), p=m*load;
    if (!load || (sign!=slip && d<=1.2*p)) {
        slip=0;
        return load ? delta/m : 0;
    }
    // y = e/.08, z = y exp(-y). Only the increasing branch is stable.
    const double u=d-.32*p, h=(1.2-.32)*p;
    if (u>0) {
        const double z=h*std::exp(-u/.08)/.08;
        if (z<.35) {
            double y=z;
            for (int i=0;i<size;i++)
                y=std::max(y,lines[i].slope*z+lines[i].bias);
            const double x=u-.08*y;
            const double f=.32*load+.08*y/m;
            if (x>0 && y<.8 && f<=1.2*load &&
                std::abs(y-z*std::exp(y)) < 1e-5) {
                slip=sign;
                ++accepted;
                return sign*f;
            }
        }
    }
    ++fallback;
    return exact();
}
}
