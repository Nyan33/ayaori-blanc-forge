#pragma once
#include "kit.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace forge {
using std::clamp;
constexpr float tau=6.28318530718f;
struct Noise {
    uint32_t seed;
    float sample() noexcept {
        seed^=seed<<13; seed^=seed>>17; seed^=seed<<5;
        return float(seed>>8)*(1.f/8388608)-1.f;
    }
};
inline float decay(float seconds,float rate){
    return std::exp(-1.f/(seconds*rate));
}
struct LP {
    float z{},c{};
    void tune(float hz,float rate){ c=1-std::exp(-tau*hz/rate); }
    float feed(float x){ z+=c*(x-z); return z; }
    float high(float x){ return x-feed(x); }
};
// Exact damped homogeneous rotation of displacement and velocity, then an
// impulse into velocity. Position and momentum survive a second strike.
struct Mode {
    float x{},y{},a{},b{},gain{};
    void tune(float hz,float seconds,float s,float g) {
        float t=tau*hz/s,r=decay(seconds,s);
        a=std::cos(t)*r; b=std::sin(t)*r;
        gain=hz<.465f*s ? g:0.f;
    }
    void excite(float f) { y+=gain*f; }
    float step(float loss=1.f) {
        float q=a*x+b*y;
        y=(a*y-b*x)*loss; x=q*loss;
        return x;
    }
    // A small additional rotation models a tension excursion; use a
    // normalized second-order rotation, not forcing multiplied by output.
    float stepBent(float bend) {
        float k=1.f-.5f*bend*bend;
        float q=x*k+y*bend;
        y=y*k-x*bend; x=q;
        return step(1.f-.13f*bend*bend*bend*bend);
    }
    void clear(){ x=y=0; }
};
// Half-sine impulse over finite contact time. Its unit area in discrete
// samples keeps a hard beater comparable at 44.1/48/96 kHz.
struct Contact {
    int remain{};
    float a{},b{},coeff{},scale{};
    void hit(float rate,float length,float strength) {
        int n=std::max(2,int(rate*length+.5f));
        float w=tau*.5f/float(n+1); remain=n;
        a=0; b=std::sin(w); coeff=2*std::cos(w);
        scale=strength*std::tan(w*.5f);
    }
    float next() {
        if(remain<=0) return 0.f;
        --remain;
        float f=b*scale,q=b*coeff-a; a=b; b=q;
        return f;
    }
};
}
