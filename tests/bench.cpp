#include "engine.hpp"
#include <chrono>
#include <cstdio>
using namespace forge;
int main(){
    using Clock=std::chrono::steady_clock;
    auto t=Clock::now();
    for(auto& k:map){
        Engine kit(48000);
        kit.strike(k.midi,.95f);
        float peak=0;double sum=0,diff=0;
        for(int n=0;n<24000;n++){
            auto s=kit.next();
            peak=std::max(peak,std::abs(s.l));
            sum+=s.l*s.l;diff+=std::abs(s.l-s.r);
        }
        std::printf("%d %s: peak %.3f power %.2f width %.2f\n",k.midi,k.name,peak,sum,diff);
        if(!std::isfinite(sum) || peak>=.956f || (k.type!=Grab)!=(sum>.01))return 1;
    }
    std::printf("14 seconds rendered in %.3fs\n",std::chrono::duration<double>(Clock::now()-t).count());
}
