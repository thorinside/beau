// Included in the experiment's anonymous namespace.
bool identical(float a, float b) {
    return std::memcmp(&a,&b,sizeof(a))==0;
}

std::FILE* vectors = nullptr;

void checkRaw(float d, float p, float expected) {
    require(identical(generated::Static{}(d,p),expected),"raw static mismatch");
    require(identical(generated::Hybrid{}(d,p),expected),"raw hybrid mismatch");
    if (vectors) {
        float row[] = {d,p,expected};
        require(std::fwrite(row,sizeof(row),1,vectors)==1,"write ARM vectors");
    }
}

void exportLoop(const Tree& tree, const Inputs& in) {
    Samples out(in.size());
    render<true>(tree,in,out);
    auto file = std::fopen(".build/loop.bin","wb");
    require(file,"open ARM loop");
    for (size_t i=0; i<in.size(); ++i) {
        float row[] = {in[i].bow,in[i].p,out[i]};
        require(std::fwrite(row,sizeof(row),1,file)==1,"write ARM loop");
    }
    require(!std::fclose(file),"close ARM loop");
}

auto around(float x) {
    return std::array<float,3>{std::nextafter(x,-10.f),x,std::nextafter(x,10.f)};
}

void checkBlocks(const Tree& tree) {
    int n=0, outside=0;
    for (float edgeP : pressures)
        for (float edgeD : distances)
            for (float p : around(edgeP))
                for (float d : around(edgeD)) {
                    if (d<0 || d>maxSpeed || p<0 || p>1) {
                        require(block(d,p)==16 && identical(generated::Hybrid{}(d,p),tree(d,p)),
                                "out of domain fallback");
                        ++outside;
                    } else {
                        int row = (p>.25f)+(p>.5f)+(p>.75f);
                        int col = (d>.0625f)+(d>.25f)+(d>.75f);
                        require(block(d,p)==4*row+col,"dispatch edge");
                        checkRaw(d,p,tree(d,p));
                        ++n;
                    }
                }
    std::printf("hybrid edge pairs %d outside %d expressions %d candidates by block:",
                n,outside,generated::expressions);
    for (int i=0; i<16; ++i) std::printf(" %d",generated::retained[i]);
    std::puts("");
}

void checkContact(const Tree& tree, const Decision& dt, float v, float p) {
    float expected = contact(tree,v,p);
    require(identical(contact(dt,v,p),expected) &&
            identical(contact(generated::Static{},v,p),expected) &&
            identical(contact(generated::Hybrid{},v,p),expected),"contact mismatch");
}

Inputs boundaries(const Tree& tree, const Decision& dt) {
    Inputs deepest;
    size_t tested=0, guarded=0, contacts=0;
    auto probe = [&](float d, float p) {
        if (!(d>=0 && d<=maxSpeed && p>=0 && p<=1)) return;
        Decision::Work work;
        const float expected = tree(d,p);
        require(identical(dt(d,p),expected) &&
                identical(dt.evaluate<true>(d,p,work),expected),"raw decision mismatch");
        checkRaw(d,p,expected);
        ++tested;
        guarded += work.full;
        if (work.full && work.bands+work.splits==8) deepest.push_back({d,p});
    };
    auto sweep = [&](float p) {
        if (!(p>=0 && p<=1)) return;
        for (float speed : around(p))
            for (float v : {-speed,speed}) {
                checkContact(tree,dt,v,p);
                ++contacts;
            }
        for (float d : {0.f,std::nextafter(0.f,1.f),3-p,3.f}) probe(d,p);
        for (float edge : distances)
            for (float d : around(edge)) probe(d,p);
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
    for (float edge : pressures)
        for (float p : around(edge)) sweep(p);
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
            checkContact(tree,dt,v,p);
        }
    std::printf("additional raw rectangle %d contact grid %d bit mismatches 0\n",509*251,509*251);
    require(!deepest.empty(),"exercise deepest guarded fallback");
    return deepest;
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
    int candidates=0;
    auto traced = [&](float d, float p) {
        Decision::Work work;
        float y = dt.evaluate<true>(d,p,work);
        require(identical(y,tree(d,p)) && identical(y,dt(d,p)),"raw slip path");
        Decision::Work fixed;
        require(identical(generated::Static{}.evaluate<true>(d,p,fixed),y) &&
                fixed.bands==work.bands && fixed.splits==work.splits && fixed.full==work.full,
                "static traversal");
        checkRaw(d,p,y);
        const int rect = block(d,p);
        require(rect<16,"gesture domain");
        candidates += generated::retained[rect];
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
    render<feedback>(generated::Static{},in,actual);
    require(!std::memcmp(reference.data(),actual.data(),in.size()*sizeof(float)),"static output");
    render<feedback>(generated::Hybrid{},in,actual);
    require(!std::memcmp(reference.data(),actual.data(),in.size()*sizeof(float)),"hybrid output");
    stats.print(test,in.size());
    std::printf("%s hybrid mean candidates %.4f full 0\n",test,double(candidates)/stats.calls);
}

void describe(const Decision& dt) {
    using Fixed = generated::Static;
    require(dt.root==Fixed::root &&
            dt.pressure.size()*sizeof(Decision::Pressure)==sizeof(Fixed::pressure) &&
            dt.excess.size()*sizeof(Decision::Excess)==sizeof(Fixed::excess) &&
            !std::memcmp(dt.pressure.data(),Fixed::pressure,sizeof(Fixed::pressure)) &&
            !std::memcmp(dt.excess.data(),Fixed::excess,sizeof(Fixed::excess)),
            "generated decision nodes");
    size_t nodes = dt.pressure.size()*sizeof(Decision::Pressure)
                 + dt.excess.size()*sizeof(Decision::Excess);
    size_t allocated = dt.pressure.capacity()*sizeof(Decision::Pressure)
                     + dt.excess.capacity()*sizeof(Decision::Excess);
    std::printf("decision pressure %zu excess %zu node bytes %zu coefficients %zu root %zu "
                "payload %zu object %zu allocated arrays %zu resident %zu\n",
                dt.pressure.size(),dt.excess.size(),nodes,sizeof(dt.model),sizeof(dt.root),
                nodes+sizeof(dt.model)+sizeof(dt.root),sizeof(dt),allocated,sizeof(dt)+allocated);
}
