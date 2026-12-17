#include "drums.hpp"
#include <cstdio>
using namespace forge;
int main(){
    Values p{};
    for(int i=0;i<Count;i++)p[i]=params[i].initial;
    for(int j=0;j<6;++j){
        Drum d{}; d.init(48000,j);
        d.strike(Normal,1,p);
        float peak=0; int pos=0;
        for(int n=0;n<48000;++n){
            auto s=d.next(); peak=std::max(peak,std::abs(s));
            if(n>2000&&n<7000&&d.head[0].x>=0&&d.head[0].y>0&&d.head[0].x<d.head[0].y*d.base) ++pos;
            if(!std::isfinite(s)) return 1;
        }
        std::printf("drum %d: peak %.2f crossings %d\n",j,peak,pos);
        if(peak<.25f || peak>5.f || std::abs(pos*9.6f-d.hz[j])>14) return 2;
    }
}
