#include "engine.hpp"
#include "aystate_v2.h"
#include "ayeditor.h"
#include <new>
#ifndef BLANC_VERSION
#define BLANC_VERSION "1.0.0"
#endif
namespace {
using namespace forge;
constexpr uint32_t Tag=0x31464c42;
void* create(uint32_t rate){
    if(rate<8000 || rate>192000)return nullptr;
    return new(std::nothrow) Engine(float(rate));
}
void destroy(void* ptr){delete static_cast<Engine*>(ptr);}
void reset(void* ptr){if(ptr)static_cast<Engine*>(ptr)->reset();}
int32_t get(const void* ptr,uint32_t id,float* out){
    if(!ptr || !out || id-1100>=Count)return AY_INVALID;
    *out=static_cast<const Engine*>(ptr)->values[id-1100];return AY_OK;
}
int32_t set(void* ptr,uint32_t id,float v){
    if(!ptr || id-1100>=Count || !ay_value_v2(&params[id-1100],v))return AY_INVALID;
    static_cast<Engine*>(ptr)->values[id-1100]=v;return AY_OK;
}
uint32_t save(const void* ptr,uint8_t* out,uint32_t n){
    if(!ptr)return 0;
    return ay_save_params_v2(Tag,params.data(),Count,static_cast<const Engine*>(ptr)->values.data(),out,n);
}
int32_t load(void* ptr,const uint8_t* bytes,uint32_t n){
    if(!ptr || !bytes)return AY_INVALID;
    auto& p=static_cast<Engine*>(ptr)->values;
    if(n==12+16*8 || n==12+19*8 || n==12+20*8 || n==12+21*8){
        std::array<float,Count> legacy{};
        for(int i=0;i<Count;++i)legacy[i]=params[i].initial;
        if(ay_load_params_v2(Tag,params.data(),(n-12)/8,legacy.data(),bytes,n)!=AY_OK)return AY_INVALID;
        p=legacy;
    }else if(ay_load_params_v2(Tag,params.data(),Count,p.data(),bytes,n)!=AY_OK)return AY_INVALID;
    reset(ptr);return AY_OK;
}
int32_t process(void* ptr,const AyBlockV2* b) {
    auto* kit=static_cast<Engine*>(ptr);
    if(!kit || !ay_validate_block_v2(ayaori_plugin_v2(AY_ABI_V2),b))return ay_silence_v2(b,AY_INVALID);
    uint32_t j=0;
    for(uint32_t i=0;i<b->frames;++i) {
        while(j<b->count && b->events[j].frame==i) {
            const auto& e=b->events[j++];
            switch(e.kind){
                case AY_PARAMETER: kit->values[e.id-1100]=e.value; break;
                case AY_PANIC: kit->reset();break;
                case AY_ON: kit->strike(int(e.value+.5f),e.velocity);break;
                default:break; // Note-off releases the stick, not an already ringing plate.
            }
        }
        Stereo s=kit->next();b->output[2*i]=s.l; b->output[2*i+1]=s.r;
    }
    return AY_OK;
}
uint32_t capture(const void* ptr,uint8_t* out,uint32_t n){
    if(!ptr||!out||n<Pieces)return 0;
    const auto& signal=static_cast<const Engine*>(ptr)->telemetry();
    for(int i=0;i<Pieces;i++)out[i]=uint8_t(255*signal[i]+.5f);
    return Pieces;
}
}
extern "C" AY_V2_EXPORT const AyPluginV2* ayaori_plugin_v2(uint32_t version){
    static constexpr AyPluginV2 api{
        AY_ABI_V2,sizeof(AyPluginV2),AY_INSTRUMENT_V2,AY_MIDI_V2,
        0,2,forge::Count,0,forge::ID,"Blanc Forge","Ayaori",BLANC_VERSION,forge::params.data(),
        create,destroy,reset,process,get,set,save,load,nullptr
    };
    return version==AY_ABI_V2?&api:nullptr;
}
extern "C" AY_V2_EXPORT const AyTelemetryV1* ayaori_telemetry_v1(uint32_t version) {
    static constexpr AyTelemetryV1 t{AY_EDITOR_ABI_V1,sizeof(AyTelemetryV1),forge::Pieces,0,forge::ID,capture};
    return version==AY_EDITOR_ABI_V1?&t:nullptr;
}
