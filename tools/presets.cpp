// Offline utility only. Preset state is always serialized by the actual ABI2 processor.
#include "kit.hpp"
#include "aypreset.hpp"
#include <filesystem>
#include <fstream>
#include <cstdio>
#include <set>
#include <array>
#include <algorithm>
#include <cmath>

using namespace forge;
using namespace ayaori::preset;
struct PatchData { const char* name; int values[Count]; };
constexpr PatchData patches[]={
// M  BD SN TM HH CY   T  D  B  W   Br Wa Hu Cl Ov Rm
{"01 Cold Forge",   {76,86,84,80,65,78,  50,52,76,70,  59,56,31,83,64,29,50,50,50}},
{"02 Guillotine",   {74,96,89,85,56,69,  63,79,98,63,  70,38,19,98,48,13,50,50,50}},
{"03 Powder Snow",  {80,81,75,78,67,83,  43,44,55,89,  37,64,43,75,73,45,50,50,50}},
{"04 Deep Freeze",  {73,94,83,91,61,73,  20,37,62,47,  44,70,32,86,59,39,50,50,50}},
{"05 Whiteout",     {75,83,96,80,59,77,  73,56,82,94,  76,60,37,81,70,25,50,50,50}},
{"06 Dead Room",    {78,89,79,87,71,77,  39,90,75,65,  55,34,27,98,42, 0}},
{"07 Iron Pressure",{61,91,84,82,59,72,  53,57,85,77,  52,44,31,89,59,21,50,50,50,94}},
{"08 Foundry Live", {61,91,84,82,59,72,  53,57,85,77,  52,44,31,89,59,21,50,50,50,94,100}},
{"09 Impact Room",  {67,96,98,93,53,67,  59,53,58,77,  50,57,38,86,57,46,50,50,50,46,100,100}}
};
int main(int argc,char** argv){
    if(argc!=3)return 1;
    auto api=ayaori_plugin_v2(2);
    auto kit=api->create(48000);
    if(!kit)return 2;
    std::filesystem::path dir=argv[2];
    bool write=std::string(argv[1])=="--write";
    if(write)std::filesystem::create_directories(dir);
    std::set<std::array<float,512>> different;
    for(const auto& patch:patches){
        for(int i=0;i<Count;i++)
            if(api->set(kit,params[i].id,patch.values[i]/100.f)!=AY_OK)return 3;
        Bytes state(api->save(kit,nullptr,0));
        if(api->save(kit,state.data(),state.size())!=state.size())return 4;
        auto raw=encode(ID,state);
        auto file=dir/(std::string(patch.name)+".aypreset");
        if(write){
            std::ofstream out(file,std::ios::binary);
            if(!out.write((char*)raw.data(),raw.size()))return 5;
        }
        std::ifstream in(file,std::ios::binary);
        Bytes data(std::istreambuf_iterator<char>{in},{});
        if(data!=raw)return 6;
        auto preset=decode(data,ID);
        if(api->load(kit,preset.state.data(),preset.state.size())!=AY_OK)return 7;
        std::array<float,512> sound{};
        AyEvent hit{0,AY_ON,9,1,0,36,.94f,0};
        AyBlockV2 block{sizeof(block),256,0,nullptr,sound.data(),&hit,1,0};
        if(api->process(kit,&block)!=AY_OK)return 8;
        if(!std::all_of(sound.begin(),sound.end(),[](float v){return std::isfinite(v) && std::abs(v)<1.f;}))return 9;
        if(*std::max_element(sound.begin(),sound.end())<=.0001f || !different.insert(sound).second)return 10;
        std::printf("%s: AYP3 and audible PCM verified\n",patch.name);
    }
    api->destroy(kit);
}
