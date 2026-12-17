#include "engine.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#define CHECK(C) do{if(!(C)){std::fprintf(stderr,"position failure line %d: %s\n",__LINE__,#C);std::exit(1);}}while(false)
using namespace forge;
constexpr int frames=16000;
using Clip=std::array<float,frames>;
float rms(const Clip& x){double e=0;for(float v:x)e+=v*v;return float(std::sqrt(e/x.size()));}
double decorrelation(const Clip& a,const Clip& b){
    double p=0,aa=0,bb=0;
    for(int i=0;i<frames;i++){p+=double(a[i])*b[i];aa+=double(a[i])*a[i];bb+=double(b[i])*b[i];}
    return 1-p/std::sqrt(aa*bb);
}
int main(){
    for(auto f:forms){
        CHECK(std::abs(radial(f,1.f))<3.e-6f);
        if(f.m)CHECK(radial(f,0)==0);
    }
    CHECK(radial(forms[0],0)==1.f && radial(forms[0],.9f)<.16f);
    CHECK(shape(forms[2],{.53f,0},0,0)>0 && shape(forms[2],{-.53f,0},0,0)<0);
    for(int piece=0;piece<6;++piece){
        for(int i=0;i<9;++i){
            auto place=positions[i];
            int note=headNote(piece,i);
            CHECK(note==pad(piece,place.x,place.y,36));
            auto a=address(note);CHECK(a.piece==piece && a.addressed && a.place.x==place.x && a.place.y==place.y);
        }
    }
    for(int number=35;number<=126;++number){
        uint32_t piece=address(number).piece;
        if(piece>=Pieces)continue;
        for(uint32_t n=1;n<80;++n){
            auto k=address(number);
            auto plain=performance(k,0.f,.5f,0,0,n),v=performance(k,.31f,.5f,0,0,n);
            CHECK(std::hypot(v.xy.x,v.xy.y)<=.976f);
            CHECK(std::hypot(plain.xy.x-v.xy.x,plain.xy.y-v.xy.y)<.061f);
            CHECK(std::abs(v.force-1)<.015f && std::abs(v.hard-1)<.041f);
        }
    }
    auto e=std::make_unique<Engine>(48000);
    e->values[Human]=0;
    auto hit=[&](int note,bool reset=true){
        if(reset)e->reset();
        e->strike(note,.84f);
        Clip a{};for(auto& x:a){auto v=e->next();x=.5f*(v.l+v.r);CHECK(std::isfinite(x));}
        return a;
    };
    for(int i=0;i<6;++i){
        auto center=hit(headNote(i,0)),right=hit(headNote(i,1)),left=hit(headNote(i,3)),edge=hit(headNote(i,5));
        double outside=decorrelation(center,edge),opposites=decorrelation(right,left);
        std::printf("Head %d: center/edge %.4f, opposite mid-radius %.4f, rms %.4f/%.4f\n",i,outside,opposites,rms(center),rms(edge));
        CHECK(outside>.09 && opposites>.023 && rms(edge)>.002f);
        CHECK(hit(headNote(i,1))==right);
    }
    auto first=hit(38);e->values[StrikeX]=.73f;CHECK(decorrelation(hit(38),first)>.025);
    e->values[StrikeX]=.5f;e->values[StrikeY]=.88f;CHECK(decorrelation(hit(38),first)>.025);
    e->values[StrikeY]=.5f;
    for(int piece=HiHat;piece<Pieces;++piece){
        auto near=hit(metalNote(piece)), normal=hit(std::array{42,49,51,52,57,55}[piece-HiHat]);
        CHECK(decorrelation(near,normal)>.12);
    }
    auto repeated=[&](){
        e->reset();
        Clip a=hit(38,false);
        for(int j=0;j<320000;j++)e->next(); // fully quiet; strike index must only reset on transport reset
        return std::pair{a,hit(38,false)};
    };
    CHECK(repeated().first==repeated().second); // fixed strike and fixed micro-noise seeds
    e->values[Human]=.31f;
    auto human=repeated(); auto reference=repeated();
    CHECK(human.first!=human.second && human==reference);
    double variation=decorrelation(human.first,human.second);
    double level=20*std::log10(rms(human.second)/rms(human.first));
    std::printf("Default repeat: decorrelation %.6f, level %+0.3f dB\n",variation,level);
    CHECK(variation>.000003 && variation<.09 && std::abs(level)<1.5);
    e->values[Seed]=.66f;CHECK(repeated()!=human);
}
