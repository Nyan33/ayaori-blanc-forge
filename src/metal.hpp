#pragma once
#include "drums.hpp"
namespace forge {
// Inharmonic bending-mode approximation to spun bronze. Products of
// adjacent modes rotate pairs of velocities (conservative up to O(k^4)).
// This scatters energy out of the initial low flexure into bright wash.
// Short unresolved high modes use shaped stochastic excitation instead of
// storing PCM or modelling thousands of individual plate eigenfrequencies.
struct Plate {
    static constexpr int N=96;
    static constexpr float root[]={558,305,246,283,278,484};
    static constexpr float sustain[]={.27f,.42f,.53f,.31f,.45f,.20f};
    Mode m[N],sheen[24];
    float slope[N],radiate[N],force[N];
    float rate{},coupling{},wash{},contact{},bright{},washDecay{},coupleDecay{},contactDecay{},choke{1},sc{};
    int id{},remaining{};
    LP low,air,tip,edge,roll;
    Noise noise{};
    // Secondary bronze plate, unequal thickness and a moving clutch.
    Mode lower[12]{};
    bool paired{};
    float gap=.34f,targetGap=.34f,gapRate{},spreadOut{},collisionMix{},squeeze{},twinFactor{};
    void init(float sr,int i) {
        rate=sr; id=i; sc=std::sqrt(48000.f/sr);
        noise.seed=0xda7c009u+44561*i;
        low.tune(i==0?4300.f:i==3?1750.f:2500.f,rate);
        air.tune(9500,rate); roll.tune(7200,rate); tip.tune(5460,rate); edge.tune(1180,rate);
        // An overlapping set of short plate modes resolves the initial
        // narrow impact into a dense, non-flat wash around each instrument's bell.
        for(int j=0;j<24;++j){
            float f=(i==0?2840.f:i==3?935.f:1520.f)+(359.f+13.f*i)*j+noise.sample()*118;
            float width=.00064f+.00057f*(1.f+noise.sample());
            sheen[j].tune(f,width,rate,(j&1?-1.f:1.f)*.043f/std::sqrt(width*sr/80.f));
        }
        gapRate=1.f-decay(.0044f,rate);
        for(int j=0;j<N;++j){
            // A thin plate has approximately linear modal density in Hz.
            float f=root[id]+153.f*j+(j?noise.sample()*68.f:0);
            if(id==2 && j<4) f=std::array{481.f,812.f,1133.f,1812.f}[j];
            float life=sustain[id]*(.78f+.16f*noise.sample())/(1+f*.000147f);
            float g=std::min(1.f,f/(id==0?5200.f:3100.f))*(1.f-.000024f*f);
            if(id==3)g+=.28f/(1+std::abs(f-1200.f)*.0015f);
            m[j].tune(f,life,sr,g*.30f);
            slope[j]=clamp(f/6400.f,.1f,1.6f);
            radiate[j]=noise.sample()<0?-1.f:1.f;
            if(id==0 && j<12)lower[j].tune(f*(.831f+.011f*(j%3)),life*.74f,sr,g*.27f);
        }
    }
    void grip() {
        if(remaining>0){
            choke=decay(.008f,rate);
            washDecay=std::min(washDecay,decay(.006f,rate));
            contactDecay=std::min(contactDecay,decay(.002f,rate));
            remaining=std::min(remaining,int(.13f*rate));
        }
    }
    void strike(Strike type,float v,const Values& p,StrikeInfo hitPoint={{.72f,.24f},1.f,1.f}) {
        if(type==Grab) { grip();return; }
        const bool bell=type==Bell, ride=id==2, hat=id==0;
        const bool newPair=hat && p[Physical]>.5f;
        if(newPair!=paired){
            for(auto& mode:lower)mode.clear();
            gap=targetGap=.34f;spreadOut=collisionMix=squeeze=0;
        }
        paired=newPair;
        bool bow=(ride&&type==Normal)||type==Bow, pedal=type==Pedal;
        float hit=v*(.4f+.6f*v)*(hitPoint.force);
        float time=sustain[id]*(.53f+.86f*p[Bloom]);
        if(hat){
            if(type==Normal)time=.021f;
            if(type==Pedal)time=.032f;
            if(type==Half)time=.092f;
        }
        // Closed hats make contact in both plates and damp any open tail.
        float extra=hat?std::max(0.f,1.f/time-1.f/sustain[id]):0.f;
        if(paired){
            targetGap=type==Pedal?.018f:type==Normal?.042f:type==Half?.19f:.40f;
            if(!remaining)gap=targetGap;
            // Each articulation changes clutch clearance; it does not simply
            // replace the resonance tail already stored in the pair.
            extra=std::max(0.f,1.f/(time*1.35f)-1.f/sustain[id]);
            twinFactor=1.f-(3.6f/rate);
            squeeze=pedal?hit*.33f:0.f;
        }
        choke=std::exp(-extra/rate);
        washDecay=decay(time*(bell?.28f:bow?.58f:.79f),rate);
        coupleDecay=decay(std::min(time,.075f),rate);
        contactDecay=decay(ride?.0055f:.0038f,rate);
        float radius=std::hypot(hitPoint.xy.x,hitPoint.xy.y);
        bright=p[Bronze]*(.55f+.42f*v+.17f*radius)*hitPoint.hard;
        float plateEnergy=(bell?.14f:bow?.41f:hat?.68f:id==3?.88f:.81f);
        wash=std::min(1.7f,wash*.60f+hit*plateEnergy*(.64f+p[Bloom]*.65f));
        coupling=std::min(.15f,coupling*.4f+.115f*plateEnergy*hit);
        contact=hit*(bell?1.12f:bow?1.0f:pedal?.38f:.71f);
        float azimuth=std::atan2(hitPoint.xy.y,hitPoint.xy.x);
        if(bell)radius=std::min(.23f,radius);
        for(int j=0;j<N;++j){
            float impact=std::cos(radius*(2.5f+.68f*j))*(.32f+bright*slope[j]);
            float partial=impact*(ride?.58f:.43f)*(.84f+.23f*std::cos((1+j%4)*azimuth+.64f*(j%3)));
            if(ride && j<4)partial+=bell?(j==1?3.5f:1.75f):bow?.7f:.24f;
            force[j]=partial;
            m[j].excite(hit*partial);
        }
        if(paired)for(int j=0;j<12;++j)lower[j].excite(hit*force[j]*(pedal?.91f:.33f));
        remaining=int(std::max(.17f,time*10)*rate);
    }
    float next() {
        if(!remaining)return 0;
        float s=0,other=0;
        spreadOut=0;
        float fuzz=noise.sample(), turbulence=noise.sample();
        if(paired){
            gap+=gapRate*(targetGap-gap);
            float contact=std::max(0.f,std::abs(m[2].x-lower[2].x)*.74f-gap);
            float grab=contact/(.24f+contact);
            collisionMix=std::max(grab,collisionMix*twinFactor);
            squeeze*=contactDecay;
            // Neutral when open: energy is transferred only when the two
            // plates meet or the pedal closes. Friction drains that energy.
            for(int j=0;j<12;++j){
                float p=.045f*sc*grab;
                float transfer=p*(m[j].y-lower[j].y);
                m[j].y-=transfer;lower[j].y+=transfer;
                lower[j].excite(fuzz*.036f*sc*(grab+.25f*squeeze));
                other+=lower[j].step(choke*(1.f-.012f*grab*sc))*radiate[11-j];
            }
        }
        float k=clamp(coupling*sc*(turbulence+.38f*m[2].x),-.19f,.19f);
        float c=std::sqrt(1.f-k*k);
        float drive=(contact*.093f+wash*.014f)*fuzz*sc;
        for(int j=0;j<N;j+=2){
            auto& a=m[j]; auto& b=m[j+1];
            float u=c*a.y+k*b.y;
            b.y=c*b.y-k*a.y;
            a.y=u;
            a.excite(drive*force[j]); b.excite(drive*force[j+1]);
            s+=a.step(choke)*radiate[j]+b.step(choke)*radiate[j+1];
        }
        float top=air.feed(turbulence);
        float velvet=low.high(top);
        float collision=edge.high(tip.feed(fuzz))*contact;
        float bloom=wash*(1.f-.74f*contact);
        float scatter=0;
        for(auto& mode:sheen){
            mode.excite(fuzz*bloom);
            scatter+=mode.step();
        }
        float high=roll.feed(velvet*bloom)*(.31f+bright*.68f)+scatter*(.53f+.36f*bright);
        if(paired){
            high=high*.69f+.11f*collisionMix*edge.high(tip.feed(turbulence));
            collision*=.84f;
            spreadOut=.24f*other+.42f*high*(.65f+.35f*gap/.40f);
        }
        float z=s*(id==2?.168f:.188f)+high*.76f+collision*1.12f;
        if(paired)z+=.13f*other;
        wash*=washDecay;coupling*=coupleDecay;contact*=contactDecay;
        if(!--remaining) {
            for(auto& mode:m)mode.clear();
            for(auto& mode:sheen)mode.clear();
            if(paired)for(auto& mode:lower)mode.clear();
            wash=contact=coupling=0; roll.z=air.z=low.z=tip.z=edge.z=0;
        }
        return z;
    }
};
}
