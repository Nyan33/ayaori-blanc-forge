#pragma once
#include "spatial.hpp"
#include "ayeditor.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#define CHECK(C) do{if(!(C)){std::fprintf(stderr,"failed at %d: %s\n",__LINE__,#C);std::exit(1);}}while(false)
struct Test {
    const AyPluginV2* api;
    void* kit;
    int hits{},note{},gestures{},ends{},cancels{};
    float velocity{};
    static int32_t read(void* p,uint32_t id,float* out){
        auto t=static_cast<Test*>(p);
        return t->api->get(t->kit,id,out)==AY_OK;
    }
    static int32_t edit(void* p,uint32_t mode,uint32_t id,float value){
        auto t=static_cast<Test*>(p);
        t->gestures+=mode==AY_EDIT_BEGIN;t->ends+=mode==AY_EDIT_END;t->cancels+=mode==AY_EDIT_CANCEL;
        return t->api->set(t->kit,id,value)==AY_OK;
    }
    static int32_t preview(void* p,uint32_t voice,uint32_t midi,float vel){
        auto t=static_cast<Test*>(p);
        if(vel==0)return 1;
        t->hits++;t->note=int(midi);t->velocity=vel;
        AyEvent e{0,AY_ON,9,voice,0,float(midi),vel,0}; float pcm[512]{};
        AyBlockV2 b{sizeof(b),256,0,nullptr,pcm,&e,1,0};
        CHECK(t->api->process(t->kit,&b)==AY_OK);
        if(forge::address(midi).type!=forge::Grab) {
            CHECK(std::any_of(pcm,pcm+512,[](float x){return std::abs(x)>.0001f;}));
        }
        return 1;
    }
    static uint32_t meter(void*,uint8_t*,uint32_t){return 0;}
};
