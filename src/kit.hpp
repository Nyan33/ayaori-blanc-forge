#pragma once
#include "ayplug_v2.h"
#include <array>
namespace forge {
inline constexpr char ID[]="org.ayaori.blanc-forge";
enum Control { Output, Kick, Snare, Toms, Hats, Plates, Tension, Damp, Beater, Wires,
               Bronze, Bloom, Human, Direct, Overheads, Room, StrikeX, StrikeY, Seed, Weight, Physical, Field, Count };
inline constexpr std::array<AyParam,Count> params={{
    {1100,0,AY_AUTOMATE,0,1,.76f,"Master","Mix",nullptr},
    {1101,0,AY_AUTOMATE,0,1,.86f,"Kick","Mix",nullptr},
    {1102,0,AY_AUTOMATE,0,1,.84f,"Snare","Mix",nullptr},
    {1103,0,AY_AUTOMATE,0,1,.8f,"Toms","Mix",nullptr},
    {1104,0,AY_AUTOMATE,0,1,.65f,"Hi-hat","Mix",nullptr},
    {1105,0,AY_AUTOMATE,0,1,.78f,"Cymbals","Mix",nullptr},
    {1106,0,AY_AUTOMATE,0,1,.50f,"Tension","Heads",nullptr},
    {1107,0,AY_AUTOMATE,0,1,.52f,"Damping","Heads",nullptr},
    {1108,0,AY_AUTOMATE,0,1,.76f,"Beater","Heads",nullptr},
    {1109,0,AY_AUTOMATE,0,1,.70f,"Snare wires","Heads",nullptr},
    {1110,0,AY_AUTOMATE,0,1,.59f,"Brightness","Metal",nullptr},
    {1111,0,AY_AUTOMATE,0,1,.56f,"Wash","Metal",nullptr},
    {1112,0,AY_AUTOMATE,0,1,.31f,"Humanize","Player",nullptr},
    {1113,0,AY_AUTOMATE,0,1,.83f,"Close","Space",nullptr},
    {1114,0,AY_AUTOMATE,0,1,.64f,"Overheads","Space",nullptr},
    {1115,0,AY_AUTOMATE,0,1,.29f,"Room","Space",nullptr},
    {1116,0,AY_AUTOMATE,0,1,.5f,"Strike X","Player",nullptr},
    {1117,0,AY_AUTOMATE,0,1,.5f,"Strike Y","Player",nullptr},
    {1118,0,AY_AUTOMATE,0,1,.5f,"Seed","Player",nullptr},
    {1119,0,AY_AUTOMATE,0,1,0.f,"Weight","Heads",nullptr},
    {1120,0,AY_DISCRETE|AY_AUTOMATE,0,1,0.f,"Model","Heads","Classic|Coupled"},
    {1121,0,AY_AUTOMATE,0,1,0.f,"Live Mics","Space",nullptr},
}};
enum Piece { BassDrum, SideDrum, Rack1, Rack2, Floor1, Floor2, HiHat, CrashL, Ride, China, CrashR, Splash, Pieces };
enum Strike { Normal, Left, Stick, Rim, Pedal, Open, Half, Edge, Bell, Grab, Bow };
struct Key { int midi; Piece piece; Strike type; const char* name; };
inline constexpr Key map[]={
    {35,BassDrum,Left,"Left pedal"},{36,BassDrum,Normal,"Kick"},
    {37,SideDrum,Stick,"Cross stick"},{38,SideDrum,Normal,"Snare"},{40,SideDrum,Rim,"Rimshot"},
    {41,Floor2,Normal,"Low floor"},{42,HiHat,Normal,"Closed hat"},{43,Floor1,Normal,"High floor"},
    {44,HiHat,Pedal,"Pedal"},{45,Rack2,Edge,"Low tom"},{46,HiHat,Open,"Open hat"},
    {47,Rack2,Normal,"Mid tom"},{48,Rack1,Edge,"High tom"},{49,CrashL,Normal,"Left crash"},
    {50,Rack1,Normal,"Top tom"},{51,Ride,Normal,"Ride bow"},{52,China,Normal,"China"},
    {53,Ride,Bell,"Ride bell"},{55,Splash,Normal,"Splash"},{57,CrashR,Normal,"Right crash"},
    {59,Ride,Edge,"Ride edge"},{60,HiHat,Half,"Half-open hat"},{61,CrashL,Grab,"Choke left"},
    {62,CrashR,Grab,"Choke right"},{63,China,Grab,"Choke China"},{64,Ride,Grab,"Choke ride"},
    {65,Splash,Grab,"Choke splash"},{66,HiHat,Grab,"Choke hats"}
};
constexpr const Key* key(int pitch) {
    for(auto& k:map) if(k.midi==pitch) return &k;
    return nullptr;
}
static_assert([]{
    for(int i=0;i<Count;++i) if(params[i].id!=1100u+i) return false;
    for(auto& k:map) if(key(k.midi)!=&k) return false;
    return true;
}());
}
