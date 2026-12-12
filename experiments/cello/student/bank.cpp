#include "../coupled.hpp"
#include <cstdio>

int main() {
    for (double z : {.74,.55}) {
        cello::CoupledBody body;
        for (int i=0; i<48000; ++i) {
            double x = i==0;
            double y = body.step(x,z,cello::rate/(z==.74?117.:185.),.992);
            double pair[]={y,body.reflected+x};
            std::fwrite(pair,sizeof(pair),1,stdout);
        }
    }
}
