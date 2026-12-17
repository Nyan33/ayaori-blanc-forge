#pragma once
#include "mechanics.hpp"
namespace forge {
// A wire bundle follows the resonant head. Relative displacement crosses
// a contact gap; each such contact excites a bank of damped wire resonances.
// Microscopic impacts are decorrelated by a low-mass stochastic drive.
struct WireBundle {
    Mode bank[13];
    LP low,mid,air,pole;
    Noise noise{0x93f1ae72u};
    float env{},fall{},hold{},smooth{},loss{},weight{},energy{};
    void init(float rate) {
        float f[]={835,1212,1424,1831,2250,2541,3138,3563,4127,5072,5843,6310,7711};
        int j=0;
        for(auto& m:bank) {
            m.tune(f[j],.0042f+.0026f*(j%3),rate,(j&1)?.28f:-.28f);
            ++j;
        }
        low.tune(740,rate);mid.tune(8000,rate); air.tune(2700,rate); pole.tune(238,rate);
        loss=decay(.058f,rate); fall=decay(.012f,rate);
        smooth=1-decay(.0014f,rate);
        weight=std::sqrt(48000.f/rate);
    }
    float next(float bottom,float spill) {
        float driven=bottom+spill*.074f;
        float speed=pole.high(driven);
        float contact=std::max(0.f,std::abs(speed)-.0055f);
        float pressure=contact/(.36f+contact);
        hold=std::max(hold*fall,pressure);
        env=std::max(env*loss,pressure);
        float drive=(hold*.57f+env*.43f);
        energy+=smooth*(drive-energy);
        float exc=mid.feed(noise.sample()*(energy+.23f*pressure));
        float wire=0;
        for(auto& m:bank) {
            m.excite(weight*.026f*exc);
            wire+=m.step();
        }
        float blend=low.high(exc)+.40f*air.high(exc);
        return .38f*blend+1.00f*wire;
    }
};
}
