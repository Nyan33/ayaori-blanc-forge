#pragma once
#include "spatial.hpp"
#include <utility>
namespace forge {
// A mass approaching a membrane. In normalized time its unilateral force
// is Hertz-like k*d^(3/2), with mild loss. Position, inbound speed, relative
// head motion and tip compliance determine when it releases. No tape/waveform.
struct TipMass {
    float depth{},speed{},dt{},k{},area{},rebound{};
    unsigned life{};
    void begin(float sr,float v,float period,float hardness,float energy){
        depth=.010f+.014f*v;speed=.73f+.36f*v;
        dt=std::min(.15f,1.f/(sr*period)); // stable even at 8 kHz
        k=14.f+18.f*hardness;area=energy*.65f;
        rebound=0;life=unsigned(sr*period*3)+8;
    }
    float step(float membrane){
        if(!life)return 0.f;
        --life;
        float absorb=0;
        // Symmetric substeps compute a bounded impulse over the sample.
        for(int j=0;j<2;++j){
            float delta=clamp(depth,0.f,.72f);
            float force=k*delta*std::sqrt(delta);
            float rel=speed-clamp(membrane,-.39f,.39f);
            float damping=.50f*std::max(0.f,rel)*std::min(1.f,4*delta);
            float f=std::max(0.f,force+damping);
            speed-=f*dt*.5f;
            depth+=(speed-clamp(membrane,-.39f,.39f))*dt*.5f;
            absorb+=f;
        }
        if(depth<=0&&speed<0){rebound=-speed;life=0;}
        return absorb*dt*.5f*area;
    }
};
// Staggered coupling kick for two mass-normalized modal oscillators. Applying
// equal-and-opposite forces uses the relative displacement; the sound is
// the result of interchanging energy rather than an EQ on the outgoing signal.
inline void reciprocal(Mode& a,Mode& b,float k) {
    float d=k*(a.x-b.x);a.y-=d;b.y+=d;
}
struct Cavity {
    static constexpr int N=6;
    Mode other[N]{},airA{},airB{},beater[3]{};
    std::array<float,N> gap{};
    std::array<TipMass,2> tip{};
    unsigned nextTip{};
    std::array<std::array<float,HeadModes>,2> lobe{};
    std::array<float,HeadModes> forces{};
    float eqA{},eqB{},near{},far{},port{},rearVelocity{},contact{};
    float rate{},previousPush{},beaterOut{};
    bool kick{};
    LP impactBlur,headLoss,throatLoss;
    void init(float sr){
        rate=sr;impactBlur.tune(4600,sr);headLoss.tune(7300,sr);throatLoss.tune(690,sr);
    }
    void strike(float pitch,float seconds,int kind,float velocity,float hard,float force,const float* spatial){
        const bool bass=kind==0,snare=kind==1;
        kick=bass;
        // Lower heads are lightly detuned; shell depth determines the
        // short-cavity branch near the lateral low-mid air resonances.
        const float mode[]{1.04f,1.63f,1.69f,1.76f,2.24f,2.37f};
        for(int i=0;i<N;++i){
            float f=mode[i]*pitch*(bass?1.00f:snare?1.08f:.97f);
            other[i].tune(f,(bass?.63f:snare?.79f:.89f)*seconds/(1.f+i*.17f),rate,1.f);
            gap[i]=tau*pitch/rate*(i==0?(bass?.51f:snare?.31f:.37f):i==1?.24f:.09f)/(1.f+.23f*i);
        }
        float wa=bass?156.f:snare?284.f:(2.32f*pitch+68.f);
        float wb=bass?232.f:snare?429.f:(2.91f*pitch+109.f);
        airA.tune(wa,bass?.048f:snare?.040f:.027f,rate,1.f);
        airB.tune(wb,bass?.036f:snare?.031f:.020f,rate,1.f);
        eqA=tau*wa/rate*(bass?.42f:.27f);
        eqB=tau*wb/rate*(bass?.29f:.21f);
        if(kick){
            // Short flexural recoil of the beater's hard face. These are
            // radiation terms coupled to the contact, not a boosted output
            // band. Attack excites them; the spring's release reverses force.
            constexpr float bands[]={1760.f,2540.f,3440.f};
            for(int i=0;i<3;++i)beater[i].tune(bands[i]*(.97f+.06f*hard),
                (.0014f+.00030f*i)*(.84f+.27f*hard),rate,(i&1)?-.73f:.64f);
        }
        tip[nextTip].begin(rate,velocity,bass?.00238f:snare?.00188f:.00185f,hard,force);
        for(int i=0;i<HeadModes;++i)lobe[nextTip][i]=spatial[i];
        nextTip=(nextTip+1)%tip.size();
    }
    float force(const Mode* upper){
        contact=0;forces.fill(0.f);
        for(int t=0;t<2;++t)if(tip[t].life){
            float x=0;
            for(int i=0;i<N;++i)x+=upper[i].y*lobe[t][i];
            float push=tip[t].step(x*.31f);
            contact+=push;
            for(int i=0;i<HeadModes;++i)forces[i]+=push*lobe[t][i];
        }
        beaterOut=0;
        if(kick){
            float forcing=176.f*(rate/48000.f)*(contact-previousPush);
            for(auto& m:beater){m.excite(forcing);beaterOut+=m.step();}
            previousPush=contact;
        }
        return contact;
    }
    void bridge(Mode* upper){
        for(int i=0;i<N;++i)reciprocal(upper[i],other[i],gap[i]*.5f);
        reciprocal(upper[0],airA,.48f*eqA);
        reciprocal(airA,other[0],.65f*eqA);
        reciprocal(upper[1],airB,.44f*eqB);
        reciprocal(airB,other[1],.62f*eqB);
    }
    void moveRear(){
        float low=other[0].step();
        float middle=other[1].step();
        float rim=other[2].step()-other[3].step()*.71f;
        rearVelocity=other[0].y+other[1].y*.41f;
        far=.92f*low+.61f*middle+.66f*rim+other[4].step()*.27f+other[5].step()*.21f;
        float a=airA.step(),b=airB.step();
        port=throatLoss.feed(a+.77f*b);
        near=headLoss.feed(.83f*other[0].y+.42f*other[1].y+.39f*airA.y+.23f*airB.y);
    }
};
}
