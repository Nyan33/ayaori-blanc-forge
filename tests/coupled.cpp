#include "engine.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#define CHECK(C) do{if(!(C)){std::fprintf(stderr,"coupled test line %d: %s\n",__LINE__,#C);std::exit(1);}}while(false)
using namespace forge;
int main(){
    Mode a{},b{};
    a.x=1;auto total=a.y+b.y;
    reciprocal(a,b,.12f);
    CHECK(a.y<0 && b.y>0 && a.y+b.y==total);
    TipMass rest{},moving{};
    rest.begin(48000,.85f,.0024f,.82f,1.f);moving=rest;
    float sumRest=0,sumMoving=0;
    for(int n=0;n<640;++n){
        sumRest+=rest.step(0);
        sumMoving+=moving.step(.28f);
    }
    CHECK(sumRest>sumMoving && sumMoving>.04f && !rest.life && !moving.life && rest.rebound>0);
    int alive=0;
    for(int rate:{8000,44100,48000,96000,192000}){
        auto k=std::make_unique<Engine>(float(rate));
        k->values[Physical]=1.f;
        k->values[Human]=0.f;
        float limit=0;
        for(int p=0;p<4;++p){
            int note=std::array{36,38,41,46}[p];k->strike(note,.92f);
            for(int j=0;j<rate*.25f;++j){
                auto v=k->next();
                CHECK(std::isfinite(v.l)&&std::isfinite(v.r));
                limit=std::max({std::abs(v.l),std::abs(v.r),limit});
            }
        }
        CHECK(limit<=.955f&&limit>.06f);
        CHECK(k->telemetry()[HiHat]>=0.f);
        k->reset();k->strike(46,.95f);
        auto tail=[&](int pedal,bool plain){
            double e=0;k->reset();k->strike(46,.94f);
            for(int j=0;j<rate*.40f;++j){
                if(j==rate/12&&!plain)k->strike(pedal,.88f);
                auto v=k->next();
                if(j>rate*.22f)e+=v.l*v.l+v.r*v.r;
            }
            return e;
        };
        double open=tail(44,true), closed=tail(44,false), muted=tail(66,false);
        CHECK(open>8*closed && open>30*muted && open>.0001);
        alive++;
    }
    std::printf("Reciprocal transfer, moving-head reduction of contact impulse, dual plate/pedal choke and bounded output tested at %d rates.\n",alive);
}
