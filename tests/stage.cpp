#include "stage.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#define CHECK(C) do{if(!(C)){std::fprintf(stderr,"stage test line %d: %s\n",__LINE__,#C);std::exit(1);}}while(false)
using namespace forge;
int main(){
    auto stage=std::make_unique<StageMics>();
    for(auto rate:{8000,44100,48000,96000,192000}){
        stage->init(rate);
        auto taps=[&](int source){
            int left=-1,right=-1,room=-1;
            double power=0,cross=0,stereo=0,late=0,bleed=0;
            stage->clear();
            for(int i=0;i<rate/8;++i){
                std::array<float,Pieces> body{};
                body[source]=i==0?.64f:0.f;
                stage->capture(body);
                auto f=stage->record();
                CHECK(std::isfinite(f.overhead.left) && std::isfinite(f.room.right));
                if(left<0&&std::abs(f.overhead.left)>.001f)left=i;
                if(right<0&&std::abs(f.overhead.right)>.001f)right=i;
                if(room<0&&(std::abs(f.room.left)+std::abs(f.room.right))>.001f)room=i;
                if(i>rate*.012f)late+=f.room.left*f.room.left+f.room.right*f.room.right;
                stereo+=f.overhead.left*f.overhead.left;
                cross+=f.overhead.left*f.overhead.right;
                power+=f.overhead.right*f.overhead.right;
                bleed+=std::abs(f.bleed.right)+std::abs(f.bleed.left);
            }
            CHECK(left>rate*.003 && right>rate*.003 && room>rate*.004);
            CHECK(late>.00002&&left!=right&&stereo>.0001&&power>.0001&&std::abs(cross)<.7*std::sqrt(power*stereo));
            CHECK(bleed>.007);
            return right-left;
        };
        CHECK(taps(SideDrum)>0); // snare reaches drummer-left first
        CHECK(taps(Floor2)<0);   // far floor tom reaches drummer-right first
        stage->clear();
        for(int i=0;i<60;++i){
            stage->capture({});auto f=stage->record();
            CHECK(f.overhead.left==0&&f.room.right==0&&f.bleed.left==0);
        }
        std::printf("Stage at %d Hz: geometry delays, rack/floor stereo, wall reflections, nonzero bleed and clear OK.\n",rate);
    }
}
