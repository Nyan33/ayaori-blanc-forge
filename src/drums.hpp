#pragma once
#include "coupled.hpp"
namespace forge {
using Values=std::array<float,Count>;
// Hybridised modes of two circular heads with a shared cavity. The first
// two resonances represent the symmetric/antisymmetric coupled air modes;
// higher modes are split non-axisymmetric partials of a loaded membrane.
struct Drum {
    static constexpr float hz[]={57.f,193.f,166.f,133.f,108.f,84.f};
    static constexpr int N=HeadModes;
    Mode head[N],shell[6];
    float weight[N]{},pickup[N]{},bottom[N]{},bendRatios[N]{};
    float base{},rate{},tension{},tensionFall{},bridge{},rasp{},stickFall{},hard{},strikePosition{},voicing{};
    int index{},tail{};
    Noise noise{};
    LP hiss,skin,click,hp,impactHigh,impactLow;
    Contact hit;
    Cavity cavity;
    bool coupled{};
    void init(float sr,int i) {
        index=i; rate=sr; base=hz[i]; noise.seed=0xc16ea019u+3149*i;
        tensionFall=decay(i==0?.015f:i==1?.009f:.024f,sr);
        stickFall=decay(i==0?.0061f:.0046f,sr);
        hiss.tune(1900,sr); skin.tune(7200,sr);
        click.tune(i==0?4300.f:7800.f,sr); hp.tune(i==0?1650.f:950.f,sr);
        impactHigh.tune(i==0?4250.f:6000.f,sr);impactLow.tune(i==0?1550.f:1150.f,sr);
        cavity.init(sr);
        // A fixed pickup, shell lug field and the off-centre wire strip
        // break rotational symmetry. Crossing the centre changes which
        // signed partials arrive in phase without panning the whole drum.
        XY near{.36f,-.41f}, farther{-.34f,.28f};
        int j=0;
        for(auto f:forms)for(int axis=0;axis<(f.m?2:1);++axis,++j){
            float phi=.17f+.09f*i;
            pickup[j]=!f.m?(j==1?-.82f:1.f):.95f*shape(f,near,phi,axis)+.23f*shape(f,farther,phi,axis);
            bottom[j]=.53f*shape(f,{-.32f,.11f},phi,axis)+.31f*shape(f,{.46f,.11f},phi,axis);
            if(j==1)bottom[j]*=-1;
        }
    }
    void strike(Strike type,float v,const Values& p,StrikeInfo hitPoint={{.14f,-.18f},1.f,1.f}) {
        const bool kick=index==0, sn=index==1, stick=type==Stick, rim=type==Rim;
        const auto xy=hitPoint.xy;
        float radius=std::hypot(xy.x,xy.y);
        float force=v*(.43f+.57f*v)*hitPoint.force;
        hard=(kick?p[Beater]:.54f)*(.52f+.48f*v)*hitPoint.hard;
        float pitch=hz[index]*std::exp2(.50f*(p[Tension]-.5f));
        const bool changed=coupled!=(p[Physical]>.5f);
        coupled=p[Physical]>.5f;
        if(changed){cavity={};cavity.init(rate);}
        voicing=p[Weight];
        float tau0=(kick?.060f:sn?.051f:.092f)*std::exp2(1.7f*(.5f-p[Damp]));
        if(voicing>0.f){
            // A heavier shell does not mean a longer, boomy kick: deliberately
            // clamp the bottom head faster while lowering the air mode.
            pitch*=1.f-voicing*(kick?.106f:sn?.158f:.087f);
            tau0*=1.f+voicing*(kick?-.35f:sn?.27f:.14f);
            hard+=voicing*(kick?.19f:.096f)*(1.f-hard);
        }
        if(coupled)tau0*=kick?1.18f:sn?1.29f:1.04f;
        base=tau*pitch/rate;
        int j=0;
        for(auto f:forms)for(int axis=0;axis<(f.m?2:1);++axis,++j) {
            float ratio=j==1?(kick?1.86f:sn?1.72f:1.47f):f.ratio;
            if(f.m)ratio*=1.f+(axis==0?.012f:-.012f)*(1.f+.17f*float(f.m));
            float life=tau0/(1+.38f*(ratio-1));
            if(j==1) life*=kick?.56f:.67f;
            // Finite tip admits less of the shortest modes. A tension step
            // moves mode frequency, but a new hit does not replace ringing.
            float tip=1.f/(1.f+(kick?.13f:.075f)*float(f.m)+.125f*(ratio-1.f));
            weight[j]=f.weight*tip*shape(f,xy,.17f+.09f*index,axis)*(stick?.06f:1.f);
            if(voicing>0.f){
                float inert=j==0?(kick?.59f:sn?.36f:.37f):j==1?(kick?.04f:.22f):
                    -.12f-.085f*std::min(3.f,ratio-1.f);
                weight[j]*=1.f+voicing*inert;
            }
            bendRatios[j]=ratio;
            head[j].tune(pitch*ratio,life,rate,1.f);
        }
        strikePosition=radius;
        constexpr float band[]={718,1143,1861,2875,3651,5138};
        float wood=stick?1.45f:rim?1.20f:kick?.95f*hard:.55f+.48f*radius;
        for(int j=0;j<6;++j) {
            float f=band[j]*(kick?.84f:sn?1.f:.89f)*(1.f+.016f*xy.x);
            float seconds=(j<2?.011f:.0047f)*(stick||rim?1.65f:1);
            float gain=wood*(j==0?.35f:.32f)*(j%2?-1:1);
            if(voicing>0.f){
                f*=1.f-voicing*(j<2?(kick?.086f:.118f):.023f);
                gain*=1.f+voicing*(j<2?(kick?.14f:.29f):kick?.19f:-.13f);
                seconds*=1.f+voicing*(j<2?.13f:-.20f);
            }
            shell[j].tune(f,seconds,rate,gain);
        }
        tension=std::min((kick?.94f:.23f),tension+force*(kick?.81f-.13f*voicing:sn?.14f:.205f));
        if(coupled)cavity.strike(pitch,tau0,index,v,hard,force,weight);
        else hit.hit(rate,(kick?.00079f:.00046f)*(1.13f-.67f*hard-.20f*v),force);
        rasp=force*(kick?.16f+.84f*hard:stick?.20f:rim?.90f:sn?.65f:.79f);
        tail=int(rate*std::max(.55f,13.f*tau0));
    }
    float next() {
        if(tail<=0){bridge=0;return 0;}
        --tail;
        if(!tail){ for(auto& m:head)m.clear(); for(auto& m:shell)m.clear(); }
        float f=coupled?cavity.force(head):hit.next();
        float noisy=noise.sample()*rasp;
        if(coupled){
            float jolt=cavity.impactBlur.feed(f*rate/48000.f*28.f);
            // Real tips excite a short rub/contact band while in contact; body
            // and snare wires can continue after that mass has separated.
            float texture=(index==0?.36f:index==1?.11f:.19f)+(index==0?.68f:index==1?.36f:.25f)*std::min(1.70f,jolt);
            noisy=noisy*texture;
            cavity.bridge(head);
        }
        float contact=click.feed(noisy);
        float grit=hp.high(contact);
        float edge=hiss.high(skin.feed(noisy));
        float body=0;
        bridge=0;
        for(int j=0;j<N;++j) {
            auto& m=head[j];
            if(coupled){if(f>0)m.excite(cavity.forces[j]);}
            else if(f!=0)m.excite(weight[j]*f);
            float y=j<4 ? m.stepBent(base*tension*bendRatios[j]):m.step();
            body+=pickup[j]*y;
            bridge+=bottom[j]*y;
        }
        if(coupled){
            cavity.moveRear();
            cavity.bridge(head);
            // Radiation from the struck membrane, detuned rear membrane
            // and vent. For a snare the rear membrane drives the contact strip.
            float gain=index==0?1.18f:index==1?.72f:.48f;
            body=body*(index==0?.78f:.87f)+gain*(cavity.far*.68f+cavity.port*.94f+cavity.near*.145f);
            bridge=bridge*.38f+(.84f*cavity.far+.095f*cavity.rearVelocity);
        }
        float wood=0;
        for(auto& m:shell) {
            if(coupled)m.excite((index==0?.37f:.44f)*f+grit*.065f*std::sqrt(48000.f/rate));
            else m.excite(f+grit*.095f*std::sqrt(48000.f/rate));
            wood+=m.step();
        }
        rasp*=stickFall; tension*=tensionFall;
        float snap=index==0?1.68f*grit+.62f*edge:(1.29f+.88f*strikePosition)*edge+(.65f+.41f*strikePosition)*grit;
        if(voicing>0.f){
            float smack=impactLow.high(impactHigh.feed(noisy));
            // Short wooden/plastic contact rather than a broadband shelf.
            snap=snap*(1.f-.26f*voicing)+voicing*(index==0?1.82f:index==1?1.39f:1.04f)*smack;
        }
        if(coupled && index==0)snap+=.77f*cavity.beaterOut;
        float level=index==0?.98f:index==1?.85f:.81f;
        return level*(body+wood+snap);
    }
};
}
