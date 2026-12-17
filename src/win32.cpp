// Native companion: only the SDK C ABI crosses the Studio / editor boundary.
// Win32 messages run on Studio's UI thread. No second application or Qt DLL.
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <gdiplus.h>
#include "raster.hpp"
#include "ayeditor.h"
#include "ay_editor_export.h"
#include <string>
#include <utility>
#include <memory>

namespace {
using namespace Gdiplus;
using namespace forge;
constexpr wchar_t windowClass[]=L"Ayaori.BlancForge.Panel.1";
constexpr int pages[3][8]={{Kick,Snare,Toms,Hats,Plates,Overheads,Room,Output},
    {Tension,Damp,Beater,Wires,Bronze,Bloom,Weight,Direct},
    {StrikeX,StrikeY,Seed,Human,Field,-1,-1,-1}};
constexpr int hits[Pieces]={36,38,50,47,43,41,42,49,51,52,57,55};
const Color navy(26,48,71), ice(144,225,255),white(255,255,255);
std::wstring wide(const char* ascii){std::wstring s;while(*ascii)s+=wchar_t(*ascii++);return s;}

void label(Graphics& g,RectF box,const std::wstring& text,float px,Color color,int weight=FontStyleBold){
    Font f(L"Segoe UI",px,weight,UnitPixel);
    SolidBrush b(color);StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(text.data(),int(text.size()),&f,box,&fmt,&b);
}
void button(Graphics& g,float x,const wchar_t* name,bool on){
    RectF b{x,13.f,87.f,35.f};
    LinearGradientBrush fill(b,on?Color(38,65,92):white,on?Color(17,33,51):Color(183,200,217),90.f);
    Pen outline(on?navy:Color(130,151,169));
    g.FillRectangle(&fill,b);g.DrawRectangle(&outline,b);
    label(g,b,name,14.f,on?white:navy);
}
void dial(Graphics& g,int slot,int ctl,float value,bool active){
    float x=62.5f+slot*125.f,y=608.f;
    SolidBrush shadow(Color(68,13,35,59));g.FillEllipse(&shadow,x-38,y-32,76.f,75.f);
    RectF edge{x-35,y-35,70,70},face{x-27,y-27,54,54};
    LinearGradientBrush well(edge,Color(25,49,70),Color(84,108,124),90.f);
    g.FillEllipse(&well,edge);
    LinearGradientBrush chrome(RectF{x-31,y-31,62,62},white,Color(100,127,150),42.f);
    g.FillEllipse(&chrome,x-31,y-31,62.f,62.f);
    LinearGradientBrush body(face,Color(249,252,255),Color(171,192,212),90.f);
    Pen pen(navy,1.3f),blue(active?ice:Color(39,156,214),3);
    g.FillEllipse(&body,face);g.DrawEllipse(&pen,face);
    if(value>0)g.DrawArc(&blue,x-33,y-33,66.f,66.f,134.f,272.f*value);
    for(int tick=0;tick<=24;++tick){
        float a=(134.f+272.f*tick/24.f)*scene::pi/180.f;
        auto r=tick%6?40.f:43.f;
        g.DrawLine(&pen,x+38*std::cos(a),y+38*std::sin(a),x+r*std::cos(a),y+r*std::sin(a));
    }
    float a=(134.f+272.f*value)*scene::pi/180.f;
    pen.SetWidth(3.2f);
    g.DrawLine(&pen,x+16*std::cos(a),y+16*std::sin(a),x+23*std::cos(a),y+23*std::sin(a));
    label(g,{x-22,y-12,44,24},std::to_wstring(std::lround((ctl==StrikeX||ctl==StrikeY)?200*(value-.5f):100*value)),13,navy);
    label(g,{x-62,y+39,124,26},wide(params[ctl].name),14,navy);
}
struct Panel {
    AyEditorHostV1 host;
    ULONG_PTR token{};
    HMODULE module{};
    HWND hwnd{};
    scene::Raster ras;
    scene::Camera cam;
    int page=0,hover=-1,underCursor=-1,moving=-1,playing=-1,selected=38;
    float baseValue{},current{},scale=1.f,dx{},dy{};
    PointF start{},last{};
    bool dirty=true,orbit=false;
    std::array<float,Count> view{};
    std::array<int,Pieces> glow{};
    std::array<PointF,Pieces> centers{};

