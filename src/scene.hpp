#pragma once
#include "kit.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace forge::scene {
constexpr float pi=3.1415926536f;
struct V {
    float x{},y{},z{};
    V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
    V operator*(float f)const{return {x*f,y*f,z*f};}
    float dot(V b)const{return x*b.x+y*b.y+z*b.z;}
    V cross(V b)const{return {y*b.z-b.y*z,z*b.x-x*b.z,x*b.y-y*b.x};}
    float length()const{return std::sqrt(dot(*this));}
    V unit()const{return *this*(1.f/std::max(1.e-7f,length()));}
};
struct Frame {
    V base,x,y,z;
    Frame(V p,V axis):base(p),y(axis.unit()) {
        x=y.cross(std::abs(y.z)>.94f?V{0,-1,0}:V{0,0,1}).unit();
        z=x.cross(y);
    }
    V radial(float a)const{return x*std::cos(a)+z*std::sin(a);}
    V at(float r,float h,float a)const{return base+y*h+radial(a)*r;}
};
enum Finish { Chrome, Blue, Pearl, Rubber, Head, KickHead, Bronze, Black, Glass, Brushed, Badge };
struct Vertex { V v,n;float u,w; };
struct Face { int a,b,c; };
struct Surface {
    int first,last,piece;
    Finish finish;
};
struct Mesh {
    int owner{-1};
    std::array<float,Pieces> strikeRadius{};
    std::vector<Vertex> vertices;
    std::vector<Face> faces;
    std::vector<Surface> surfaces;
    // Revolve a straight, conic or flat segment. Normals point outwards for
    // bottom-to-top walls and upwards for outer-to-inner rings.
    void ring(const Frame& f,float r0,float h0,float r1,float h1,Finish mat,int count=48) {
        int begin=int(vertices.size()),first=int(faces.size());
        for(int i=0;i<count;++i) {
            float a=i*2*pi/count;
            auto dir=f.radial(a);
            auto n=(dir*(h1-h0)+f.y*(r0-r1)).unit();
            vertices.push_back({f.base+f.y*h0+dir*r0,n,r0*std::cos(a),r0*std::sin(a)});
            vertices.push_back({f.base+f.y*h1+dir*r1,n,r1*std::cos(a),r1*std::sin(a)});
            int lo=begin+i*2,hi=begin+((i+1)%count)*2;
            if(r0>0)faces.push_back({lo,lo+1,hi});
            if(r1>0)faces.push_back({hi,lo+1,hi+1});
        }
        surfaces.push_back({first,int(faces.size()),owner,mat});
    }
    void rod(V a,V b,float rad,Finish mat,int count=8) {
        Frame f(a,b-a);float d=(a-b).length();
        ring(f,rad,0,rad,d,mat,count);
        ring(f,rad,d,0,d,mat,count);
    }
    void band(const Frame& f,float r,float a,float b,float bevel,Finish mat,int count=48){
        ring(f,r-bevel,a,r,a+bevel,mat,count);
        ring(f,r,a+bevel,r,b-bevel,mat,count);
        ring(f,r,b-bevel,r-bevel,b,mat,count);
    }
    void support(V p,float footprint) {
        V floor{p.x,0,p.z};
        rod(floor+V{0,.17f,0},p,.031f,Chrome,10);
        rod(floor+V{0,.4f,0},floor+V{0,p.y*.52f,0},.046f,Chrome);
        rod(floor+V{0,p.y*.52f,0},floor+V{0,p.y*.52f+.12f,0},.064f,Black);
        for(int i=0;i<3;i++){
            float a=i*2*pi/3+.21f;
            V d{std::cos(a)*footprint,0,std::sin(a)*footprint};
            rod(floor+V{0,.69f,0},floor+d+V{0,.046f,0},.037f,Chrome);
            rod(floor+V{0,.21f,0},floor+d*.68f+V{0,.245f,0},.025f,Brushed);
            rod(floor+d,floor+d+V{0,.11f,0},.07f,Rubber);
        }
    }
    void barrel(int id,V p,V up,float radius,float len) {
        owner=id;Frame f(p,up);strikeRadius[id]=radius-.026f;
        const bool bass=id==BassDrum, snare=id==SideDrum;
        const int lug=bass?10:8;
        float half=.5f*len;
        band(f,radius,-half,half,.035f,snare?Brushed:Blue,64);
        band(f,radius+.007f,half*.44f,half*.62f,.008f,Pearl,64);
        band(f,radius+.008f,-half*.69f,-half*.63f,.004f,Chrome,64);
        for(int s:{-1,1}){
            float h=s*half;
            band(f,radius+.047f,h-.063f,h+.063f,.016f,Chrome,64);
            ring(f,radius+.031f,h+.063f,radius-.026f,h+.063f,Brushed,64);
            ring(f,radius-.026f,h+.063f,radius-.026f,h,Black,64);
            ring(f,radius-.026f,h,0,h,(bass && s>0)?KickHead:Head,64);
            for(int i=0;i<lug;++i) {
                float a=(i+.5f)*2*pi/lug;
                V q=f.at(radius+.058f,h,a);
                rod(q-f.y*.073f,q+f.y*.073f,.046f,Chrome,6);
                V holder=f.at(radius+.05f,h*.52f,a);
                rod(f.at(radius-.027f,h*.52f,a),holder+f.radial(a)*.045f,.058f,Chrome);
                rod(holder,q,.017f,Brushed,6);
            }
        }
        if(bass) {
            for(int s:{-1,1}){
                V foot{1.37f*s,0,1.24f};rod({s*.91f,.92f,1.08f},foot,.054f,Chrome);
                rod(foot,foot+V{0,.14f,0},.085f,Rubber);
                V arm{s*.24f,2.38f,.06f};
                rod(arm,arm+V{.51f*s,.48f,0},.06f,Chrome);
                V pedal{.14f*s,.072f,-.41f};
                rod(pedal,pedal+V{.05f*s,.022f,-.64f},.097f,Brushed);
                rod(pedal,pedal+V{0,1.13f,-.07f},.023f,Chrome);
                rod(pedal+V{0,1.13f,-.11f},pedal+V{0,1.13f,.12f},.09f,Rubber);
            }
        } else if(id==SideDrum)support(p-V{0,.16f,0},.55f);
        else if(id==Floor1||id==Floor2){
            for(int i=0;i<3;i++){
                float a=i*2*pi/3+.30f;
                V side=f.at(radius+.04f,0,a);
                V foot=side+f.radial(a)*.19f;foot.y=0;
                rod(foot,side,.033f,Chrome);
                rod(foot,foot+V{0,.13f,0},.065f,Rubber);
            }
        }
    }
    void cymbal(int id,V p,V up,float radius) {
        owner=id;Frame f(p,up);strikeRadius[id]=radius;
        if(id==Splash) {
            rod({0,2.4f,1.04f},{0,3.54f,1.04f},.036f,Chrome);
            rod({0,3.54f,1.04f},p,.029f,Chrome);
        } else if(id==Ride || id==CrashR) {
            V anchor=id==Ride?V{-2.88f,2.80f,-1.89f}:V{-1.85f,3.16f,1.57f};
            support(anchor,.79f);
            V start=anchor-(p-anchor)*.32f;
            rod(start,p,.031f,Chrome);
            rod(start,start+(p-anchor)*.11f,.064f,Rubber);
        } else support(p,.74f);
        for(int pass=0;pass<(id==HiHat?2:1);++pass) {
            float r=radius;
            Frame g(pass?p-V{0,.065f,0}:p,pass?up*-1.f:up);
            float lip=id==China?.115f:0;
            ring(g,r,lip-.012f,r,lip,Bronze,80);
            ring(g,r,lip,.86f*r,.018f*r,Bronze,80);
            ring(g,.86f*r,.018f*r,.52f*r,.062f*r,Bronze,80);
            ring(g,.52f*r,.062f*r,.24f*r,.102f*r,Bronze,80);
            ring(g,.24f*r,.102f*r,.165f*r,.187f*r,Bronze,64);
            ring(g,.165f*r,.187f*r,.095f*r,.217f*r,Bronze,64);
            ring(g,.095f*r,.217f*r,0,.219f*r,Bronze,64);
        }
        V top=f.base+f.y*(.22f*radius);
        rod(p,top+f.y*.035f,.055f,Chrome);
        rod(top,top+f.y*.082f,.089f,Rubber,16);
        rod(top+f.y*.082f,top+f.y*.13f,.054f,Chrome,12);
        rod(top+f.y*.109f-f.x*.095f,top+f.y*.11f+f.x*.095f,.023f,Chrome);
    }
    Mesh(){
        barrel(BassDrum,{0,1.26f,.58f},{0,0,1},1.20f,1.76f);
        barrel(SideDrum,{1.68f,1.67f,-.75f},{-.08f,1,.04f},.77f,.60f);
        barrel(Rack1,{.83f,2.82f,.19f},{-.24f,1,-.28f},.62f,.90f);
        barrel(Rack2,{-.79f,2.73f,.12f},{.21f,1,-.25f},.72f,1.02f);
        barrel(Floor1,{-1.97f,1.43f,-.78f},{.04f,1,0},.82f,1.38f);
        barrel(Floor2,{-3.55f,1.28f,.16f},{.04f,1,0},.91f,1.51f);
        cymbal(HiHat,{3.03f,2.15f,-.22f},{-.13f,1,-.02f},.84f);
        cymbal(CrashL,{2.52f,3.98f,.95f},{-.31f,1,-.12f},1.13f);
        cymbal(Ride,{-2.48f,3.04f,-.94f},{.28f,1,.13f},1.16f);
        cymbal(China,{-4.43f,3.29f,-.12f},{.44f,1,.15f},1.04f);
        cymbal(CrashR,{-1.72f,4.12f,.88f},{.16f,1,-.106f},1.16f);
        cymbal(Splash,{.52f,3.88f,1.0f},{-.06f,1,-.19f},.62f);
    }
};
}
