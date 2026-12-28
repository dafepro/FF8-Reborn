#define GEO_TEST
#include "../src/geometry.cpp"

using namespace geo;
namespace shot=incident_frame;

static GLint get(GLenum name){
    GLint result=0;glGetIntegerv(name,&result);return result;
}
static void check(const std::vector<unsigned char>& bytes,int w,int h){
    BITMAPFILEHEADER file{};BITMAPINFOHEADER info{};
    const size_t stride=(3*w+3)&~3;
    demand(bytes.size()==54+stride*h,"BMP size or padding");
    memcpy(&file,bytes.data(),sizeof(file));
    memcpy(&info,bytes.data()+sizeof(file),sizeof(info));
    demand(file.bfType==0x4d42&&file.bfOffBits==54&&file.bfSize==bytes.size(),"BMP file header");
    demand(info.biSize==40&&info.biWidth==w&&info.biHeight==h&&info.biSizeImage==stride*h&&
           info.biCompression==BI_RGB&&info.biBitCount==24&&info.biPlanes==1,"BMP image header");
    const auto bottom=bytes.data()+file.bfOffBits,top=bottom+stride*(h-1);
    demand(bottom[0]==0&&bottom[1]==0&&bottom[2]==255,"expected red at bottom left");
    demand(top[0]==0&&top[1]==255&&top[2]==0,"expected green at top left");
}
int main(){
    demand(shot::bmp().empty(),"no context");
    HWND window=CreateWindowA("STATIC","Local report",WS_POPUP,0,0,2560,1440,
                              nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC drawable=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    demand(SetPixelFormat(drawable,ChoosePixelFormat(drawable,&fmt),&fmt)&&
           wglMakeCurrent(drawable,wglCreateContext(drawable))&&initialize_gl(),"OpenGL");
    Surface other;resize(other,32,32,false);
    GLuint buffers[2]{};pGenBuffers(2,buffers);
    pBindBuffer(GL_PIXEL_PACK_BUFFER,buffers[0]);pBindBuffer(GL_PIXEL_UNPACK_BUFFER,buffers[1]);
    glPixelStorei(GL_PACK_ALIGNMENT,8);glPixelStorei(GL_PACK_ROW_LENGTH,77);
    glPixelStorei(GL_PACK_SKIP_ROWS,2);glPixelStorei(GL_PACK_SKIP_PIXELS,3);
    glPixelTransferf(GL_RED_SCALE,.5f);
    for(const auto dims:{std::array<int,4>{641,359,641,359},{2560,1440,1920,1080},{2560,1080,1920,810},{1280,1440,960,1080}}){
        const auto [w,h,cw,ch]=dims;
        pBindFramebuffer(GL_FRAMEBUFFER,0);glReadBuffer(GL_FRONT);glDrawBuffer(GL_BACK);
        glDisable(GL_SCISSOR_TEST);glClearColor(1,0,0,1);glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);glScissor(0,h/2,w,h-h/2);glClearColor(0,1,0,1);glClear(GL_COLOR_BUFFER_BIT);
        pBindFramebuffer(GL_READ_FRAMEBUFFER,other.fbo);
        shot::capture(w,h);
        demand(get(GL_READ_FRAMEBUFFER_BINDING)==GLint(other.fbo)&&get(GL_DRAW_FRAMEBUFFER_BINDING)==0&&
               glIsEnabled(GL_SCISSOR_TEST),"capture changed target or scissor");
        // Simulate drawing the menu after the snapshot.
        glDisable(GL_SCISSOR_TEST);glClearColor(0,0,1,1);glClear(GL_COLOR_BUFFER_BIT);
        check(shot::bmp(),cw,ch);
        GLfloat scale=0;glGetFloatv(GL_RED_SCALE,&scale);
        demand(get(GL_READ_FRAMEBUFFER_BINDING)==GLint(other.fbo)&&get(GL_DRAW_FRAMEBUFFER_BINDING)==0&&
               get(GL_PACK_ALIGNMENT)==8&&get(GL_PACK_ROW_LENGTH)==77&&get(GL_PACK_SKIP_ROWS)==2&&
               get(GL_PACK_SKIP_PIXELS)==3&&get(GL_PIXEL_PACK_BUFFER_BINDING)==GLint(buffers[0])&&
               get(GL_PIXEL_UNPACK_BUFFER_BINDING)==GLint(buffers[1])&&scale==.5f,"readback changed game state");
        pBindFramebuffer(GL_FRAMEBUFFER,0);
        demand(get(GL_READ_BUFFER)==GL_FRONT&&get(GL_DRAW_BUFFER)==GL_BACK&&glGetError()==GL_NO_ERROR,"window GL state");
    }
    shot::invalidate();demand(shot::bmp().empty(),"previous visit");
    shot::capture(256,256);shot::capture(0,0);demand(shot::bmp().empty(),"invalid size retained a previous shot");
    shot::capture(256,256);
    const HGLRC rc=wglGetCurrentContext();
    demand(wglMakeCurrent(nullptr,nullptr)&&shot::bmp().empty(),"detached context");
    demand(wglDeleteContext(rc),"delete context");
    shot::context_lost();demand(!shot::frame.fbo&&shot::bmp().empty(),"stale surface");
    ReleaseDC(window,drawable);DestroyWindow(window);
    puts("Local report frame, bitmap, GL state and context lifecycle passed.");
}
