#pragma once
#include "room.hpp"
#include "spatial.hpp"
#include <cstdint>

namespace forge::scene {
struct Camera {
    float yaw=.15f,alt=.36f,zoom=1.f;
};
struct Raster {
    Mesh mesh;
    Room room;
    std::vector<uint32_t> frame;
    std::vector<V> projected;
    std::vector<float> depth;
    std::vector<signed char> owner;
    struct Location {int8_t x{},y{};bool valid{};};
    std::vector<Location> locations;
    int width{},height{};
    int noteAt(int x,int y,int fallback)const{
        int part=hit(x,y);
        if(part<0)return fallback;
        auto at=locations[y*width+x];
        return at.valid?pad(part,at.x/127.f,at.y/127.f,fallback):fallback;
    }
    int noteAt(float x,float y,int fallback)const{
        return noteAt(int(x*width),int(y*height),fallback);
    }
    int hit(int x,int y)const {
        return x<0||y<0||x>=width||y>=height?-1:int(owner[y*width+x]);
    }
    static float soft(float d){return 1.f/(1.f+d*d);}
    static float sq(float f){return f*f;}
    static uint32_t rgb(unsigned r,unsigned g,unsigned b){
        return 0xff000000u|((r&255u)<<16)|((g&255u)<<8)|(b&255u);
    }
    static uint32_t color(V p){
        auto channel=[](float f){ return int(std::clamp(f,.0f,255.f));};
        return rgb(channel(p.x),channel(p.y),channel(p.z));
    }
    static V sun(V n,V eye,Finish mat,V pos,float u,float w){
        if(n.dot(eye)<0)n=n*-1.f;
        V reflection=n*(2.f*n.dot(eye))-eye;
        const float k=std::max(0.f,n.dot(warmKey));
        const float f=std::max(0.f,n.dot(coolFill));
        const float diff=.59f+.38f*k+.12f*f;
        const float side=reflection.x+.25f*reflection.y;
        V lamp={255,220,176},sky={170,201,239};
        V refA=reflection-coolFill;float rim=1.f/(1.f+refA.dot(refA)/.0361f);
        V refB=reflection-warmKey;float silk=1.f/(1.f+refB.dot(refB)/.1089f);
        // Long, diffused warm panel reflected in the upright shell and
        // narrow cooler strip off camera. Soft faces do not mirror the HDR.
        float warmStrip=lobe(side+.64f,.21f)*lobe(reflection.y-.43f,.65f);
        V refC=reflection-V{-.19f,.89f,.40f};float warmPanel=1.f/(1.f+refC.dot(refC)/.16f);
        float bounce=lobe(reflection.y+.78f,.29f);
        V hard=lamp*(silk*.61f+warmStrip*.57f+warmPanel*.35f+bounce*.08f)+sky*(.55f*rim);
        float fresnel=sq(1.f-std::abs(n.dot(eye)));
        float surface=.67f+.33f*smooth(0.f,1.f,pos.y+.17f);
        auto r=std::sqrt(u*u+w*w);
        switch(mat) {
        case Bronze: {
            // Machining grooves and an anisotropic strip reflection. The bell
            // retains dark reds and the reflection rolls to warm champagne.
            float a=u/(r+.0001f), b=w/(r+.0001f);
            float spec=soft(4.f*(a*.72f+b*.55f+eye.x*.56f))+
                       .65f*soft(6.f*(a*.49f-b*.92f+eye.y*.20f));
            float grain=.93f+.032f*std::cos(r*254.f)+.023f*std::sin(r*132.f);
            float centre=std::clamp((r-.071f)*4.5f,.48f,1.f);
            return (V{148,102,57}*diff+V{143,124,91}*(spec*(.44f+.34f*k))
                +lamp*(.19f*silk+.12f*warmPanel)+sky*(.12f*fresnel+.13f*rim))*grain*centre;
        }
        case Chrome:case Brushed:
            return (V{36,45,51}*(.69f+.73f*diff)+hard*(mat==Chrome?1.13f:.60f)
                +sky*(.24f*fresnel)+lamp*(.11f*lobe(reflection.y,.17f)))*surface;
        case Blue: {
            float ramp=.5f+.5f*std::cos(pos.y*5.2f+.30f*n.x);
            return (V{18,51,83}*(.70f*diff)+V{69,133,179}*(diff*(.30f+.63f*ramp))+
              hard*.37f+sky*(.23f*fresnel)+lamp*(.087f*lobe(side,.36f)))*surface;
        }
        case Pearl: return V{169,181,189}*diff+hard*.30f;
        case Head: {
            float mottling=.968f+.022f*std::cos(u*39.f+w*45.f)*std::sin(w*33.f);
            return (V{189,201,198}*(diff*(1.09f-.20f*r))+lamp*(.091f*silk)+sky*(.14f*rim))*mottling;
        }
        case KickHead: {
            // A snowflake forged from six geometric axe blades. Applied in
            // object space, so the emblem travels with the head as it turns.
            V color=V{10,21,34}*(1.38f-r*.37f)+lamp*(.055f*warmStrip)+sky*(.102f*soft(3*u+2*w));
            if(std::hypot(u-.61f,w-.53f)<.178f) return V{4,8,14};
            if(std::abs(std::hypot(u-.61f,w-.53f)-.185f)<.012f) return V{116,149,178};
            if(std::abs(r-1.08f)<.008f)return V{99,151,204};
            float v=std::abs(w),x=std::abs(u);
            if(x>v*.57735f){float q=.5f*v+.866025f*x;x=std::abs(.5f*x-.866025f*v);v=q;}
            if((x<.045f && v>.12f && v<.66f) || (std::abs(v-.31f-x)<.048f&&x<.159f)
              ||(v>.49f&&v<.73f&&x<.65f*(.73f-v)))return V{216,240,255};
            if(std::abs(r-.085f)<.019f || std::abs(r-.831f)<.005f)return V{88,188,253};
            return color;
        }
        default: {
            float texture=.91f+.058f*std::cos(pos.y*181.f+pos.x*95.f)*std::sin(pos.z*121.f);
            return (V{20,23,26}*(.76f+.59f*k+.16f*f) + hard*(mat==Rubber?.055f:.14f)
                    +sky*(fresnel*(mat==Rubber?.07f:.13f)))*texture;
        }
        }
    }
    void render(int W,int H,Camera cam) {
        width=W; height=H; frame.resize(W*H);
        depth.assign(W*H,-100.f);owner.assign(W*H,-1);locations.assign(W*H,{});
        projected.resize(mesh.vertices.size());
        float cy=std::cos(cam.yaw),sy=std::sin(cam.yaw),ca=std::cos(cam.alt),sa=std::sin(cam.alt);
        V eye{sy*ca,sa,cy*ca},right{cy,0,-sy},up=eye.cross(right),center{-.43f,2.05f,.15f};
        float scale=cam.zoom*std::min(float(W)/11.15f,float(H)/5.88f);
        auto project=[&](V v){
            V t=v-center;
            float z=t.dot(eye),k=scale*17.f/(17.f-z);
            return V{W*.5f+k*t.dot(right),H*.50f-k*t.dot(up),z};
        };
        for(int i=0;i<int(mesh.vertices.size());++i)projected[i]=project(mesh.vertices[i].v);
        // Fit any azimuth before applying deliberate zoom. At the default
        // angle keep the base and upper crown inside the instrument aperture.
        float fit=1.f;
        for(auto v:projected){
            fit=std::min(fit,std::min(cam.zoom*W*.475f/(std::abs(v.x-W*.5f)+.001f),
                                      cam.zoom*H*.466f/(std::abs(v.y-H*.5f)+.001f)));
        }
        if(fit<1.f){
            scale*=fit;
            for(int i=0;i<int(mesh.vertices.size());++i)projected[i]=project(mesh.vertices[i].v);
        }
        room.shadow.build(mesh);
        V lens=center+eye*17.f;
        // A 2x2 background grid is ample for the wide diffuse environment.
        // Shade each Kit triangle at full raster resolution, including hit-test.
        for(int y=0;y<H;y+=2)for(int x=0;x<W;x+=2){
            float u=(x+1.f-.50f*W)/scale,v=(y+1.f-.5f*H)/scale;
            V direction=right*(u/17.f)-up*(v/17.f)-eye;
            float distance;
            V c=room.pixel(lens,direction,distance,center,eye,scale);
            float falloff=1.f-.17f*smooth(.085f,.64f,sq((x-W*.5f)/W)+sq((y-H*.5f)/H));
            const uint32_t bg=color(c*falloff);
            for(int j=y;j<std::min(H,y+2);++j)for(int i=x;i<std::min(W,x+2);++i){
                frame[j*W+i]=bg;depth[j*W+i]=distance;
            }
        }
        for(const auto& s:mesh.surfaces)for(int i=s.first;i<s.last;++i){
            auto face=mesh.faces[i];
            V a=projected[face.a],b=projected[face.b],c=projected[face.c];
            int xlo=std::max(0,int(std::min({a.x,b.x,c.x}))),xhi=std::min(W-1,int(std::max({a.x,b.x,c.x})));
            int ylo=std::max(0,int(std::min({a.y,b.y,c.y}))),yhi=std::min(H-1,int(std::max({a.y,b.y,c.y})));
            V ab=b-a,ac=c-a;
            float det=ab.x*ac.y-ab.y*ac.x;
            if(std::abs(det)<.001f)continue;
            bool contact=s.piece>=0 && (s.finish==Head||s.finish==KickHead||s.finish==Bronze);
            float ma=1.f/(17.f-a.z),mb=1.f/(17.f-b.z),mc=1.f/(17.f-c.z);
            const auto &p=mesh.vertices[face.a],&q=mesh.vertices[face.b],&r=mesh.vertices[face.c];
            for(int y=ylo;y<=yhi;++y){
                uint32_t* line=frame.data()+y*W;
                for(int x=xlo;x<=xhi;++x) {
                    float t=((x+.5f-a.x)*ac.y-(y+.5f-a.y)*ac.x)/det;
                    float h=((y+.5f-a.y)*ab.x-(x+.5f-a.x)*ab.y)/det;
                    float g=1.f-t-h;
                    if(g<-.00001f||t<-.00001f||h<-.00001f)continue;
                    float z=a.z+ab.z*t+ac.z*h;
                    int l=y*W+x;
                    if(depth[l]>=z)continue;
                    depth[l]=z;owner[l]=static_cast<signed char>(s.piece);
                    locations[l].valid=contact;
                    if(contact){
                        float sum=g*ma+t*mb+h*mc;
                        auto axis=[&](float v,float u,float w){
                            float local=(g*ma*v+t*mb*u+h*mc*w)/(sum*mesh.strikeRadius[s.piece]);
                            return static_cast<int8_t>(std::lround(127*std::clamp(local,-1.f,1.f)));
                        };
                        locations[l]={axis(p.u,q.u,r.u),axis(p.w,q.w,r.w),true};
                    }
                    auto n=(p.n*g+q.n*t+r.n*h).unit();
                    auto pos=p.v*g+q.v*t+r.v*h;
                    line[x]=color(sun(n,eye,s.finish,pos,p.u*g+q.u*t+r.u*h,p.w*g+q.w*t+r.w*h));
                }
            }
        }
        // Depth-space contact shadows with two radii. Render only on camera
        // changes, never during audio processing or a meter refresh.
        for(int y=0;y<H;++y){
            auto* line=frame.data()+y*W;
            for(int x=0;x<W;++x){
                int idx=y*W+x;
                float z=depth[idx];
                if(owner[idx]<0)continue;
                int count=0;
                for(int radius:{std::max(1,int(.05f*scale)),std::max(2,int(.13f*scale))}) {
                    for(int i:{-radius,0,radius})for(int j:{-radius,0,radius}){
                        if((!i&&!j)||x+i<0||x+i>=W||y+j<0||y+j>=H)continue;
                        float delta=depth[idx+i+j*W]-z;
                        if(delta>.052f+.55f*radius/scale && delta<1.38f)count++;
                    }
                }
                float brightness=1.f-std::min(.51f,count*.034f);
                uint32_t q=line[x];
                line[x]=rgb(int(((q>>16)&255u)*brightness),int(((q>>8)&255u)*brightness),int((q&255u)*brightness));
            }
        }
    }
};
}
