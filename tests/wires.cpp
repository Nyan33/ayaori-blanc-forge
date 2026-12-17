#include "drums.hpp"
#include "wires.hpp"
#include <cstdio>
using namespace forge;
int main(){
    Values p{};
    for(int i=0;i<Count;i++) p[i]=params[i].initial;
    for(int i:{1,0,3}){
        WireBundle w{}; w.init(48000); Drum d{}; d.init(48000,i);
        d.strike(Normal,.93f,p);
        float power=0,tail=0;
        for(int n=0;n<48000;++n){
            d.next();
            float s=w.next(i==1?d.bridge:0,i==1?0:d.bridge);
            if(n<10000)power+=s*s; if(n>44000) tail+=s*s;
        }
        std::printf("snare wires via drum %d: energy %.5f, last 80ms %.8f\n",i,power,tail);
        if(!std::isfinite(power)||power<.01f||tail>1.e-6f)return 1;
    }
}
