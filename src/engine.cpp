#include "engine.hpp"
namespace forge {
namespace {
constexpr float pans[]={0.f,-.12f,-.35f,.08f,.42f,.67f,-.58f,-.76f,.53f,.83f,.72f,-.13f};
// Odd-symmetric smooth peak ceiling; linear up to the shoulder.
float shape(float x) {
    float a=std::abs(x);
    if(a<.58f)return x;
    float t=a-.58f;
    return std::copysign(.58f+.375f*t/(.375f+t),x);
}
Stereo spread(float v,float pos){return {v*(1.f-.62f*pos),v*(1.f+.62f*pos)};}
}
Engine::Engine(float sr):rate(sr),smooth(1-decay(.002f,sr)) {
    for(int i=0;i<Count;i++)values[i]=params[i].initial;
    space.init(rate);
    stage.init(rate);
    dcL.tune(18,rate);dcR.tune(18,rate);
    reset();
}
void Engine::reset(){strikes.fill(0);tailReset();}
void Engine::tailReset(){
    for(int i=0;i<6;++i) {
        drum[i]=Drum{}; drum[i].init(rate,i);
        metal[i]=Plate{};metal[i].init(rate,i);
        bronzeDamping[i]={};bronzeDamping[i].tune(i==0?7200.f:5800.f,rate);
    }
    wire=WireBundle{}; wire.init(rate);
    space.clear();stage.clear();dcL.z=dcR.z=0;
    wireTail=live=0; mix=values;glow.fill(0);
}
void Engine::strike(int midi,float v){
    const auto k=address(midi); if(k.piece<0)return;
    if(!live)mix=values;
    const auto hit=performance(k,values[Human],values[Seed],2*values[StrikeX]-1,2*values[StrikeY]-1,
        k.type==Grab?strikes[k.piece]:++strikes[k.piece]);
    if(k.piece<HiHat){
        drum[k.piece].strike(k.type,v,values,hit);
        wireTail=int(rate*1.35f);
    }else metal[k.piece-HiHat].strike(k.type,v,values,hit);
    if(k.type!=Grab)glow[k.piece]=v;
    live=int(rate*6.f);
}
Stereo Engine::next(){
    if(!live) return {};
    if(!--live){ tailReset(); return {}; }
    for(int i=0;i<Count;++i)mix[i]+=smooth*(values[i]-mix[i]);
    for(auto& x:glow) x=std::max(0.f,x-5.f/rate);
    Stereo skins{},bronze{};
    std::array<float,Pieces> taps{};
    float spill=0;
    for(int i=0;i<6;++i) {
        float wave=drum[i].next();
        if(i!=1) spill+=drum[i].bridge;
        float level=i==0?mix[Kick]:i==1?mix[Snare]:mix[Toms];
        taps[i]=wave*level;
        skins=skins+spread(taps[i],pans[i]);
        float plate=metal[i].next();
        // Keep the bell and the edge audible but tame the high fizz without
        // applying an equalizer to the entire close/ambient drum mix.
        float softened=bronzeDamping[i].feed(plate);
        if(mix[Weight]>0.f)plate-=.76f*mix[Weight]*(plate-softened);
        taps[i+6]=plate*(i?mix[Plates]*.65f:mix[Hats]*.91f);
        bronze=bronze+spread(taps[i+6],pans[i+6]);
        if(i==0&&metal[0].paired){
            float side=metal[0].spreadOut*mix[Hats];
            bronze=bronze+Stereo{side*.58f,-side*.71f};
        }
    }
    if(wireTail) {
        --wireTail;
        auto buzz=wire.next(drum[1].bridge,spill);
        if(drum[1].coupled){
            // Closed snare collisions dissipate rear-head velocity. Energy
            // already transferred to the wires is not re-injected upstream.
            float loss=1.f-.087f*wire.energy*48000.f/(rate+48000.f);
            drum[1].cavity.other[0].y*=loss;
            drum[1].cavity.other[1].y*=loss;
        }
        float wires=buzz*mix[Wires]*1.49f*mix[Snare];
        taps[1]+=wires;
        skins=skins+spread(wires,pans[1]);
    }
    Stereo near=(skins+bronze*.38f)*mix[Direct];
    Stereo high=space.overhead(skins*.37f+bronze*1.13f)*mix[Overheads];
    Stereo ambient=space.room(skins+bronze*.73f)*(mix[Room]*.76f);
    stage.capture(taps);
    if(mix[Field]>0.f){
        auto field=stage.record();
        float t=mix[Field];
        // Blend geometry before the mix controls. Near mics retain the
        // flexible stereo kit image, plus distance-weighted bleed from the
        // staggered L/R close group. Reflections also drive part of the diffused tail.
        Stereo dry=near+Stereo{field.bleed.left,field.bleed.right}*(.29f*mix[Direct]);
        Stereo stereo{field.overhead.left,field.overhead.right};
        Stereo wet{field.room.left,field.room.right};
        near=near*(1.f-t)+dry*t;
        high=high*(1.f-t)+(stereo*mix[Overheads])*t;
        ambient=ambient*(1.f-.52f*t)+(wet*mix[Room])*(.75f*t);
    }
    Stereo out=(near+high+ambient)*(mix[Output]*.62f);
    return {shape(dcL.high(out.l)),shape(dcR.high(out.r))};
}
}
