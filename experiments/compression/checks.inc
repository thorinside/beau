// Included in the experiment's anonymous namespace.
bool identical(float a, float b) {
    return std::memcmp(&a,&b,sizeof(a))==0;
}

void boundaries(const Tree& tree, const Decision& dt) {
    size_t tested=0, guarded=0, contacts=0;
    auto probe = [&](float d, float p) {
        if (!(d>=0 && d<=maxSpeed && p>=0 && p<=1)) return;
        Decision::Work work;
        const float expected = tree(d,p);
        require(identical(dt(d,p),expected) &&
                identical(dt.evaluate<true>(d,p,work),expected),"raw decision mismatch");
        ++tested;
        guarded += work.full;
    };
    auto around = [](float x) {
        return std::array<float,3>{std::nextafter(x,-10.f),x,std::nextafter(x,10.f)};
    };
    auto sweep = [&](float p) {
        if (!(p>=0 && p<=1)) return;
        for (float speed : around(p))
            for (float v : {-speed,speed}) {
                require(identical(contact(dt,v,p),contact(tree,v,p)),"stick boundary");
                ++contacts;
            }
        for (float d : {0.f,std::nextafter(0.f,1.f),3-p,3.f}) probe(d,p);
        // All original pairwise intersections, even those hidden by min/max.
        struct Slice { double m, intercept; };
        std::vector<Slice> lines{{-(drop/(1-drop)),p}};
        for (const auto& b : tree.branches)
            for (auto l : b.lines) {
                const double y = double(l.slope)*p+l.bias;
                for (auto x : lines)
                    if (x.m!=b.slope)
                        for (float d : around(float((x.intercept-y)/(b.slope-x.m))))
                            probe(d,p);
                lines.push_back({b.slope,y});
            }
        for (auto& n : dt.excess)
            for (float offset : {-Decision::guard,0.f,Decision::guard})
                for (float d : around(n.cut(p)+offset)) probe(d,p);
    };
    for (int j=0; j<=256; ++j) sweep(j/256.f);
    for (auto& n : dt.pressure)
        for (float p : around(n.cut)) sweep(p);
    for (auto& b : tree.branches)
        for (size_t i=0; i<3; ++i)
            for (size_t j=0; j<i; ++j) {
                auto x=b.lines[i], y=b.lines[j];
                if (x.slope!=y.slope)
                    for (float p : around(float((double(y.bias)-x.bias)/(double(x.slope)-y.slope))))
                        sweep(p);
            }
    require(guarded && guarded<tested,"exercise decision and fallback");
    std::printf("boundary raw %zu (full %zu) stick/contact %zu bit mismatches 0\n",
                tested,guarded,contacts);
    for (int j=0; j<251; ++j)
        for (int i=0; i<509; ++i)
            probe((i+0.5f)*maxSpeed/509,(j+0.5f)/251);
    for (int j=0; j<251; ++j)
        for (int i=0; i<509; ++i) {
            float v=(i+0.5f)*maxSpeed/509, p=(j+0.5f)/251;
            require(identical(contact(dt,v,p),contact(tree,v,p)),"off-grid contact mismatch");
        }
    std::printf("additional raw rectangle %d contact grid %d bit mismatches 0\n",509*251,509*251);
}

struct PathStats {
    int calls=0, full=0, pCuts=0, dCuts=0, maxGuardDepth=0;
    std::array<int,32> depths{};
    void add(Decision::Work w) {
        ++calls;
        pCuts += w.bands;
        dCuts += w.splits;
        int depth = w.bands+w.splits;
        require(depth>0 && depth<int(depths.size()),"path bounds");
        ++depths[depth];
        if (w.full) {
            ++full;
            maxGuardDepth = std::max(maxGuardDepth,depth);
        }
    }
    void print(const char* test, size_t n) const {
        require(calls>0 && full*100<calls,"under 1% full fallback on gestures");
        std::printf("%s samples %zu raw slips %d full %d max_full_depth %d "
                    "mean pressure %.4f excess %.4f total %.4f depth:count",
                    test,n,calls,full,maxGuardDepth,double(pCuts)/calls,double(dCuts)/calls,
                    double(pCuts+dCuts)/calls);
        for (size_t i=0; i<depths.size(); ++i)
            if (depths[i]) std::printf(" %zu:%d",i,depths[i]);
        std::puts(" bit mismatches 0");
    }
};

template<bool feedback>
void comparePaths(const Tree& tree, const Decision& dt, const Inputs& in, const char* test) {
    PathStats stats;
    auto traced = [&](float d, float p) {
        Decision::Work work;
        float y = dt.evaluate<true>(d,p,work);
        require(identical(y,tree(d,p)) && identical(y,dt(d,p)),"raw slip path");
        stats.add(work);
        return y;
    };
    Samples reference(in.size()), actual(in.size());
    render<feedback>(tree,in,reference);
    render<feedback>(traced,in,actual);
    require(std::memcmp(reference.data(),actual.data(),in.size()*sizeof(float))==0,
            "instrumented output");
    render<feedback>(dt,in,actual);
    require(std::memcmp(reference.data(),actual.data(),in.size()*sizeof(float))==0,
            "decision output");
    stats.print(test,in.size());
}

void describe(const Decision& dt) {
    size_t nodes = dt.pressure.size()*sizeof(Decision::Pressure)
                 + dt.excess.size()*sizeof(Decision::Excess);
    size_t allocated = dt.pressure.capacity()*sizeof(Decision::Pressure)
                     + dt.excess.capacity()*sizeof(Decision::Excess);
    std::printf("decision pressure %zu excess %zu node bytes %zu coefficients %zu root %zu "
                "payload %zu object %zu allocated arrays %zu resident %zu\n",
                dt.pressure.size(),dt.excess.size(),nodes,sizeof(dt.model),sizeof(dt.root),
                nodes+sizeof(dt.model)+sizeof(dt.root),sizeof(dt),allocated,sizeof(dt)+allocated);
}
