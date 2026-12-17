#include "kit.hpp"
#include "ayeditor.h"
#include "aystate_v2.h"
#include "aypreset.hpp"
#include <array>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <new>
#include <cstdlib>

extern "C" const AyTelemetryV1* ayaori_telemetry_v1(uint32_t);
namespace {
int calls=0;
#define CHECK(C) do{if(!(C)){std::fprintf(stderr,"failed at %d: %s\n",__LINE__,#C);std::exit(1);}}while(false)
}
#ifndef SANITIZED
void* operator new(std::size_t n){++calls;if(auto p=std::malloc(n))return p;throw std::bad_alloc();}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
#endif
int main(){
    using namespace forge;
    auto api=ayaori_plugin_v2(2);
    CHECK(api && !ayaori_plugin_v2(1) && !ayaori_plugin_v2(3) && !api->bind && !api->create(7999));
    auto met=ayaori_telemetry_v1(1); CHECK(met&&met->bytes==Pieces);
    auto ptr=api->create(48000);
    CHECK(ptr && api->parameter_count==Count);
    std::array<float,512> pcm{},copy{};
    std::array<AyEvent,256> events{};
    AyBlockV2 b{sizeof(b),256,0,nullptr,pcm.data(),events.data(),1,0};
    events[0]={33,AY_ON,9,1,0,38,.96f,0};
    auto go=[&](){return api->process(ptr,&b);};
    auto reset=[&](){api->reset(ptr);};
    CHECK(go()==AY_OK && std::all_of(pcm.begin(),pcm.begin()+66,[](float x){return x==0;}));
    CHECK(*std::max_element(pcm.begin(),pcm.end())>.05f);
    copy=pcm;
    uint8_t bytes[Pieces];
    CHECK(met->capture(ptr,bytes,sizeof(bytes))==Pieces && bytes[SideDrum]>100 && !bytes[BassDrum]);
    reset(); CHECK(go()==AY_OK && pcm==copy);
    reset(); b.count=2;events[1]={251,AY_PANIC,AY_GLOBAL,0,0,0,0,0};
    CHECK(go()==AY_OK && !pcm[502] && !pcm[503]);
    reset();b.count=2;events[1].frame=15;
    CHECK(go()==AY_INVALID && std::all_of(pcm.begin(),pcm.end(),[](float f){return !f;}));
    b.count=0;CHECK(go()==AY_OK && pcm[77]==0);
    float v;
    CHECK(api->set(ptr,1101,.37f)==AY_OK && api->set(ptr,1101,1.1f)!=AY_OK);
    CHECK(api->get(ptr,1101,&v)==AY_OK && v==.37f);
    ayaori::preset::Bytes blob(api->save(ptr,nullptr,0));
    CHECK(api->save(ptr,blob.data(),blob.size())==blob.size());
    CHECK(api->set(ptr,1101,.45f)==AY_OK && api->load(ptr,blob.data(),blob.size()-1)==AY_INVALID);
    CHECK(api->get(ptr,1101,&v)==AY_OK && v==.45f);
    CHECK(api->load(ptr,blob.data(),blob.size())==AY_OK);
    CHECK(api->get(ptr,1101,&v)==AY_OK && v==.37f);
    std::puts("Timing, reset, panic, invalid batches, meter, save and atomic restore OK");
    // Existing 1.0 projects stored sixteen parameters. Their values remain
    // intact, while the two coordinates and the repeat seed take defaults.
    auto modernParams=api->parameters;
    std::array<float,16> old{};
    for(int i=0;i<16;++i)old[i]=modernParams[i].initial;
    old[1]=.42f;
    std::array<uint8_t,12+16*8> raw{};
    CHECK(ay_save_params_v2(0x31464c42,modernParams,16,old.data(),raw.data(),raw.size())==raw.size());
    CHECK(api->set(ptr,1116,.84f)==AY_OK && api->set(ptr,1118,.04f)==AY_OK);
    CHECK(api->load(ptr,raw.data(),raw.size())==AY_OK);
    CHECK(api->get(ptr,1101,&v)==AY_OK && v==.42f);
    CHECK(api->get(ptr,1116,&v)==AY_OK && v==.5f);
    CHECK(api->get(ptr,1118,&v)==AY_OK && v==.5f);
    std::array<float,19> for19{};
    for(int i=0;i<19;++i)for19[i]=modernParams[i].initial;
    for19[16]=.64f;for19[18]=.32f;
    std::array<uint8_t,12+19*8> raw19{};
    CHECK(ay_save_params_v2(0x31464c42,modernParams,19,for19.data(),raw19.data(),raw19.size())==raw19.size());
    CHECK(api->set(ptr,1119,.83f)==AY_OK && api->load(ptr,raw19.data(),raw19.size())==AY_OK);
    CHECK(api->get(ptr,1116,&v)==AY_OK && v==.64f);
    CHECK(api->get(ptr,1118,&v)==AY_OK && v==.32f);
    CHECK(api->get(ptr,1119,&v)==AY_OK && v==0.f);
    CHECK(api->set(ptr,1116,.34f)==AY_OK && api->set(ptr,1117,.65f)==AY_OK && api->set(ptr,1118,.23f)==AY_OK);
    CHECK(api->save(ptr,blob.data(),blob.size())==blob.size());
    CHECK(api->set(ptr,1117,.2f)==AY_OK && api->load(ptr,blob.data(),blob.size())==AY_OK);
    CHECK(api->get(ptr,1117,&v)==AY_OK && v==.65f);
    b.count=1;events[0]={33,AY_ON,9,1,0,38,.96f,0};CHECK(go()==AY_OK);copy=pcm;
    reset();b.count=2;events[1]=events[0];
    events[0]={33,AY_PARAMETER,AY_GLOBAL,1116,0,.92f,0,0};
    CHECK(go()==AY_OK && pcm!=copy);
    CHECK(api->get(ptr,1116,&v)==AY_OK && v==.92f);
    CHECK(api->load(ptr,blob.data(),blob.size())==AY_OK);
    b.count=1;events[0]=events[1];
    CHECK(go()==AY_OK && pcm==copy);
    reset();b.count=2;events[1]=events[0];
    events[0]={33,AY_PARAMETER,AY_GLOBAL,1119,0,.94f,0,0};
    CHECK(go()==AY_OK && pcm!=copy);
    CHECK(api->get(ptr,1119,&v)==AY_OK && v==.94f);
    CHECK(api->save(ptr,blob.data(),blob.size())==blob.size());
    CHECK(api->set(ptr,1119,0.f)==AY_OK && api->load(ptr,blob.data(),blob.size())==AY_OK);
    CHECK(api->get(ptr,1119,&v)==AY_OK && v==.94f);
    std::array<float,20> oneTwo{};
    for(int i=0;i<20;++i)oneTwo[i]=modernParams[i].initial;
    oneTwo[19]=.94f;
    std::array<uint8_t,12+20*8> raw20{};
    CHECK(ay_save_params_v2(0x31464c42,modernParams,20,oneTwo.data(),raw20.data(),raw20.size())==raw20.size());
    CHECK(api->set(ptr,1120,.5f)==AY_INVALID && api->set(ptr,1120,1.f)==AY_OK);
    CHECK(api->load(ptr,raw20.data(),raw20.size())==AY_OK);
    CHECK(api->get(ptr,1119,&v)==AY_OK && v==.94f);
    CHECK(api->get(ptr,1120,&v)==AY_OK && v==0.f);
    b.count=1;events[0]={33,AY_ON,9,1,0,38,.96f,0};CHECK(go()==AY_OK);copy=pcm;
    reset();b.count=2;events[1]=events[0];events[0]={33,AY_PARAMETER,AY_GLOBAL,1120,0,1.f,0,0};
    CHECK(go()==AY_OK && pcm!=copy);
    CHECK(api->save(ptr,blob.data(),blob.size())==blob.size());
    CHECK(api->load(ptr,blob.data(),blob.size())==AY_OK);
    CHECK(api->get(ptr,1120,&v)==AY_OK && v==1.f);
    CHECK(api->set(ptr,1120,0.f)==AY_OK);
    std::array<float,21> oneThree{};
    for(int i=0;i<21;++i)oneThree[i]=modernParams[i].initial;
    oneThree[20]=1.f;
    std::array<uint8_t,12+21*8> raw21{};
    CHECK(ay_save_params_v2(0x31464c42,modernParams,21,oneThree.data(),raw21.data(),raw21.size())==raw21.size());
    CHECK(api->set(ptr,1121,.6f)==AY_OK && api->load(ptr,raw21.data(),raw21.size())==AY_OK);
    CHECK(api->get(ptr,1120,&v)==AY_OK && v==1.f);
    CHECK(api->get(ptr,1121,&v)==AY_OK && v==0.f);
    b.count=1;events[0]={33,AY_ON,9,1,0,38,.96f,0};CHECK(go()==AY_OK);copy=pcm;
    reset();b.count=2;events[1]=events[0];events[0]={33,AY_PARAMETER,AY_GLOBAL,1121,0,1.f,0,0};
    CHECK(go()==AY_OK && pcm!=copy);
    CHECK(api->save(ptr,blob.data(),blob.size())==blob.size());
    CHECK(api->load(ptr,blob.data(),blob.size())==AY_OK);
    CHECK(api->get(ptr,1121,&v)==AY_OK && v==1.f);
    CHECK(api->set(ptr,1121,0.f)==AY_OK && api->set(ptr,1120,0.f)==AY_OK);
    std::puts("Legacy migration, seeded replay, automation before a same-frame note and restore passed");
    b.count=256;
    for(int i=0;i<256;i++)events[i]={0,AY_ON,9,uint32_t(i+1),0,float(35+i%26),1,0};
    const int start=calls; reset();
    CHECK(go()==AY_OK);
    auto t=std::chrono::steady_clock::now();
    for(int i=0;i<375;++i){
        b.count=i%12==0 ? 12:0;
        CHECK(go()==AY_OK);
        for(float x:pcm)CHECK(std::isfinite(x)&&std::abs(x)<.956f);
    }
    CHECK(calls==start);
    std::printf("2 s stress: %.4fs; no intercepted C++ allocations\n",std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count());
    api->destroy(ptr);
}
