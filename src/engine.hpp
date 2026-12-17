#pragma once
#include "metal.hpp"
#include "wires.hpp"
#include "stage.hpp"
namespace forge {
struct Stereo {
    float l{},r{};
    Stereo operator*(float f)const { return {l*f,r*f}; }
    Stereo operator+(Stereo b)const { return {l+b.l,r+b.r}; }
};
struct Space {
    struct Path {
        std::array<float,8192> line{};
        int len{},cursor{},ready{};
        LP filter;
        float read()const { return ready<len?0.f:line[cursor]; }
        void send(float value) {
            line[cursor]=filter.feed(value);
            if(++cursor==len)cursor=0;
            if(ready<len)++ready;
        }
    };
    Path path[4];
    LP sl,sr,boom;
    void init(float rate) {
        float sec[]={.01087f,.01681f,.02363f,.03017f};
        for(int i=0;i<4;i++) {
            path[i].len=int(sec[i]*rate);
            path[i].filter.tune(7300.f-520.f*i,rate);
        }
        sl.tune(178,rate);sr.tune(175,rate);boom.tune(113,rate);
    }
    void clear() {
        for(auto& d:path) {d.cursor=d.ready=0; d.filter.z=0;}
        sl.z=sr.z=boom.z=0;
    }
    Stereo overhead(Stereo x) { return {sl.high(x.l),sr.high(x.r)}; }
    Stereo room(Stereo x) {
        const float a=path[0].read(),b=path[1].read(),c=path[2].read(),d=path[3].read();
        // Scaled orthogonal scattering matrix, strictly contracting.
        float sub=boom.feed(.5f*(x.l+x.r))*.72f;
        path[0].send(x.l-sub+.29f*(a+b+c+d)); path[1].send(x.r-sub+.26f*(a-b+c-d));
        path[2].send(.66f*(x.r-sub)+.22f*(a+b-c-d)); path[3].send(.71f*(x.l-sub)+.21f*(a-b-c+d));
        return {a+.42f*c-.12f*d,b-.14f*c+.52f*d};
    }
};
class Engine {
    float rate,smooth;
    int live{},wireTail{};
    Values mix{};
    std::array<uint32_t,Pieces> strikes{};
    void tailReset();
    std::array<Drum,6> drum{};
    std::array<Plate,6> metal{};
    WireBundle wire{};
    Space space;
    StageMics stage;
    LP dcL,dcR;
    std::array<LP,6> bronzeDamping{};
    std::array<float,Pieces> glow{};
public:
    Values values{};
    explicit Engine(float sr);
    void reset();
    void strike(int midi,float velocity);
    Stereo next();
    const auto& telemetry()const{return glow;}
};
}