    explicit Panel(AyEditorHostV1 h):host(h){
        host.asset=nullptr;host.assetBytes=0;
        for(int i=0;i<Count;i++)view[i]=params[i].initial;
    }
    ~Panel(){
        if(hwnd && IsWindow(hwnd)){cancel();DestroyWindow(hwnd);}
        if(module)UnregisterClassW(windowClass,module); // succeeds after the last window
        if(token)GdiplusShutdown(token);
    }
    void refresh(){
        bool changed=false;
        for(int i=0;i<Count;i++)if(i!=moving){
            float v=0;
            if(host.read(host.context,params[i].id,&v)&&std::isfinite(v)&&view[i]!=v){
                view[i]=std::clamp(v,0.f,1.f);changed=true;
            }
        }
        uint8_t meter[Pieces]={};
        if(host.meters(host.context,meter,Pieces)!=Pieces)std::fill_n(meter,Pieces,0);
        for(int i=0;i<Pieces;i++){
            int next=std::max(int(meter[i]),std::max(0,glow[i]-32));
            if(next!=glow[i]){glow[i]=next;changed=true;}
        }
        if(changed)update();
    }
    void update(){InvalidateRect(hwnd,nullptr,FALSE);}
    int pick(PointF p)const{
        if(p.Y<62||p.Y>=540||p.X<0||p.X>=1000)return -1;
        return ras.hit(int(p.X*ras.width/1000.f),int((p.Y-62)*ras.height/478.f));
    }
    PointF cursor(LPARAM lp)const{return {(GET_X_LPARAM(lp)-dx)/scale,(GET_Y_LPARAM(lp)-dy)/scale};}
    int note(PointF at,int piece)const{return ras.noteAt(at.X/1000.f,(at.Y-62.f)/478.f,hits[piece]);}
    void play(int note,float v){
        stop();
        if(host.preview(host.context,1,note,v)){
            selected=playing=note;glow[address(note).piece]=255;update();
        }
    }
    void stop(){
        if(playing>=0){int note=std::exchange(playing,-1);host.preview(host.context,1,note,0);}
    }
    void finish(bool commit){
        if(moving<0)return;
        int i=std::exchange(moving,-1);
        host.edit(host.context,commit?AY_EDIT_END:AY_EDIT_CANCEL,params[i].id,commit?current:baseValue);
        refresh();update();
    }
    void cancel(bool commit=false){
        if(orbit){orbit=false;dirty=true;update();}
        stop();finish(commit);
        if(GetCapture()==hwnd)ReleaseCapture();
    }
    void recenter(){cam={};dirty=true;update();}
    void hide(){KillTimer(hwnd,1);KillTimer(hwnd,2);cancel();ShowWindow(hwnd,SW_HIDE);}
    void draw(HDC dc){
        RECT bounds{};GetClientRect(hwnd,&bounds);
        int width=bounds.right,height=bounds.bottom;
        if(!width||!height)return;
        scale=std::min(width/1000.f,height/686.f);
        dx=.5f*(width-1000*scale);dy=.5f*(height-686*scale);
        if(dirty) {
            int w=orbit?560:2000;
            ras.render(w,int(w*.478f),cam);
            std::array<int,Pieces> counts{};centers.fill({});
            for(int y=0;y<ras.height;y+=4)for(int x=0;x<w;x+=4){
                int id=ras.hit(x,y);
                if(id>=0){centers[id].X+=x;centers[id].Y+=y;counts[id]++;}
            }
            for(int i=0;i<Pieces;i++)if(counts[i]){
                centers[i].X*=1000.f/w/counts[i];centers[i].Y=centers[i].Y*1000.f/w/counts[i]+62;
            }
            dirty=false;
        }
        Bitmap back(width,height,PixelFormat32bppPARGB);
        if(back.GetLastStatus()!=Ok)return;
        {
            Graphics g(&back);g.Clear(Color(16,30,48));
            g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            g.TranslateTransform(dx,dy);g.ScaleTransform(scale,scale);
            RectF t{0,0,1000,62},b{0,540,1000,146};
            LinearGradientBrush header(t,white,Color(191,211,228),90.f),tray(b,Color(248,251,255),Color(193,209,225),90.f);
            g.FillRectangle(&header,t);g.FillRectangle(&tray,b);
            Pen snow(Color(50,124,178),2.8f);
            for(int i=0;i<6;i++) {
                float a=i*scene::pi/3.f,u=std::sin(a),v=std::cos(a);
                g.DrawLine(&snow,38+u*4,30+v*4,38+u*19,30+v*19);
                for(float s:{-5.f,5.f})g.DrawLine(&snow,38+u*9,30+v*9,38+14*u+s*v,30+14*v-s*u);
            }
            label(g,{55,8,212,44},L"BLANC  FORGE",25,navy);
            button(g,319,L"Mix",!page);button(g,406,L"Shape",page==1);button(g,493,L"Strike",page==2);button(g,888,L"Recenter",false);
            int note=hover<0?selected:underCursor;
            label(g,{582,15,280,31},wide(positionName(note))+L"    /    MIDI  "+std::to_wstring(note),15,navy);
            Bitmap img(ras.width,ras.height,4*ras.width,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(ras.frame.data()));
            g.SetInterpolationMode(orbit?InterpolationModeBilinear:InterpolationModeHighQualityBilinear);
            g.DrawImage(&img,RectF(0,62,1000,478));
            if(hover>=0&&!orbit)label(g,{11,72,296,26},L"Shift: soft hit   /   Right-click: articulations",12,white);
            for(int i=0;i<Pieces;i++)if(centers[i].X && (glow[i]>0||hover==i)){
                float radius=21-8*glow[i]/255.f;
                Pen accent(Color(BYTE(std::max(hover==i?195:0,glow[i])),144,225,255),2);
                g.DrawEllipse(&accent,centers[i].X-radius,centers[i].Y-radius,2*radius,2*radius);
                if(glow[i]){SolidBrush hot(ice);g.FillEllipse(&hot,centers[i].X-5,centers[i].Y-5,10.f,10.f);}
            }
            for(int i=0;i<8;i++){int j=pages[page][i];if(j>=0)dial(g,i,j,view[j],moving==j);}
            if(page==2){
                label(g,{618,570,190,24},L"Strike & room",16,navy);
                RectF chip{813,565,160,29};bool on=view[Physical]>=.5f;
                SolidBrush fill(on?navy:Color(201,215,230));g.FillRectangle(&fill,chip);
                label(g,chip,on?L"Coupled model":L"Classic model",13,on?white:navy);
                label(g,{625,606,355,24},L"Drag X/Y to move the MIDI strike point.",13,navy);
                label(g,{625,635,355,24},L"Live Mics blends a geometric stereo room.",13,navy);
            }
        }
        Graphics window(dc);window.DrawImage(&back,0,0);
    }
    void press(PointF at,UINT msg,WPARAM buttons){
        int id=pick(at);
        if(msg==WM_RBUTTONDOWN){
            if(id<0)return;
            HMENU menu=CreatePopupMenu();if(!menu)return;
            for(auto& k:map)if(int(k.piece)==id)
                AppendMenuW(menu,MF_STRING,k.midi,(std::to_wstring(k.midi)+L"   "+wide(k.name)).c_str());
            POINT pt{};GetCursorPos(&pt);
            int note=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,hwnd,nullptr);
            DestroyMenu(menu);
            if(note && key(note)){play(note,.94f);SetTimer(hwnd,2,360,nullptr);}
            return;
        }
        KillTimer(hwnd,2);cancel();start=last=at;
        if(at.Y>=62&&at.Y<540&&at.X>=0&&at.X<1000){
            if(msg==WM_MBUTTONDOWN||id<0)orbit=true;
            else play(note(at,id),(buttons&MK_SHIFT)?.39f:.94f);
            SetCapture(hwnd);return;
        }
        if(msg==WM_LBUTTONDOWN&&at.Y>=13&&at.Y<=48){
            if(at.X>=888&&at.X<=983)recenter();
            else if(at.X>=319&&at.X<580){page=int(at.X-319)/87;update();}
        }
        if(msg==WM_LBUTTONDOWN&&page==2&&at.X>=813&&at.X<=973&&at.Y>=565&&at.Y<=594){
            float oldValue{};
            if(host.read(host.context,params[Physical].id,&oldValue) &&
               host.edit(host.context,AY_EDIT_BEGIN,params[Physical].id,oldValue)){
                float v=oldValue<.5f?1.f:0.f;
                const bool changed=host.edit(host.context,AY_EDIT_SET,params[Physical].id,v);
                host.edit(host.context,changed?AY_EDIT_END:AY_EDIT_CANCEL,params[Physical].id,changed?v:oldValue);
                refresh();update();
            }
            return;
        }
        if(msg==WM_LBUTTONDOWN)for(int i=0;i<8;i++){
            if(std::hypot(at.X-62.5f-125*i,at.Y-608)>=45)continue;
            int ix=pages[page][i];
            if(ix>=0 && host.read(host.context,params[ix].id,&baseValue)&&host.edit(host.context,AY_EDIT_BEGIN,params[ix].id,baseValue)){
                current=baseValue;moving=ix;SetCapture(hwnd);update();
            }
            break;
        }
    }
    void move(PointF at){
        if(moving>=0){
            float next=std::clamp(baseValue+(start.Y-at.Y)*.006f,0.f,1.f);
            if(!host.edit(host.context,AY_EDIT_SET,params[moving].id,next))cancel();
            else{current=view[moving]=next;update();}
        }else if(orbit){
            cam.yaw-=(at.X-last.X)*.007f;
            cam.alt=std::clamp(cam.alt+(at.Y-last.Y)*.005f,.06f,1.43f);
            last=at;dirty=true;update();SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
        }else{
            int id=pick(at);
            int midi=id<0?-1:note(at,id);
            if(id!=hover||midi!=underCursor){hover=id;underCursor=midi;update();}
            if(id>=0)SetCursor(LoadCursorW(nullptr,IDC_HAND));
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
        }
    }
    static LRESULT CALLBACK route(HWND h,UINT msg,WPARAM w,LPARAM l)try{
        Panel* p=reinterpret_cast<Panel*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            p=static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            p->hwnd=h;SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(p));
        }
        if(!p)return DefWindowProcW(h,msg,w,l);
        switch(msg){
        case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={760,550};return 0;
        case WM_SIZE:p->update();return 0;
        case WM_CLOSE:p->hide();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps{};HDC dc=BeginPaint(h,&ps);
            try{p->draw(dc);}catch(...){FillRect(dc,&ps.rcPaint,(HBRUSH)GetStockObject(BLACK_BRUSH));}
            EndPaint(h,&ps);return 0;
        }
        case WM_TIMER:
            if(w==1)p->refresh();
            else if(w==2){KillTimer(h,2);p->stop();}
            return 0;
        case WM_LBUTTONDOWN:case WM_MBUTTONDOWN:case WM_RBUTTONDOWN:p->press(p->cursor(l),msg,w);return 0;
        case WM_LBUTTONUP:case WM_MBUTTONUP:p->cancel(true);return 0;
        case WM_MOUSEMOVE:p->move(p->cursor(l));return 0;
        case WM_MOUSELEAVE:p->hover=-1;p->update();return 0;
        case WM_CANCELMODE:case WM_CAPTURECHANGED:p->cancel();return 0;
        case WM_KEYDOWN:
            if(w==VK_HOME){p->recenter();return 0;}
            if(w==VK_ESCAPE){p->cancel();return 0;}
            break;
        case WM_MOUSEWHEEL:
            p->cam.zoom=std::clamp(p->cam.zoom*std::exp(GET_WHEEL_DELTA_WPARAM(w)*.001f),.65f,2.2f);
            p->dirty=true;p->update();return 0;
        case WM_NCDESTROY:p->hwnd=nullptr;SetWindowLongPtrW(h,GWLP_USERDATA,0);break;
        }
        return DefWindowProcW(h,msg,w,l);
    }catch(...){return 0;}
    bool init(){
        GdiplusStartupInput input;
        if(GdiplusStartup(&token,&input,nullptr)!=Ok)return false;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               windowClass,&module))return false;
        WNDCLASSW cl{};cl.lpfnWndProc=route;cl.hInstance=module;cl.lpszClassName=windowClass;
        cl.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        if(!RegisterClassW(&cl)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        RECT b{0,0,1000,686};AdjustWindowRect(&b,WS_OVERLAPPEDWINDOW,FALSE);
        return CreateWindowExW(0,windowClass,L"Blanc Forge",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,
            b.right-b.left,b.bottom-b.top,nullptr,nullptr,module,this)!=nullptr;
    }
};
void* create(const AyEditorHostV1* h)try{
    if(!h||h->abi!=1||h->size!=sizeof(*h)||h->reserved||!h->read||!h->edit||!h->preview||!h->meters)return nullptr;
    auto p=std::make_unique<Panel>(*h);
    return p->init()?p.release():nullptr;
}catch(...){return nullptr;}
int32_t visible(const void* h){return h && IsWindowVisible(static_cast<const Panel*>(h)->hwnd);}
int32_t show(void* h){
    if(!h)return 0;
    auto p=static_cast<Panel*>(h);p->refresh();
    ShowWindow(p->hwnd,IsIconic(p->hwnd)?SW_RESTORE:SW_SHOW);
    SetTimer(p->hwnd,1,33,nullptr);SetForegroundWindow(p->hwnd);UpdateWindow(p->hwnd);return visible(h);
}
void hide(void* h){if(h)static_cast<Panel*>(h)->hide();}
void destroy(void* h){delete static_cast<Panel*>(h);}
}
extern "C" AY_EDITOR_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t abi){
    static constexpr AyEditorV1 api{1,sizeof(AyEditorV1),forge::Pieces,0,forge::ID,create,show,visible,hide,destroy};
    return abi==1?&api:nullptr;
}
