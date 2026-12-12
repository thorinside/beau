#include "train.hpp"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
using namespace beau;

void require(bool ok, const char* why) {
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n",why);
        std::exit(1);
    }
}

struct Input { float bow, p; };
using Inputs = std::vector<Input>;
using Samples = std::vector<float>;
constexpr int count = 4*rate;
constexpr int delay = 109;

Inputs gestures() {
    Inputs in(count);
    constexpr double tau = 6.283185307179586;
    uint32_t state = 17;
    auto random = [&]() {
        state = state*1664525u+1013904223u;
        return float(state>>8)/16777216.f;
    };
    for (int i=0; i<rate; ++i) {
        const double t = double(i)/rate;
        in[i] = {float(0.64+0.17*std::sin(19*tau*t)),float(1-std::abs(2*t-1))};
        in[rate+i] = {float(1.4*std::sin(4*tau*t)),float(0.61+0.35*std::cos(7*tau*t))};
        in[2*rate+i] = {float(-1.2+0.21*std::sin(41*tau*t)),
                        float(std::clamp(2.5-4*t,0.,1.))};
        in[3*rate+i] = {3*random()-1.5f,i<rate/2 ? random() : 0.f};
    }
    return in;
}

// Additional gesture kept out of model selection. Starts from silence.
Inputs chirp() {
    Inputs in(rate);
    constexpr double tau = 6.283185307179586;
    for (int i=0; i<rate; ++i) {
        const double t = double(i)/rate;
        in[i] = {float(1.48*std::sin(tau*(1.2*t+8.5*t*t))),
                 float(0.49+0.48*std::sin(tau*5.3*t))};
    }
    return in;
}

struct Oracle {
    float operator()(float d, float p) const { return float(teacher(d,p)); }
};

// Each full pass is independent. The feedback path uses its own state,
// never the reference state. Use the same buffers for each timed method.
template<bool feedback, class Model>
[[gnu::noinline]] void render(const Model& m, const Inputs& in, Samples& out) {
    std::array<float,delay> ring{};
    float prev = 0;
    for (size_t i=0; i<in.size(); ++i) {
        const float free = feedback ? ring[i%delay] : 0;
        const float y = free + contact(m,in[i].bow-free,in[i].p);
        out[i] = y;
        if (feedback) {
            ring[i%delay] = -0.985f*0.5f*(prev+y);
            prev = y;
        }
    }
}

struct Errors {
    double sum = 0, bias = 0, peak = 0;
    int n = 0;
    void add(double e) {
        require(std::isfinite(e),"nonfinite error");
        ++n;
        sum += e*e;
        bias += e;
        peak = std::max(peak,std::abs(e));
    }
    double rms() const { return std::sqrt(sum/n); }
    void print(const char* method, const char* test) const {
        std::printf("%-6s %-11s %7d %.9f %+.9f %.9f\n",method,test,n,rms(),bias/n,peak);
    }
};

template<class Model>
void verify(const Model& m, const char* name, double rmsLimit, double peakLimit) {
    Errors grid;
    // Midpoints in pressure and speed, independent of training lattice.
    for (int j=0; j<251; ++j) {
        const float p = (j+0.5f)/251;
        float last = p;
        for (int i=0; i<509; ++i) {
            float v = (i+0.5f)*maxSpeed/509;
            float y = contact(m,v,p);
            require(y>=0 && y<=std::min(v,p) && contact(m,-v,p)==-y,"passive and odd");
            if (v<=p) {
                require(y==v,"exact stick");
            } else {
                require(y>=(1-drop)*p && y<=last+1e-6f,"decreasing slip and floor");
                last = y;
                grid.add(y-teacher(double(v)-p,p));
            }
        }
        require(std::abs(contact(m,std::nextafter(p,2.f),p)-p)<1e-6,"stick continuity");
    }
    for (float v : {-3.f,-1.f,0.f,1.f,3.f}) {
        require(contact(m,v,0)==0,"no load");
        require(std::isfinite(contact(m,v,1)),"full load");
    }
    require(std::isfinite(m(maxSpeed,1)),"last interpolation cell");
    grid.print(name,"slip-grid");
    require(grid.rms()<=rmsLimit && grid.peak<=peakLimit,"slip error bounds");
}

template<class Model>
void score(const Model& m, const char* name, const Inputs& in,
           const Samples& forces, const Samples& loop, double limit, double loopLimit) {
    Samples y(count);
    render<false>(m,in,y);
    const char* tests[] = {"pressure","reverse","release","stress"};
    Errors total;
    for (int k=0; k<4; ++k) {
        Errors e;
        for (int i=k*rate; i<(k+1)*rate; ++i) {
            if (in[i].p==0) require(y[i]==0,"released force");
            e.add(y[i]-forces[i]);
            total.add(y[i]-forces[i]);
        }
        e.print(name,tests[k]);
    }
    total.print(name,"direct");
    render<true>(m,in,y);
    Errors e;
    float peak = 0, tail = 0;
    for (int i=0; i<count; ++i) {
        e.add(y[i]-loop[i]);
        peak = std::max(peak,std::abs(y[i]));
        if (i>=count-2*delay) tail = std::max(tail,std::abs(y[i]));
    }
    e.print(name,"feedback");
    std::printf("%s feedback peak %.7f final_218_peak %.7f\n",name,peak,tail);
    require(peak<=1.50001 && tail<0.06,"feedback bounded and decaying");
    require(total.rms()<limit,"direct gesture regression");
    require(e.rms()<loopLimit,"feedback waveform regression");
    std::printf("%s feedback RMSE goal <0.04: %s\n",name,e.rms()<0.04?"MET":"MISSED");
}

