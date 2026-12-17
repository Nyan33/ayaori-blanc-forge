#include "metal.hpp"
#include <cstdio>
using namespace forge;
int main(){
    Values p{};
    for(int i=0;i<Count;i++)p[i]=params[i].initial;
    for(int pitch:{42,44,46,49,51,52,53,55,57,59,60}){
        auto k=key(pitch);
        Plate a{};a.init(48000,k->piece-HiHat);a.strike(k->type,.95f,p);
        Plate b=a;
        double power=0,tail=0,grab=0;
        for(int i=0;i<48000;i++){
            if(i==4500)b.grip();
            float s=a.next(),t=b.next();
            if(i<4500){ if(s!=t)return 2; power+=s*s; }
            if(i>=10000){tail+=s*s;grab+=t*t;}
        }
        std::printf("MIDI %2d: early %.3f late %.4f choked %.7f\n",pitch,power,tail,grab);
        if(!std::isfinite(power+tail+grab)||power<.01||grab>1.e-4)return 1;
    }
}
