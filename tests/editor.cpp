#include "kit.hpp"
#include "ayeditor.h"
#include <QApplication>
#include <QLibrary>
#include <QMenu>
#include <QTest>
#include <QWidget>
#include <cmath>
#include <cstdio>
#include "host.hpp"
int main(int argc,char** argv){
    QApplication app(argc,argv);
    CHECK(argc>=3);
    QLibrary processor(QString::fromLocal8Bit(argv[1])),panel(QString::fromLocal8Bit(argv[2]));
    auto dsp=reinterpret_cast<AyEntryV2>(processor.resolve("ayaori_plugin_v2"));
    auto ui=reinterpret_cast<AyEditorEntryV1>(panel.resolve("ayaori_editor_v1"));
    CHECK(dsp && ui && !ui(0) && !ui(2));
    Test t{dsp(2),nullptr};t.kit=t.api->create(48000);
    AyEditorHostV1 h{1,sizeof(h),&t,&Test::read,&Test::edit,&Test::preview,&Test::meter,nullptr,0,0};
    auto ed=ui(1); CHECK(ed&&std::string(ed->id)==t.api->id);
    auto handle=ed->create(&h);CHECK(handle && !ed->visible(handle) && ed->show(handle));
    app.processEvents();
    QWidget* window=nullptr;
    for(auto w:QApplication::topLevelWidgets())if(w->objectName()=="BlancForge")window=w;
    CHECK(window && window->isVisible());
    auto before=window->grab().toImage();
    if(argc>3)CHECK(before.save(argv[3]));
    auto click=[&](QPoint p,Qt::MouseButton b=Qt::LeftButton,Qt::KeyboardModifiers m=Qt::NoModifier){
        QTest::mouseClick(window,b,m,p);
    };
    click({517,381});CHECK(forge::address(t.note).piece==forge::BassDrum && t.velocity>.9f);
    auto center=t.note;
    click({517,381},Qt::LeftButton,Qt::ShiftModifier);CHECK(forge::address(t.note).piece==forge::BassDrum&&t.velocity<.4f);
    click({517,381},Qt::RightButton);app.processEvents();
    auto menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
    CHECK(menu && menu->actions().size()==2);
    menu->actions().front()->trigger();menu->hide();CHECK(t.note==35);
    auto drag=[&](QPoint at,QPoint to,Qt::MouseButton b,bool cancel=false){
        QTest::mousePress(window,b,Qt::NoModifier,at);
        QTest::mouseMove(window,to);
        if(cancel)QTest::keyClick(window,Qt::Key_Escape);
        QTest::mouseRelease(window,b,Qt::NoModifier,to);
    };
    drag({517,381},{410,480},Qt::MiddleButton);
    auto after=window->grab().toImage();
    CHECK(after.pixel(450,365)!=before.pixel(450,365));
    if(argc>4)CHECK(after.save(argv[4]));
    click({931,32});
    auto home=window->grab().toImage();CHECK(home.pixel(450,365)==before.pixel(450,365));
    drag({62,608},{62,660},Qt::LeftButton);
    CHECK(t.gestures==1 && t.ends==1);float v;CHECK(t.api->get(t.kit,1101,&v)==AY_OK && v<.75f);
    click({456,30});drag({62,608},{62,558},Qt::LeftButton,true);
    CHECK(t.cancels==1 && t.api->get(t.kit,1106,&v)==AY_OK && v==.5f);
    drag({62,608},{62,558},Qt::LeftButton);
    CHECK(t.api->get(t.kit,1106,&v)==AY_OK && v>.7f);
    window->resize(780,536);app.processEvents();click({403,298});CHECK(forge::address(t.note).piece==forge::BassDrum&&t.hits==4);
    click({456,298});CHECK(t.note!=center && forge::address(t.note).piece==forge::BassDrum);
    click({427,24});drag({49,475},{49,433},Qt::LeftButton);
    CHECK(t.api->get(t.kit,1116,&v)==AY_OK && v>.71f);
    click({691,450});
    CHECK(t.api->get(t.kit,1120,&v)==AY_OK && v==1.f);
    drag({439,475},{439,433},Qt::LeftButton);
    CHECK(t.api->get(t.kit,1121,&v)==AY_OK && v>.21f);
    if(argc>5)CHECK(window->grab().save(argv[5]));
    click({691,450});
    CHECK(t.api->get(t.kit,1120,&v)==AY_OK && v==0.f);
    window->close();CHECK(!ed->visible(handle));CHECK(ed->show(handle));
    ed->close(handle);ed->close(handle);ed->destroy(handle);t.api->destroy(t.kit);
    std::puts("3D picking, velocity, articulations, orbit, reset, undo-gesture boundaries, resizing and close/reopen OK");
}
