#include "mechanics.hpp"
#include <cstdio>
using namespace forge;
int main(){
    for(float sr:{8000,44100,48000,96000,192000}){
        Mode m;
        m.tune(170,.15f,sr,1.f);
        Contact c;
        c.hit(sr,.0004f,1);
        double total=0;
        for(int i=0;i<sr*.15f;i++){
            float impulse=c.next(); total+=impulse;
            m.excite(impulse); m.step();
        }
        float amp=std::hypot(m.x,m.y);
        if(std::abs(total-1)>.0005 || std::abs(amp-std::exp(-1.f))>.01f) return 1;
        float before=m.x;
        m.excite(.1f);
        if(m.x!=before) return 2;
        std::printf("%.0f Hz: area=%.6f amplitude at 150ms=%.4f\n",sr,total,amp);
    }
}
