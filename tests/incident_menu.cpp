#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;
namespace form=incident_report;
namespace panel=retro_panel;
namespace ui=retro_panel_draw;

int main(){
    incident_history::History history;
    for(unsigned i=0;i<190;++i){
        state_frame=i;
        current.mode=1;
        current.travel=i==185?Frame::Travel::fade:Frame::Travel::none;
        history.observe(i*16,1.+i/60.);
    }
    const auto changes=history.describe(190*16);
    assert(history.count==180&&changes.find("80 185 1 1 2 ")!=std::string::npos);
    assert(changes.find("64 186 1 1 0 ")!=std::string::npos);
    assert(changes.find("179 intervals, 60.0 FPS, worst 16.67 ms, 0 over 20 ms")!=std::string::npos);
    state_frame=500;history.observe(3100,5.);
    state_frame=501;history.observe(3140,5.04);
    assert(history.describe(3150).find("worst 40.00 ms, 1 over 20 ms")!=std::string::npos);
    assert(history.describe(8000).find("Recent timing")==std::string::npos);
    assert(history.describe(8000).find("185 ")==std::string::npos);
    for(int height:{480,720,800,1080,2160})for(int zoom:{70,100,130,150}){
        display_settings.menu_scale=zoom;
        const auto pos=ui::place(panel::Section::Display,false,height*16/9,height,48);
        assert(pos.canvas_height>=208&&pos.y>=0);
        const int footer=pos.canvas_height-ui::footer_height-2;
        for(auto id:panel::display_order){
            const int y=ui::DisplayRows(id,footer).y(id);
            assert(y>=ui::first_y&&y+ui::display_row<=footer-5);
        }
    }
    HWND window=CreateWindowW(L"STATIC",L"Report editor",WS_POPUP,0,0,1280,720,
                              nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    HDC device=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(device,ChoosePixelFormat(device,&fmt),&fmt)&&
           wglMakeCurrent(device,wglCreateContext(device))&&initialize_gl());
    wchar_t folder[MAX_PATH],path[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,folder)&&GetTempFileNameW(folder,L"f8r",0,path));
    auto& filter=display_settings.retro;
    accessibility_test=true;
    display_settings.menu_scale=150;
    panel::poll(window,path,filter);
    static int sends=0;
    panel::report_action=[](){++sends;};
    auto key=[&](UINT k){SendMessageW(window,WM_KEYDOWN,k,0);SendMessageW(window,WM_KEYUP,k,0);};
    auto type=[&](wchar_t c){SendMessageW(window,WM_CHAR,c,0);};
    panel::Pad pad;
    ULONGLONG tick=0;
    auto tap=[&](WORD button){
        panel::pad_input(pad,0,button,++tick,path,filter);
        panel::pad_input(pad,0,0,++tick,path,filter);
    };
    auto draw=[&](){
        int w=0,h=0;
        assert(begin_retro_frame(device,w,h));
        assert(ui::last_report_revision==form::revision);
        assert(SwapBuffers(device));retro_display::end_window(true,false,w,h);
    };
    key(VK_F8);
    assert(panel::open&&form::draft.pending);
    draw();
    auto& d=form::draft;
    assert(!d.pending&&d.has_picture&&d.details.find("Scene field")!=std::string::npos);
    const auto snapshot=d.details;
    current.mode=6;
    // The report editor also works when the engine hooks are unavailable.
    assert(!panel::gameplay_available());
    for(auto id:panel::display_order){
        if(id==panel::HDAnimations){
            assert(!panel::editable(display_settings.retro,id));
            continue;
        }
        assert(panel::selected()==id);
        if(id==panel::LocalReport)break;
        key(VK_DOWN);
    }
    assert(panel::selected()==panel::LocalReport);
    key(VK_RIGHT);assert(!form::visible());
    tap(XINPUT_GAMEPAD_A);
    assert(form::typing()&&!d.include_save&&d.include_picture&&panel::capture_pad);
    // Do not attach any real save or write to AppData in this UI test.
    d.disk={};
    draw();
    const auto before=form::revision;
    type('A');type('B');type('C');key(VK_LEFT);key(VK_BACK);type('b');key(VK_END);
    type(0xd83d);type(0xdd0e);key(VK_BACK);
    assert(d.text==L"AbC"&&d.caret==3&&form::revision!=before);
    key(VK_HOME);key(VK_DELETE);key(VK_END);
    assert(d.text==L"bC");
    tap(XINPUT_GAMEPAD_RIGHT_SHOULDER);
    assert(panel::page==panel::Section::Display&&panel::row==panel::LocalReport);
    for(size_t n=0;n<form::limit;++n)form::character(n%61==60?L'\n':L'x');
    assert(d.text.size()==form::limit);
    draw();
    assert(d.details==snapshot);
    tap(XINPUT_GAMEPAD_DPAD_DOWN);assert(d.option==form::picture);
    tap(XINPUT_GAMEPAD_A);assert(!d.include_picture);
    key(VK_DOWN);assert(d.option==form::save);
    key(VK_DOWN);key(VK_RETURN);
    assert(!form::visible()&&!d.writing&&d.text.empty());
    key(VK_RETURN);type('Z');key(VK_RETURN);type('\r');
    assert(d.text==L"Z"&&d.option==form::save&&!d.writing);
    tap(XINPUT_GAMEPAD_A);assert(d.writing);
    form::finish({},{});assert(d.error&&d.text==L"Z"&&form::visible());
    draw();
    tap(XINPUT_GAMEPAD_B);
    assert(!form::visible()&&panel::open&&panel::capture_pad&&sends==0&&!panel::dirty);
    key(VK_ESCAPE);assert(!panel::open&&d.text.empty()&&d.details.empty());
    key(VK_F8);draw();assert(d.details!=snapshot);
    key(VK_ESCAPE);
    assert(DeleteFileW(path));
    const auto rc=wglGetCurrentContext();
    assert(wglMakeCurrent(nullptr,nullptr)&&wglDeleteContext(rc));
    ReleaseDC(window,device);DestroyWindow(window);
    puts("Local menu, recent transitions, pre-menu capture, editing, gamepad and cancellation passed.");
}
