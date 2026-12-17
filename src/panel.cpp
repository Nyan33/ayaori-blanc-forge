#include "raster.hpp"
#include "ayeditor.h"
#include "ay_editor_export.h"
#include <QApplication>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QTimer>
#include <QWidget>
#include <array>
#include <utility>
namespace {
using namespace forge;
constexpr int W=1000,H=686;
constexpr int assignments[3][8]={{Kick,Snare,Toms,Hats,Plates,Overheads,Room,Output},
    {Tension,Damp,Beater,Wires,Bronze,Bloom,Weight,Direct},
    {StrikeX,StrikeY,Seed,Human,Field,-1,-1,-1}};
constexpr int primary[Pieces]={36,38,50,47,43,41,42,49,51,52,57,55};
constexpr QRectF stage{0,62,W,478};
const QColor navy{26,48,71}, ice{113,193,248};
QRectF pageRect(int i){return QRectF(319+i*87,13,87,35);}
QRectF home(){return QRectF(888,13,92,35);}
QRectF switchRect(){return {813,565,160,29};}
QPointF dial(int i){return {62.5+i*125.,608};}
void word(QPainter& p,QRectF rect,QString text,int size,QColor col,int weight=600,int flags=Qt::AlignCenter){
    QFont f=p.font();f.setPixelSize(size);f.setWeight(QFont::Weight(weight));p.setFont(f);p.setPen(col);
    p.drawText(rect,flags,text);
}
void well(QPainter& p,QRectF r,bool on){
    QLinearGradient g(r.topLeft(),r.bottomLeft());
    g.setColorAt(0,on?QColor("#26415c"):QColor("#ffffff"));
    g.setColorAt(1,on?QColor("#112133"):QColor("#b7c8d9"));
    p.setBrush(g); p.setPen(on?QColor("#0d2032"):QColor("#8297a9"));
    p.drawRoundedRect(r,5,5);
}
void knob(QPainter& p,int i,int control,float value,bool active){
    auto d=dial(i);p.save();p.translate(d);
    p.setPen(Qt::NoPen);
    QRadialGradient shadow(0,4,43);
    shadow.setColorAt(0,QColor(11,28,47,210));shadow.setColorAt(.74,QColor(11,28,47,109));shadow.setColorAt(1,Qt::transparent);
    p.setBrush(shadow);p.drawEllipse(QPointF(0,4),43,43);
    for(int tick=0;tick<=24;++tick){
        p.save();p.rotate(-136.f+tick*272.f/24);
        p.setPen(QPen(QColor(tick/24.f<=value?"#26679b":"#829aae"),tick%6?1.2:1.9));
        p.drawLine(0,-38,0,tick%6?-40:-43);p.restore();
    }
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#324d64"),4,Qt::SolidLine,Qt::RoundCap));
    p.drawArc(QRectF(-33,-33,66,66),226*16,-272*16);
    p.setPen(QPen(active?QColor("#9ee5ff"):QColor("#2092d6"),3,Qt::SolidLine,Qt::RoundCap));
    p.drawArc(QRectF(-33,-33,66,66),226*16,int(-272*16*value));
    QConicalGradient metal(0,0,45);
    metal.setColorAt(0,QColor("#516579"));metal.setColorAt(.23,Qt::white);metal.setColorAt(.4,QColor("#859aaf"));
    metal.setColorAt(.6,QColor("#283d51"));metal.setColorAt(.79,QColor("#eefaff"));metal.setColorAt(1,QColor("#526477"));
    p.setBrush(metal);p.setPen(QColor("#667d90"));p.drawEllipse(QPointF(),29,29);
    QLinearGradient face(0,-26,0,26);face.setColorAt(0,QColor("#f9fcff"));face.setColorAt(.8,QColor("#b8cbdc"));face.setColorAt(1,QColor("#abc0d4"));
    p.setBrush(face);p.setPen(QColor("#7f94a5"));p.drawEllipse(QPointF(),25,25);
    p.save();p.rotate(-136.f+value*272.f);
    p.setPen(QPen(navy,3,Qt::SolidLine,Qt::RoundCap));p.drawLine(0,-23,0,-15);p.restore();
    word(p,{-20,-9,40,18},QString::number(qRound((control==StrikeX||control==StrikeY)?200*(value-.5f):value*100)),13,navy);
    word(p,{-62,40,124,24},params[control].name,14,navy,600);p.restore();
}
class Panel final:public QWidget{
    AyEditorHostV1 host;
    scene::Raster ras;
    scene::Camera cam;
    int page=0,hover=-1,underCursor=-1,moving=-1,playing=-1,selected=38;
    float baseValue{},current{};
    QPointF origin{},drag{};
    bool dirty=true,orbit=false;
    QTimer clock;
    std::array<float,Count> view{};
    std::array<int,Pieces> glow{};
    std::array<QPointF,Pieces> centers{};
    double ratio()const{return std::min(double(width())/W,double(height())/H);}
    QPointF offset()const{return {(width()-ratio()*W)*.5,(height()-ratio()*H)*.5};}
    QPointF local(QPointF p)const{return (p-offset())/ratio();}
    int pick(QPointF p)const{
        if(!stage.contains(p))return -1;
        return ras.hit(int(p.x()*ras.width/W),int((p.y()-stage.y())*ras.height/stage.height()));
    }
    void refresh(){
        bool changed=false;
        for(int i=0;i<Count;i++)if(i!=moving) {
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
    void start(int midi,float velocity) {
        stop();
        if(host.preview(host.context,1,midi,velocity)){
            selected=playing=midi;glow[address(midi).piece]=255;update();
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
    void setDial(float v){
        v=std::clamp(v,0.f,1.f);
        if(moving<0)return;
        if(!host.edit(host.context,AY_EDIT_SET,params[moving].id,v)){finish(false);return;}
        current=view[moving]=v;update();
    }
    int note(QPointF p,int piece)const{
        return ras.noteAt(float(p.x()/W),float((p.y()-stage.y())/stage.height()),primary[piece]);
    }
    void restore(){cam={};dirty=true;update();}
    void selectArticulation(int id,QPoint pos){
        auto* menu=new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        for(auto& k:map)if(int(k.piece)==id){
            auto* action=menu->addAction(QString("%1    %2").arg(k.midi).arg(k.name));
            connect(action,&QAction::triggered,this,[this,n=k.midi]{
                start(n,.9f);
                QTimer::singleShot(100,this,[this,n]{if(playing==n)stop();});
            });
        }
        menu->popup(pos);
    }
    void paintEvent(QPaintEvent*)override{
        if(dirty) {
            int w=orbit?560:2000;
            ras.render(w,int(w*stage.height()/W),cam);
            std::array<int,Pieces> counts{};centers.fill({});
            for(int y=0;y<ras.height;y+=4)for(int x=0;x<w;x+=4) {
                int id=ras.hit(x,y);
                if(id>=0){centers[id]+=QPointF(x,y);counts[id]++;}
            }
            for(int i=0;i<Pieces;i++)if(counts[i])centers[i]=centers[i]*(W/double(w)/counts[i])+stage.topLeft();
            dirty=false;
        }
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.fillRect(rect(),QColor("#101e30"));p.translate(offset());p.scale(ratio(),ratio());
        QLinearGradient top(0,0,0,62);
        top.setColorAt(0,QColor("#fdfefe"));top.setColorAt(.78,QColor("#dae6f0"));top.setColorAt(1,QColor("#b1c6dc"));
        p.fillRect(0,0,W,62,top);
        p.save();p.translate(38,30);
        for(int i=0;i<6;i++) {
            p.rotate(60);p.setPen(QPen(QColor("#327cb2"),2.8,Qt::SolidLine,Qt::RoundCap));
            p.drawLine(0,-4,0,-19);p.drawLine(0,-9,5,-14);p.drawLine(0,-9,-5,-14);
        }
        p.restore();
        word(p,{68,9,230,41},"BLANC  FORGE",25,navy,800,Qt::AlignVCenter|Qt::AlignLeft);
        for(int i=0;i<3;++i){
            auto r=pageRect(i);well(p,r,page==i);
            word(p,r,i==0?"Mix":i==1?"Shape":"Strike",14,i==page?Qt::white:navy);
        }
        int note=hover<0?selected:underCursor;
        word(p,{582,15,280,31},QString("%1   /   MIDI  %2").arg(positionName(note)).arg(note),14,navy,600,Qt::AlignVCenter|Qt::AlignRight);
        well(p,home(),false);word(p,home(),"Recenter",13,navy);
        p.drawImage(stage,QImage(reinterpret_cast<const uchar*>(ras.frame.data()),ras.width,ras.height,QImage::Format_RGB32));
        if(hover>=0 && !orbit) {
            QRectF r(14,72,285,26);
            p.setBrush(QColor(7,19,30,217));p.setPen(Qt::NoPen);p.drawRoundedRect(r,4,4);
            word(p,r,"Shift: soft hit   /   Right-click: articulations",12,QColor("#dcefff"));
        }
        p.save();p.setClipRect(stage);
        for(int i=0;i<Pieces;i++)if(!centers[i].isNull()&&(glow[i]>0||hover==i)){
            p.setBrush(Qt::NoBrush);
            float e=glow[i]/255.f;
            p.setPen(QPen(QColor(144,225,255,std::max(hover==i?195:0,glow[i])),2));
            p.drawEllipse(centers[i],13+8*(1-e),13+8*(1-e));
            if(glow[i]){p.setPen(Qt::NoPen);p.setBrush(QColor(153,219,255,int(e*218)));p.drawEllipse(centers[i],5.,5.);}
        }
        p.restore();
        QLinearGradient panel(0,540,0,H);
        panel.setColorAt(0,QColor("#90a9c1"));panel.setColorAt(.045,QColor("#fbfdff"));panel.setColorAt(.25,QColor("#eff4fb"));panel.setColorAt(.98,QColor("#c1d1e1"));panel.setColorAt(1,QColor("#8c9fb4"));
        p.fillRect(QRect(0,540,W,146),panel);
        for(int i=0;i<8;i++){
            int ix=assignments[page][i];
            if(ix>=0)knob(p,i,ix,view[ix],moving==ix);
        }
        if(page==2){
            well(p,switchRect(),view[Physical]>=.5f);
            word(p,switchRect(),view[Physical]>=.5f?"Coupled model":"Classic model",13,view[Physical]>=.5f?Qt::white:navy);
            word(p,{633,568,177,25},"Strike & room",16,navy,700,Qt::AlignVCenter|Qt::AlignLeft);
            word(p,{633,605,345,21},"Drag X/Y to move the MIDI strike point.",13,navy,600,Qt::AlignVCenter|Qt::AlignLeft);
            word(p,{633,633,345,21},"Live Mics blends a geometric stereo room.",13,navy,600,Qt::AlignVCenter|Qt::AlignLeft);
        }
    }
    void mousePressEvent(QMouseEvent* e)override {
        auto q=local(e->position());origin=drag=q;
        int id=pick(q);
        if(e->button()==Qt::RightButton && id>=0){selectArticulation(id,e->globalPosition().toPoint());return;}
        if(stage.contains(q)&&(e->button()==Qt::MiddleButton||(id<0&&e->button()==Qt::LeftButton))){
            orbit=true;setCursor(Qt::ClosedHandCursor);return;
        }
        if(e->button()!=Qt::LeftButton)return;
        if(id>=0){start(note(q,id),e->modifiers()&Qt::ShiftModifier?.39f:.94f);return;}
        if(home().contains(q))return restore();
        if(page==2&&switchRect().contains(q)){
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
        for(int i=0;i<3;i++)if(pageRect(i).contains(q)){page=i;update();return;}
        for(int i=0;i<8;i++)if(QLineF(q,dial(i)).length()<45){
            int ix=assignments[page][i];
            if(ix>=0 && host.read(host.context,params[ix].id,&baseValue)&&host.edit(host.context,AY_EDIT_BEGIN,params[ix].id,baseValue)){
                current=baseValue;moving=ix;update();
            }
            return;
        }
    }
    void mouseMoveEvent(QMouseEvent* e)override {
        auto q=local(e->position());
        if(moving>=0){setDial(baseValue+float(origin.y()-q.y())*.006f);return;}
        if(orbit){
            cam.yaw-=float(q.x()-drag.x())*.007f;
            cam.alt=std::clamp(cam.alt+float(q.y()-drag.y())*.005f,.06f,1.43f);
            drag=q;dirty=true;update();return;
        }
        int id=pick(q);
        int midi=id<0?-1:note(q,id);
        if(id!=hover||midi!=underCursor){hover=id;underCursor=midi;update();}
        bool hand=id>=0||home().contains(q)||pageRect(0).contains(q)||pageRect(1).contains(q)||pageRect(2).contains(q)||(page==2&&switchRect().contains(q));
        setCursor(hand?Qt::PointingHandCursor:Qt::ArrowCursor);
    }
    void mouseReleaseEvent(QMouseEvent*)override{
        if(orbit){orbit=false;dirty=true;unsetCursor();update();}
        stop();finish(true);
    }
    void wheelEvent(QWheelEvent* e)override {
        if(stage.contains(local(e->position()))){
            cam.zoom=std::clamp(cam.zoom*std::exp(e->angleDelta().y()*.001f),.65f,2.2f);
            dirty=true;update();e->accept();
        }
    }
    void leaveEvent(QEvent*)override{hover=-1;update();}
    void keyPressEvent(QKeyEvent* e)override{
        if(e->key()==Qt::Key_Escape){finish(false);stop();return;}
        if(e->key()==Qt::Key_Home){restore();return;}
        QWidget::keyPressEvent(e);
    }
    void showEvent(QShowEvent*)override{refresh();clock.start();}
    void hideEvent(QHideEvent*)override{
        clock.stop();stop();finish(false);
        if(orbit){orbit=false;dirty=true;unsetCursor();}
    }
public:
    explicit Panel(AyEditorHostV1 h):host(h) {
        host.asset=nullptr;host.assetBytes=0;
        setWindowTitle("Blanc Forge");setObjectName("BlancForge");
        setMinimumSize(780,536);resize(W,H);setMouseTracking(true);

        clock.setInterval(33);connect(&clock,&QTimer::timeout,this,[this]{refresh();});
        for(int i=0;i<Count;++i)view[i]=params[i].initial;
    }
};
void* create(const AyEditorHostV1* h){
    if(!h||h->abi!=1||h->size!=sizeof(*h)||h->reserved||!h->read||!h->edit||!h->preview||!h->meters||!qApp)return nullptr;
    try{return new Panel(*h);}catch(...){return nullptr;}
}
int32_t show(void* h){if(!h)return 0;auto p=static_cast<Panel*>(h);p->show();p->raise();p->activateWindow();return p->isVisible();}
int32_t visible(const void* h){return h&&static_cast<const Panel*>(h)->isVisible();}
void hide(void* h){if(h)static_cast<Panel*>(h)->hide();}
void destroy(void* h){hide(h);delete static_cast<Panel*>(h);}
}
extern "C" AY_EDITOR_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t abi){
    static constexpr AyEditorV1 api{1,sizeof(AyEditorV1),forge::Pieces,0,forge::ID,create,show,visible,hide,destroy};
    return abi==1?&api:nullptr;
}
