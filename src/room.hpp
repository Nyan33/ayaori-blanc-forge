#pragma once
#include "scene.hpp"
#include <cstdint>

namespace forge::scene {
inline float sqr(float v){return v*v;}
inline float sat(float x){return std::clamp(x,0.f,1.f);}
inline float smooth(float a,float b,float v){float t=sat((v-a)/(b-a));return t*t*(3.f-2.f*t);}
inline float lobe(float v,float width){return 1.f/(1.f+sqr(v/width));}
inline float lum(V v){return .2126f*v.x+.7152f*v.y+.0722f*v.z;}
inline V blend(V a,V b,float t){return a*(1.f-t)+b*t;}
// A silk key is camera left and above the kit; a smaller desk-side tube
// separates floor tom and chrome from the dark absorber behind them.
inline const V warmKey=V{-.61f,.84f,.47f}.unit();
inline const V coolFill=V{.44f,.53f,-.79f}.unit();

// The static kit casts into a floor atlas from the same world direction as
// the key. Store the tallest blocker, then soften proportionally to its
// distance from the floor. No screen-space blobs under guessed drum centres.
struct FloorShadow {
    static constexpr int S=304;
    static constexpr float U=17.f/S,X0=-9.5f,Z0=-8.5f;
    std::vector<float> atlas,blur;
    void build(const Mesh& kit){
        if(!blur.empty())return;
        atlas.assign(S*S,0.f);
        auto p=[](V v){return V{(v.x-v.y*warmKey.x/warmKey.y-X0)/U,(v.z-v.y*warmKey.z/warmKey.y-Z0)/U,v.y};};
        for(auto f:kit.faces){
            V a=p(kit.vertices[f.a].v),b=p(kit.vertices[f.b].v),c=p(kit.vertices[f.c].v);
            V q=b-a,r=c-a;
            float denom=q.x*r.y-q.y*r.x;
            if(std::abs(denom)<.001f)continue;
            float inv=1.f/denom;
            int lo=std::max(0,int(std::min({a.x,b.x,c.x}))),hi=std::min(S-1,int(std::max({a.x,b.x,c.x})));
            int low=std::max(0,int(std::min({a.y,b.y,c.y}))),high=std::min(S-1,int(std::max({a.y,b.y,c.y})));
            for(int y=low;y<=high;++y)for(int x=lo;x<=hi;++x){
                float j=((x+.5f-a.x)*r.y-(y+.5f-a.y)*r.x)*inv;
                float k=(q.x*(y+.5f-a.y)-q.y*(x+.5f-a.x))*inv;
                if(j>=0 && k>=0 && j+k<=1){
                    float yBlock=a.z+j*q.z+k*r.z;
                    auto& h=atlas[y*S+x];
                    h=std::max(h,yBlock);
                }
            }
        }
        blur.assign(S*S,0);
        // Gather at two scales; near contacts have a sharp core. A silhouette
        // from the cymbal crown is broader and transmits some warm key.
        for(int y=1;y<S-1;++y)for(int x=1;x<S-1;++x){
            int nearHit=0,farHit=0;
            for(int j=-7;j<=7;++j)for(int i=-7;i<=7;++i){
                int dx=x+i,dz=y+j;
                if(dx<0||dz<0||dx>=S||dz>=S)continue;
                int d=i*i+j*j;
                if(d>57)continue;
                float height=atlas[dz*S+dx];
                if(height<=0)continue;
                if(d<=5)++nearHit;
                if(height>0.63f)++farHit;
            }
            float maxH=atlas[y*S+x];
            float close=nearHit*(1.f/21.f);
            float area=farHit*(1.f/177.f);
            blur[y*S+x]=sat(close*(.77f-.5f*smooth(.25f,2.1f,maxH)) + .61f*area);
        }
    }
    float shade(float x,float z)const {
        float ix=(x-X0)/U-.5f,iz=(z-Z0)/U-.5f;
        if(ix<0||iz<0||ix>=S-1||iz>=S-1)return 0;
        int cx=int(ix),cz=int(iz),offset=cz*S+cx;float a=ix-cx,b=iz-cz;
        return (1.f-b)*(blur[offset]*(1.f-a)+blur[offset+1]*a)
            + b*(blur[offset+S]*(1.f-a)+blur[offset+S+1]*a);
    }
};
struct Room {
    static constexpr float xWall=10.4f,zWall=8.7f,yWall=7.6f;
    FloorShadow shadow;
    static float block(int x,int y){
        uint32_t v=uint32_t(x)*0x9e3779b9u^(uint32_t(y)*0x85ebca6bu);
        v^=v>>16;v*=0x7feb352du;v^=v>>15;
        return float(v&1023)/1023.f;
    }
    static float local(float x,float width){return x-width*std::floor(x/width);}
    static float safeEdge(float a,float b,float t,float blur){
        return smooth(a,a+blur,t)-smooth(b-blur,b,t);
    }
    static V wood(float x,float z,const float footprint,bool panel=false){
        float width=panel?.256f:.41f;
        int row=int(std::floor(z/width));
        float r=local(z,width),end=local(x+row*.791f,3.54f);
        float join=1.f-.24f*(1.f-smooth(.002f,.025f+footprint,std::min(r,width-r)))
                      -.18f*(1.f-smooth(.002f,.013f+footprint,std::min(end,3.54f-end)));
        float timber=.89f+.23f*block(row,int(std::floor((x+row*.791f)/3.54f)));
        // Band limited warm ash / oak rays and narrow pores.
        float grain=(.019f*std::sin(z*93.f+2.6f*std::sin(x*1.63f))+
            .015f*std::sin(z*191.f+.65f*x)+.026f*std::sin(z*19.f+1.5f*std::sin(x*.6f)))/(1+38.f*footprint);
        return (panel?V{101,73,53}:V{148,108,76})*(timber*join+grain);
    }
    V floor(V p,float footprint)const{
        float vShad=shadow.shade(p.x,p.z);
        float pool=.29f+.56f*lobe(std::hypot((p.x+2.8f)*.78f,p.z-1.0f),6.3f);
        float blue=.24f*lobe(std::hypot(p.x-4.f,p.z+4.8f),4.8f);
        float wallShade=1.f-.35f*smooth(.0f,1.f,std::max(std::abs(p.x)/xWall,std::abs(p.z)/zWall));
        float ax=std::abs(p.x+.62f),az=std::abs(p.z-.12f);
        float rug=1.f-smooth(0.f,.04f+footprint,std::hypot(std::max(0.f,ax-4.34f),std::max(0.f,az-2.67f))-.20f);
        V oak=wood(p.x,p.z,footprint);
        // Low-chroma handwoven rug with drawn-in oat pinstripe and edge binding.
        float fiber=.96f+(.04f*std::cos(p.x*146.f)*std::sin(p.z*190.f))/(1+170*footprint);
        float border=std::max(ax-4.25f,az-2.57f);
        float pin=safeEdge(.02f,.064f,border,.012f+footprint*.18f);
        V textile=V{60,58,56}*(fiber*(.94f-.17f*smooth(.2f,.21f,border)))
                  + V{51,42,32}*pin;
        V c=blend(oak,textile,rug);
        for(auto box:props){
            float dx=std::max({box.lo.x-p.x,0.f,p.x-box.hi.x});
            float dz=std::max({box.lo.z-p.z,0.f,p.z-box.hi.z});
            if(dx<.55f&&dz<.55f)vShad=std::max(vShad,.67f*lobe(std::max(dx,dz),.19f));
        }
        // Coiled cable on the floor behind the right rack. It lies flat,
        // under the cast shadow, and does not change hit testing.
        if(p.x>4.1f&&p.x<6.f&&p.z>-4.7f&&p.z<-2.9f){
            float ring=std::hypot(p.x-5.06f,(p.z+3.8f)*1.36f);
            float coil=lobe(std::abs(ring-.60f),.016f+footprint)*.74f+
                lobe(std::abs(ring-.51f),.015f+footprint)*.73f+
                lobe(std::abs(ring-.43f),.012f+footprint)*.73f;
            c=blend(c,V{24,22,22},sat(coil));
        }
        // Red and green absorb more under the cool side light. Contact occludes
        // warm key without flattening the ambient floor surface to black.
        c=c*(pool*(1.f-.75f*vShad)*wallShade);
        c=c+V{45,57,77}*(blue*(1-.39f*vShad));
        return c;
    }
    static V wall(V p,int face,float footprint) {
        float u=face<2?p.z:p.x;
        const bool front=face==3,back=face==2,left=face==0;
        float y=p.y;
        V c=V{41,40,40};
        float tint=std::max(.36f,.91f-.10f*std::abs(u+2.f))+.19f*lobe(y-3.f,2.2f);
        float amber=lobe(u+5.9f,2.9f)*lobe(y-2.7f,2.2f);
        float blue=lobe(u-5.3f,3.1f)*lobe(y-4.2f,2.2f);
        if(front||left){amber*=.8f;blue*=.81f;}
        if(y<.32f)c=V{53,37,29}*(.85f+.11f*std::cos(24.f*y));
        else if(y<1.17f)c=wood(u,y,footprint,true)*.65f;
        else if(y<1.26f)c=V{27,27,30};
        else {
            // Alternating timber diffusors and cloth absorbers with a seam
            // and shadowed bevel; pattern is anchored to the room, not canvas.
            const float bay=local(u+1.8f,3.70f);
            float slat=local(u+.043f,.196f);
            float bottom=1.44f,top=6.01f;
            float slab=safeEdge(.025f,3.66f,bay,.063f+footprint)*
                       safeEdge(bottom,top,y,.084f+footprint);
            if(bay<.69f || (rightSlats(face)&&bay>2.91f)){
                float groove=1.f-safeEdge(.020f,.165f,slat,.014f+footprint);
                V maple=wood(y,u,footprint,true)*(.72f-.43f*groove);
                c=blend(c,maple,slab);
            }else{
                float piping=safeEdge(.70f,3.65f,bay,.043f+footprint)*
                             safeEdge(bottom+.065f,top-.065f,y,.074f+footprint);
                float weft=.86f+.029f*std::cos(u*173.f)*std::cos(y*219.f)/(1.f+40*footprint);
                V cloth=V{31,35,38}*weft;
                c=blend(c,cloth,piping*.9f);
            }
        }
        // Double-glazed observation window and quiet light through its mullions.
        if(back&&u>.6f&&u<7.7f&&y>2.10f&&y<4.88f){
            float edge=std::min({u-.6f,7.7f-u,y-2.10f,4.88f-y});
            bool mullion=std::abs(u-4.15f)<.058f||std::abs(y-3.43f)<.046f;
            if(edge<.16f||mullion)c=edge>.045f?V{27,30,31}:V{74,69,62};
            else {
                float strip=safeEdge(3.84f,3.98f,y,.045f+footprint);
                float wash=.24f+.61f*lobe(u-5.12f,2.1f);
                float reflection=.20f*lobe(u-.65f*y-2.24f,.75f);
                c=V{19,27,31}+V{43,62,74}*(wash+reflection)+V{122,95,71}*strip;
                // Silhouette of the adjoining control room desk in the lower pane.
                if(y<2.66f+.18f*lobe(u-4.25f,2.f))c=c*.58f;
            }
        }
        // Recessed brass practical, warm wall spill and an amber acrylic tube.
        if(back||face==1){
            float lampU=back?-6.65f:5.72f;
            float dx=std::abs(u-lampU);
            c=c+V{101,48,20}*(.52f*lobe(dx,1.3f)*lobe(y-3.68f,1.7f));
            if(dx<.126f&&y>2.42f&&y<5.03f)c=V{23,22,22};
            if(dx<.034f&&y>2.54f&&y<4.92f)c=V{240,186,118};
        }
        return c*(tint+.03f)+V{62,30,11}*amber*.28f+V{11,24,40}*blue*.35f;
    }
    static bool rightSlats(int face){return face==1||face==3;}
    struct BuiltIn {V lo,hi; int kind;};
    static constexpr BuiltIn props[]={
        {{-8.20f,.075f,-5.75f},{-6.02f,1.66f,-4.24f},0}, // monitor cabinet
        {{-7.94f,1.66f,-5.54f},{-6.27f,1.94f,-4.43f},1}, // amplifier head
        {{5.55f,.041f,-6.27f},{8.48f,.87f,-4.69f},2}, // hard travelling case
        {{6.27f,.87f,-6.12f},{8.42f,1.37f,-4.98f},3}
    };
    static float rayBox(V o,V r,BuiltIn b,float maximum,int& side){
        float nearHit=.001f,farHit=maximum;
        auto slab=[&](float v,float speed,float lo,float hi,int axis){
            if(std::abs(speed)<.00001f)return v>=lo&&v<=hi;
            float a=(lo-v)/speed,c=(hi-v)/speed;
            if(a>c)std::swap(a,c);
            if(a>nearHit){nearHit=a;side=axis;}
            farHit=std::min(farHit,c);
            return farHit>=nearHit;
        };
        if(!slab(o.x,r.x,b.lo.x,b.hi.x,0))return maximum;
        if(!slab(o.y,r.y,b.lo.y,b.hi.y,1))return maximum;
        if(!slab(o.z,r.z,b.lo.z,b.hi.z,2))return maximum;
        return side<0?maximum:nearHit;
    }
    static V cargo(V p,int side,const BuiltIn& k,float footprint){
        const V d=k.hi-k.lo,a=p-k.lo;
        float px=a.x/d.x,py=a.y/d.y,pz=a.z/d.z;
        float u=side==0?pz:px,v=side==1?pz:py;
        float border=std::min({u,1.f-u,v,1.f-v});
        float grains=.94f+.055f*std::cos(u*319.f)*std::sin(v*247.f)/(1.f+70.f*footprint);
        V out=V{23,24,26}*(.85f+.23f*(side==1));
        if(k.kind>=2){
            out=V{39,41,43}*grains;
            if(border<.065f)out=V{102,99,91}*(.53f+.39f*smooth(.0f,.064f,border));
            if(side!=1&&std::abs(v-.73f)<.027f)out=V{90,84,75};
            if(side==2&&u>.41f&&u<.59f&&v>.44f&&v<.58f)out=V{17,16,16};
            if(side==1&&border>.09f&&u<.23f&&v>.17f&&v<.45f)out=V{98,91,67};
            return out;
        }
        if(side==2&&border>.064f){
            out=V{47,45,43}*grains;
            if(k.kind==0){
                float cone=std::hypot((px-.49f)*1.45f,(py-.48f)*.93f);
                out=out*(.64f+.31f*smooth(.12f,.29f,cone));
                out=out+V{24,23,20}*lobe(cone-.294f,.017f);
                if(px<.20f&&px>.125f&&py>.78f&&py<.826f)out=V{130,99,48};
            }else{
                float dial=local(px,.099f);
                if(px<.83f&&std::hypot((dial-.05f)*4.9f,py-.49f)<.18f)out=V{109,102,89};
                if(px>.864f&&px<.906f&&py>.43f&&py<.57f)out=V{196,117,43};
            }
        }else if(border<.065f)out=V{31,31,32};
        return out;
    }
    V pixel(V eye,V ray,float& planeDepth,V center,V aim,float scale) const{
        float best=1.e7f;
        int hit=-1;
        V p{};
        auto take=[&](float t,int id){
            if(t<=0||t>=best)return;
            V a=eye+ray*t;
            if(std::abs(a.x)>xWall+.03f||std::abs(a.z)>zWall+.03f||a.y<-.01f||a.y>yWall+.01f)return;
            best=t;hit=id;p=a;
        };
        // Rear facing intersection only: the wall in front of the camera is
        // a cut-away rather than a transparent plane obscuring the kit.
        if(ray.x<-.00001f)take((-xWall-eye.x)/ray.x,0);
        if(ray.x>.00001f)take((xWall-eye.x)/ray.x,1);
        if(ray.z<-.00001f)take((-zWall-eye.z)/ray.z,2);
        if(ray.z>.00001f)take((zWall-eye.z)/ray.z,3);
        if(ray.y<-.00001f)take(-eye.y/ray.y,4);
        if(ray.y>.00001f)take((yWall-eye.y)/ray.y,5);
        // Furnishings are ray-tested AABBs in room space. They never enter
        // the selectable instrument mesh and have no audio behaviour.
        int prop=-1,side=-1;
        V end=eye+ray*std::min(best,28.f);
        if(std::min(eye.z,end.z)<-3.1f && std::min(eye.y,end.y)<2.1f){
            for(int i=0;i<4;i++){int testSide=-1;float t=rayBox(eye,ray,props[i],best,testSide);
                if(t<best){best=t;side=testSide;prop=i;}
            }
        }
        if(prop>=0){
            p=eye+ray*best;
            planeDepth=(p-center).dot(aim)-.015f;
            return cargo(p,side,props[prop],std::min(.2f,best/(scale*17.f)));
        }
        if(hit<0){planeDepth=-100;return V{28,28,30};}
        planeDepth=(p-center).dot(aim)-.015f;
        float footprint=std::min(.2f,best/(scale*17.f));
        if(hit==4)return floor(p,footprint);
        if(hit==5)return V{37,36,39};
        return wall(p,hit,footprint);
    }
};
}