template<class Model>
void unseen(const Model& m, const char* name, const Inputs& in,
            const Samples& forces, const Samples& loop) {
    Samples y(rate);
    render<false>(m,in,y);
    Errors direct, feedback;
    for (int i=0; i<rate; ++i) direct.add(y[i]-forces[i]);
    render<true>(m,in,y);
    for (int i=0; i<rate; ++i) {
        require(std::abs(y[i])<=1.50001,"unseen feedback bound");
        feedback.add(y[i]-loop[i]);
    }
    direct.print(name,"chirp");
    feedback.print(name,"chirp-loop");
    require(direct.rms()<0.02,"unseen direct force error");
}

using Clock = std::chrono::steady_clock;
constexpr int methods = 6;
constexpr int trials = 2*methods;
constexpr int passes = 4;
struct Times {
    std::array<double,trials> ns{};
    double checksum = 0;
    void print(const char* name) const {
        auto sorted = ns;
        std::sort(sorted.begin(),sorted.end());
        std::printf("%s %.3f [%.3f, %.3f] checksum %.8f trials",name,
            (sorted[trials/2-1]+sorted[trials/2])/2,sorted.front(),sorted.back(),checksum);
        for (double t : ns) std::printf(" %.3f",t);
        std::puts("");
    }
};

template<bool feedback, class Model>
void measure(const Model& m, const Inputs& in, Samples& out, Times& times, int trial) {
    double ns = 0;
    for (int pass=0; pass<passes; ++pass) {
        const auto start = Clock::now();
        render<feedback>(m,in,out);
        const auto end = Clock::now();
        ns += std::chrono::duration<double,std::nano>(end-start).count();
        double check = 0;
        for (float v : out) check += double(v)*v;
        if (trial<0 && pass==0) times.checksum = check;
        require(check>0 && std::isfinite(check) && check==times.checksum,"repeat checksum");
    }
    if (trial>=0) times.ns[trial] = ns/(passes*count);
}

template<bool feedback>
void bench(const Inputs& in, const Tree& tree, const Small& small, const Dense& dense) {
    std::array<Times,methods> t;
    Samples out(count);
    for (int trial=-1; trial<trials; ++trial)
        for (int k=0; k<methods; ++k) {
            int id = (k+trial+methods)%methods;
            switch (id) {
                case 0: measure<feedback>(Solve{},in,out,t[0],trial); break;
                case 1: measure<feedback>(tree,in,out,t[1],trial); break;
                case 2: measure<feedback>(small,in,out,t[2],trial); break;
                case 3: measure<feedback>(dense,in,out,t[3],trial); break;
                case 4: measure<feedback>(Corrected<Tree>{tree},in,out,t[4],trial); break;
                case 5: measure<feedback>(Corrected<Small>{small},in,out,t[5],trial); break;
            }
        }
    std::printf("%s ns/sample, median [min, max]\n",feedback?"feedback":"direct");
    t[0].print("solve"); t[1].print("tree"); t[2].print("small");
    t[3].print("dense"); t[4].print("tree+1"); t[5].print("lut+1");
}
} // namespace

int main(int argc, char** argv) {
    using namespace beau;
    require(argc==1 || (argc==2 && std::string(argv[1])=="--bench"),"usage: experiment [--bench]");
    Tree tree;
    Small small;
    Dense dense;
    train(tree); train(small); train(dense);
    std::printf("%d Hz, tree %zu B, small %zu B, dense %zu B\n",rate,sizeof(tree),sizeof(small),sizeof(dense));
    for (auto& b : tree.branches) {
        std::printf("branch %.9g",b.slope);
        for (auto& line : b.lines) std::printf(" %.9g %.9g",line.slope,line.bias);
        std::puts("");
    }
    std::puts("method case        samples  RMSE        bias         peak_error");
    verify(Solve{},"solve",1e-6,3e-6);
    verify(tree,"tree",0.006,0.05);
    verify(small,"small",0.002,0.02);
    verify(dense,"dense",0.0001,0.002);
    verify(Corrected<Tree>{tree},"tree+1",0.00006,0.002);
    verify(Corrected<Small>{small},"lut+1",0.00006,0.002);
    const Inputs in = gestures();
    Samples forces(count), loop(count);
    render<false>(Oracle{},in,forces);
    render<true>(Oracle{},in,loop);
    score(Solve{},"solve",in,forces,loop,1e-6,0.001);
    score(tree,"tree",in,forces,loop,0.007,0.25);
    score(small,"small",in,forces,loop,0.003,0.15);
    score(dense,"dense",in,forces,loop,0.0002,0.05);
    score(Corrected<Tree>{tree},"tree+1",in,forces,loop,0.00012,0.01);
    score(Corrected<Small>{small},"lut+1",in,forces,loop,0.00012,0.01);
    const Inputs extra = chirp();
    Samples target(rate), response(rate);
    render<false>(Oracle{},extra,target);
    render<true>(Oracle{},extra,response);
    unseen(Solve{},"solve",extra,target,response);
    unseen(tree,"tree",extra,target,response);
    unseen(small,"small",extra,target,response);
    unseen(dense,"dense",extra,target,response);
    unseen(Corrected<Tree>{tree},"tree+1",extra,target,response);
    unseen(Corrected<Small>{small},"lut+1",extra,target,response);
    const auto active = std::count_if(in.begin(),in.end(),[](Input x) {
        return x.p>0 && std::abs(x.bow)>x.p;
    });
    std::printf("direct nonzero slip %ld/%d, timed passes per trial %d, trials %d\n",
                long(active),count,passes,trials);
    std::puts("PASS regression and stability checks (feedback goals reported separately)");
    if (argc==2) {
        bench<false>(in,tree,small,dense);
        bench<true>(in,tree,small,dense);
    }
}
