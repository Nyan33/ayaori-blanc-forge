#include "raster.hpp"
#include <cstdio>
int main(){
    using namespace forge::scene;
    Raster r;
    for(Camera c:{Camera{},Camera{-.64f,.60f},Camera{2.8f,.52f}}){
        r.render(1920,920,c);
        for(auto v:r.projected)
            if(v.x<1 || v.x>r.width-1 || v.y<1 || v.y>r.height-1)return 3;
        for(auto pix:r.frame)if((pix>>24)!=255)return 4;
        for(int i=0;i<forge::Pieces;++i){
            auto count=std::count(r.owner.begin(),r.owner.end(),i);
            std::printf(" %d:%d",i,int(count));
            if(c.yaw==Camera{}.yaw && count<1500)return 1;
        }
        std::puts("");
    }
}
