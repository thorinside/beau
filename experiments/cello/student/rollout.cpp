#include "voice.hpp"
#include <iostream>
#include <fstream>
#include <vector>
#include <algorithm>
#include <chrono>
using namespace beau;
Model read(const char *path) {
    std::ifstream f(path);
    Model m{};
    for(auto net:{&m.up,&m.down}) {
        f>>net->count;
        if(net->count<1 || net->count>24) std::abort();
        for(int i=0;i<net->count;i++) f>>net->planes[i].m>>net->planes[i].b;
    }
    for(auto &row:m.observation) for(auto &x:row) f>>x;
    for(float &x:m.gain) f>>x;
    for(float &x:m.attack) f>>x;
    if(!f) std::abort();
    return m;
}
int main(int argc,char **argv) {
    if(argc!=3) return 2;
    Model m=read(argv[1]);
    Voice voice;
    int frames;
    Controls c{};
    c.player=std::atof(argv[2]);
    bool joined=false;
    std::vector<float> out;
    while(std::cin>>frames>>c.hz>>c.level>>c.beta>>c.speed>>c.weight>>c.join) {
        c.seconds=frames/fs;
        voice.start(joined);
        joined=c.join;
        for(int i=0;i<frames;i++) {
            float x=voice.sample(m,c);
            if(!(std::abs(x)<4)) std::abort();
            out.push_back(x);
        }
    }
    std::fwrite(out.data(),sizeof(float),out.size(),stdout);
}
