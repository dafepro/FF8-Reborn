#define GEO_TEST
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;

static void check_steps(){
    Frame scene;scene.mode=1;scene.travel=Frame::Travel::scene;
    engine_rate::field_camera::Sample camera{};
    camera.valid=true;
    // One eighth of a field unit per tick through both signs, including
    // crossings where the original field has a whole 4.82 pixel jump.
    for(int width:{960,1543,3086}){
        const int height=int(std::lround(width*.75));
        double last_x=0,last_y=0;
        for(int sub=-128;sub<=128;++sub){
            const int native=sub/8;
            camera.dx=native-sub/8.f;camera.dy=-camera.dx;
            const auto shift=field_scroll::position(scene,width,height,camera);
            assert(shift.follow);
            double x=-native*width/320.+shift.x,y=native*height/240.+shift.y;
            assert(std::abs(x+sub*width/2560.)<=.501&&std::abs(y-sub*height/1920.)<=.501);
            if(sub>-128){
                assert(std::abs(x-last_x)<=1.+width/2560.);
                assert(std::abs(y-last_y)<=1.+height/1920.);
            }
            last_x=x;last_y=y;
        }
    }
    camera.dx=.875f;camera.dy=-.875f;
    auto fit=[&](){return field_scroll::position(scene,1543,1157,camera);};
    assert(fit().x==4&&fit().y==-4);
    camera.valid=false;assert(!fit().follow);camera.valid=true;
    camera.dx=2.f;assert(!fit().follow);camera.dx=.5f;
    scene.field_movie=true;assert(!fit().follow);scene.field_movie=false;
    scene.opening=Frame::Opening::save_menu;assert(!fit().follow);scene.opening=Frame::Opening::none;
    scene.menu_edge=5;assert(!fit().follow);scene.menu_edge=0;
    scene.travel=Frame::Travel::fade;assert(!fit().follow);scene.travel=Frame::Travel::scene;
    scene.layout_override=6;assert(!fit().follow);scene.layout_override=-1;
    for(int mode:{0,2,3,6}){scene.mode=mode;assert(!fit().follow);}
}
static void check_blit(){
    Surface source,target;
    resize(source,640,480,false,true);resize(target,800,448,false,true);
    pBindFramebuffer(GL_FRAMEBUFFER,source.fbo);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);glReadBuffer(GL_COLOR_ATTACHMENT0);
    glDisable(GL_SCISSOR_TEST);glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    // A synthetic bright field, black letterbox, and a red reference point.
    glEnable(GL_SCISSOR_TEST);glScissor(0,16,640,448);
    glClearColor(0,1,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glScissor(320,240,1,1);glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST);
    std::vector<BYTE> pixels(800*448*4);
    for(int dx:{-2,0,2})for(int dy:{-2,0,2}){
        pBindFramebuffer(GL_DRAW_FRAMEBUFFER,target.fbo);glDrawBuffer(GL_COLOR_ATTACHMENT0);
        glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        pBindFramebuffer(GL_READ_FRAMEBUFFER,source.fbo);glReadBuffer(GL_COLOR_ATTACHMENT0);
        field_scroll::paint(0,0,640,480,80,-16,640,480,448,{dx,dy,true});
        assert(!glIsEnabled(GL_SCISSOR_TEST));
        pBindFramebuffer(GL_READ_FRAMEBUFFER,target.fbo);glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0,0,800,448,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        for(int y=0;y<448;++y)for(int x=0;x<800;++x){
            BYTE* p=pixels.data()+4*(y*800+x);
            const bool marker=x==400+dx&&y==224+dy;
            assert(p[0]==(marker?255:0)&&p[1]==(!marker&&x>=80&&x<720?255:0));
        }
    }
    assert(glGetError()==GL_NO_ERROR);
    pBindFramebuffer(GL_FRAMEBUFFER,0);release(source);release(target);
}
int main(){
    check_steps();
    HWND window=CreateWindowA("STATIC","Field scrolling",WS_POPUP,0,0,640,480,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR format{sizeof(format),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    demand(SetPixelFormat(dc,ChoosePixelFormat(dc,&format),&format)&&wglMakeCurrent(dc,wglCreateContext(dc))&&initialize_gl(),"OpenGL context");
    check_blit();
    puts("Field follow steps, placement, fixed borders, clipped edges and layout exclusions passed.");
}
