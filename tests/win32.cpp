#define NOMINMAX
#include <windows.h>
#include "host.hpp"
#include <filesystem>
int main(int argc,char** argv){
    CHECK(argc==3);
    auto dspLib=LoadLibraryW(std::filesystem::absolute(argv[1]).c_str());
    auto uiLib=LoadLibraryW(std::filesystem::absolute(argv[2]).c_str());
    CHECK(dspLib && uiLib);
    auto dsp=reinterpret_cast<AyEntryV2>(GetProcAddress(dspLib,"ayaori_plugin_v2"));
    auto ui=reinterpret_cast<AyEditorEntryV1>(GetProcAddress(uiLib,"ayaori_editor_v1"));
    CHECK(dsp && ui && !ui(0) && !ui(2));
    Test t{dsp(2),nullptr};t.kit=t.api->create(48000);
    AyEditorHostV1 h{1,sizeof(h),&t,&Test::read,&Test::edit,&Test::preview,&Test::meter,nullptr,0,0};
    auto ed=ui(1);CHECK(ed && std::string(ed->id)==t.api->id);
    auto handle=ed->create(&h);CHECK(handle&&!ed->visible(handle)&&ed->show(handle));
    HWND window=FindWindowW(L"Ayaori.BlancForge.Panel.1",L"Blanc Forge");
    DWORD process=0;GetWindowThreadProcessId(window,&process);
    CHECK(window && process==GetCurrentProcessId());
    RECT r{};GetClientRect(window,&r);float scale=std::min(r.right/1000.f,r.bottom/686.f);
    auto mouse=[&](UINT msg,int x,int y,WPARAM flags=0){
        LPARAM pos=MAKELPARAM(std::lround((x-500)*scale+r.right*.5f),std::lround((y-343)*scale+r.bottom*.5f));
        SendMessageW(window,msg,flags,pos);
    };
    mouse(WM_LBUTTONDOWN,517,381);mouse(WM_LBUTTONUP,517,381);
    CHECK(forge::address(t.note).piece==forge::BassDrum && t.velocity>.9f);
    mouse(WM_LBUTTONDOWN,517,381,MK_SHIFT);mouse(WM_LBUTTONUP,517,381);
    CHECK(forge::address(t.note).piece==forge::BassDrum && t.velocity<.4f);
    mouse(WM_MBUTTONDOWN,517,381);mouse(WM_MOUSEMOVE,410,480);mouse(WM_MBUTTONUP,410,480);
    UpdateWindow(window);
    mouse(WM_LBUTTONDOWN,931,32);mouse(WM_LBUTTONUP,931,32);UpdateWindow(window);
    mouse(WM_LBUTTONDOWN,62,608);mouse(WM_MOUSEMOVE,62,660);mouse(WM_LBUTTONUP,62,660);
    float v;CHECK(t.gestures==1 && t.ends==1 && t.api->get(t.kit,1101,&v)==AY_OK && v<.75f);
    mouse(WM_LBUTTONDOWN,456,30);mouse(WM_LBUTTONUP,456,30);
    mouse(WM_LBUTTONDOWN,62,608);mouse(WM_MOUSEMOVE,62,558);SendMessageW(window,WM_KEYDOWN,VK_ESCAPE,0);
    CHECK(t.cancels==1 && t.api->get(t.kit,1106,&v)==AY_OK && v==.5f);
    SendMessageW(window,WM_CLOSE,0,0);CHECK(!ed->visible(handle));CHECK(ed->show(handle));
    ed->close(handle);ed->close(handle);ed->destroy(handle);t.api->destroy(t.kit);
    FreeLibrary(uiLib);FreeLibrary(dspLib);
    std::puts("Win32 preview, velocity, camera interaction, controls, cancel and close/reopen OK");
}
