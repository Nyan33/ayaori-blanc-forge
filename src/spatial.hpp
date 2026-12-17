#pragma once
#include "mechanics.hpp"
namespace forge {
struct XY {float x{},y{};};
constexpr XY positions[]={{0,0},{.53f,0},{0,.53f},{-.53f,0},{0,-.53f},
    {.90f,0},{0,.90f},{-.90f,0},{0,-.90f}};
inline constexpr XY operator+(XY a,XY b){return {a.x+b.x,a.y+b.y};}
inline XY bound(XY a,float max=.975f){
    float size=std::hypot(a.x,a.y);
    return size<=max?a:XY{a.x*max/size,a.y*max/size};
}
// Six drums * nine head positions, plus a bell-centred strike on each cymbal.
// The existing 35–66 articulation map is not modified.
inline constexpr int headNote(int piece,int position){return 67+9*piece+position;}
inline constexpr int metalNote(int piece){return 121+piece-HiHat;}
struct StrikeKey {int piece;Strike type;XY place;bool addressed;};
inline constexpr StrikeKey address(int note){
    if(note>=67 && note<=120){int slot=note-67;return {slot/9,Normal,positions[slot%9],true};}
    if(note>=121 && note<=126)return {HiHat+note-121,Bow,{.24f,.06f},true};
    if(auto k=key(note))return {k->piece,k->type,{},false};
    return {-1,Normal,{},false};
}
inline constexpr const char* positionName(int note){
    if(note>=67 && note<=120){
        constexpr const char* names[]={"Center","Right / mid","Far / mid","Left / mid","Near / mid",
            "Right / edge","Far / edge","Left / edge","Near / edge"};
        return names[(note-67)%9];
    }
    if(note>=121&&note<=126)return "Inner bow";
    if(auto k=key(note))return k->name;
    return "Head";
}
inline int pad(int part,float x,float y,int fallback){
    if(part<0 || part>=Pieces)return fallback;
    float radius=std::hypot(x,y);
    if(part>=HiHat){
        if(part==Ride&&radius<.185f)return 53;
        if(part==Ride&&radius>.74f)return 59;
        if(radius<.49f)return metalNote(part);
        return fallback;
    }
    int dir=std::abs(x)>=std::abs(y)?(x<0?2:0):(y<0?3:1);
    return headNote(part,radius<.255f?0:radius<.715f?1+dir:5+dir);
}
// Reduced membrane shape J_m(k r), truncated when convergence is well within
// the float output precision. All axes are normalized to a circular head.
// Evaluated on note-on only. The series uses doubles for cancellation near
// higher nodal circles; largest supported argument is under 12.
inline float j(unsigned m,float x) {
    double half=.5*x,t=1.;
    for(unsigned n=1;n<=m;++n)t*=half/n;
    double sum=t,b=-half*half;
    for(unsigned n=1;n<=26;++n){
        t*=b/(n*(n+m));sum+=t;
        if(std::abs(t)<1.e-14) break;
    }
    return float(sum);
}
struct Form {int m;float root,ratio,weight;};
inline constexpr Form forms[]={
    {0,2.4048256f,1.f,1.f},{0,2.4048256f,1.58f,.39f}, // coupled cavity pair
    {1,3.831706f,1.5933f,.62f},{2,5.135622f,2.1355f,.54f},{0,5.520078f,2.2954f,.36f},
    {3,6.380162f,2.653f,.50f},{1,7.015587f,2.9173f,.45f},{4,7.588342f,3.1555f,.37f},
    {2,8.417244f,3.5f,.37f},{0,8.653728f,3.5985f,.31f},{3,9.761024f,4.059f,.31f},
    {1,10.173468f,4.2304f,.33f},{4,11.064709f,4.6011f,.26f},{2,11.619841f,4.8319f,.24f},
    {0,11.791534f,4.9033f,.24f}
};
constexpr int HeadModes=[]{int n=0;for(auto f:forms)n+=f.m?2:1;return n;}();
inline float radial(Form f,float r){
    constexpr float max[]={1,.581865f,.486499f,.434394f,.39965f};
    return j(unsigned(f.m),f.root*r)/max[f.m];
}
inline float shape(Form f,XY p,float phase,int companion){
    float r=std::hypot(p.x,p.y);
    float v=radial(f,r);
    if(!f.m)return v;
    float angle=f.m*(std::atan2(p.y,p.x)-phase);
    return (companion?std::sin(angle):std::cos(angle))*v;
}
inline uint32_t mixBits(uint32_t x){
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
inline float signedUnit(uint32_t x){return float(mixBits(x)>>8)*(1.f/8388608)-1.f;}
struct StrikeInfo {XY xy;float force=1.f,hard=1.f;};
inline StrikeInfo player(XY base,float variation,float seed,unsigned piece,uint32_t serial) {
    const uint32_t userSeed=uint32_t(seed*16777216.f);
    const uint32_t k=mixBits(userSeed^(0x85ebca6bu*(piece+1))^(0x9e3779b9u*serial));
    float spread=variation*(piece==BassDrum?.062f:.136f);
    return {bound(base+XY{spread*signedUnit(k^11u),spread*signedUnit(k^71u)}),
        1.f+.046f*variation*signedUnit(k^117u),1.f+.13f*variation*signedUnit(k^539u)};
}
inline StrikeInfo performance(StrikeKey k,float human,float seed,float x,float y,uint32_t n){
    XY p=k.place;
    const bool bass=k.piece==BassDrum,metal=k.piece>=HiHat;
    if(!k.addressed){
        if(metal) p=k.type==Bell?XY{.10f,.02f}:k.piece==Ride&&k.type==Normal?XY{.43f,.16f}:XY{.72f,.24f};
        else if(bass)p={k.type==Left?-.14f:.13f,.06f};
        else p=k.type==Stick?XY{.76f,-.41f}:k.type==Rim?XY{.70f,.47f}:k.type==Edge?XY{.52f,-.36f}:XY{.14f,-.18f};
        p=p+XY{x,y}; // authored MIDI position. Coordinate hits are explicit.
    }
    return player(bound(p),human,seed,unsigned(k.piece),n);
}
}
