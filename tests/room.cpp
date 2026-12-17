#include "room.hpp"
#include <cstdio>
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"room error at %d: %s\n",__LINE__,#c);return 1;}}while(false)
int main(){
    using namespace forge::scene;
    Room room;Mesh kit;
    room.shadow.build(kit);
    int covered=0,penumbra=0,umbra=0;
    for(float a:room.shadow.blur){
        CHECK(0<=a && a<=1);
        covered+=a>.012f;penumbra+=a>.065f&&a<.26f;umbra+=a>.45f;
    }
    CHECK(covered>4000&&penumbra>1200&&umbra>1600);
    CHECK(room.shadow.shade(20,0)==0 && room.shadow.shade(-8.1f,6.f)==0);
    float d=-100;
    auto floor=room.pixel({-.15f,8.f,10.f},{0,-1,-1.3f},d,{}, {0,0,1},150);
    CHECK(d>-10 && lum(floor)>11 && lum(floor)<130);
    auto wall=room.pixel({0,2.52f,10.f},{0,0,-1},d,{}, {0,0,1},150);
    CHECK(d<-8.65f && lum(wall)>15);
    auto cabinet=room.pixel({-7.02f,.9f,10.f},{0,0,-1},d,{}, {0,0,1},150);
    CHECK(d<-4.2f && d>-4.4f && lum(cabinet)>15);
    auto window=room.pixel({5.8f,3.8f,10.f},{0,0,-1},d,{}, {0,0,1},150);
    CHECK(d<-8.7f && window.z>window.x+8.f);
    std::printf("World-shadow cells: %d covering, %d soft penumbra, %d strong. Floor, rear wall, cabinet and glass depths passed.\n",covered,penumbra,umbra);
}
