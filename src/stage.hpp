#pragma once
#include "mechanics.hpp"
namespace forge {
// Distances in metres, relative to the drummer. This acoustic room is a reduced
// model, independent of the visible decoration. No convolution or recorded IR.
struct XYZ {float x,y,z;};
inline constexpr XYZ kitSite[Pieces]={
    {.00f,.53f,.52f},{-.59f,.88f,-.21f},{-.37f,1.31f,.42f},{.32f,1.23f,.40f},
    {.80f,.76f,.06f},{1.34f,.77f,.48f},{-.99f,1.54f,-.12f},{-1.10f,1.83f,.52f},
    {1.15f,1.60f,.05f},{1.67f,1.85f,.79f},{.96f,1.95f,.77f},{.32f,1.85f,.73f}
};
struct AirField {float left{},right{};};
class StageMics {
    static constexpr unsigned Size=8192, Mask=Size-1;
    struct Tap {uint16_t delay{};float gain{};};
    struct PerSource {
        std::array<float,Size> history{};
        Tap overhead[2]{},room[2][7]{},pair[2]{};
    };
    std::array<PerSource,Pieces> voices{};
    unsigned index{},ready{};
    LP ohL,ohR,roomL,roomR,bleedL,bleedR,bodyL,bodyR;
    static float distance(XYZ p,XYZ q){
        float x=p.x-q.x,y=p.y-q.y,z=p.z-q.z;
        return std::sqrt(x*x+y*y+z*z);
    }
    static Tap path(XYZ sound,XYZ mic,float micGain,float rate){
        float metres=distance(sound,mic);
        float gain=micGain/(.76f+metres);
        unsigned delay=unsigned(std::clamp(std::lround((metres-.12f)*rate/343.f),0l,long(Mask)));
        return {static_cast<uint16_t>(delay),gain};
    }
    float take(const PerSource& a,Tap t)const{
        return t.delay<ready?a.history[(index-t.delay)&Mask]*t.gain:0.f;
    }
public:
    void init(float rate){
        constexpr XYZ overhead[2]={{-.94f,2.52f,.40f},{.94f,2.52f,.37f}};
        constexpr XYZ room[2]={{-1.78f,1.45f,2.73f},{1.69f,1.51f,2.86f}};
        constexpr XYZ stereoBleed[2]={{-.56f,1.10f,.13f},{.71f,1.13f,.26f}};
        constexpr float walls[6]={-3.63f,4.14f,0.f,3.54f,-2.36f,4.22f};
        for(int p=0;p<Pieces;++p)for(int e=0;e<2;++e){
            XYZ source=kitSite[p];
            float height=std::max(.65f,overhead[e].y-source.y);
            float axis=height/distance(source,overhead[e]);
            // Actual propagation + overhead cosine directivity, not stereo pan.
            voices[p].overhead[e]=path(source,overhead[e],(p>=HiHat?1.69f:.80f)*axis,rate);
            voices[p].room[e][0]=path(source,room[e],.83f,rate);
            voices[p].pair[e]=path(source,stereoBleed[e],p<HiHat?.15f:.026f,rate);
            for(int w=0;w<6;++w){
                XYZ image=source;
                if(w<2) image.x=2*walls[w]-source.x;
                else if(w<4)image.y=2*walls[w]-source.y;
                else image.z=2*walls[w]-source.z;
                constexpr float wet[]={.59f,.53f,.43f,.62f,.72f,.55f};
                voices[p].room[e][w+1]=path(image,room[e],wet[w],rate);
            }
        }
        ohL.tune(8150,rate);ohR.tune(8060,rate);
        roomL.tune(4750,rate);roomR.tune(4660,rate);
        bleedL.tune(3050,rate);bleedR.tune(3110,rate);
        bodyL.tune(87,rate);bodyR.tune(84,rate);
        clear();
    }
    void clear(){
        ready=index=0;
        ohL.z=ohR.z=roomL.z=roomR.z=bleedL.z=bleedR.z=bodyL.z=bodyR.z=0;
    }
    void capture(const std::array<float,Pieces>& source){
        index=(index+1)&Mask;ready=std::min(Size,ready+1);
        for(int i=0;i<Pieces;++i)voices[i].history[index]=source[i];
    }
    struct Field {AirField overhead{},room{},bleed{};};
    Field record(){
        float high[2]{},space[2]{},spill[2]{};
        for(int e=0;e<2;++e)for(auto& a:voices){
            high[e]+=take(a,a.overhead[e]);spill[e]+=take(a,a.pair[e]);
            for(Tap t:a.room[e])space[e]+=take(a,t);
        }
        float left=ohL.feed(high[0]),right=ohR.feed(high[1]);
        float wetL=roomL.feed(space[0]),wetR=roomR.feed(space[1]);
        return {{.95f*left-.66f*bodyL.feed(left),.95f*right-.66f*bodyR.feed(right)},
            {wetL*.68f,wetR*.68f},{bleedL.feed(spill[0]),bleedR.feed(spill[1])}};
    }
};
}
