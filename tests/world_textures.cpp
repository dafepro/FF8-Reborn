#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;
namespace td=texture_dump;

// Two texture names can carry the same packed map pixels with different
// edge rules. Draw outside [0,1] so stale wrapping changes a visible pixel.
static void check_edges(){
    GLuint ids[2];glGenTextures(2,ids);
    std::vector<BYTE> image(256*256*4,255);
    for(int y=0;y<256;++y)for(int x=0;x<256;++x){
        BYTE* p=&image[(256*y+x)*4];p[0]=0;p[1]=x>=128?255:0;p[2]=x<128?255:0;
    }
    td::HdKnown info{};info.layout=13;info.pasted=32;
    std::fill_n(info.tiles,256,0xffffffffu);
    auto upload=[&](GLuint id){
        glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_BGRA,GL_UNSIGNED_BYTE,image.data());
        info.content=td::hd_content(image.data(),1024);
        td::hd_last[id]={std::make_shared<std::vector<BYTE>>(image),info.content};
    };
    auto set=[](GLuint id,GLint wrap,GLint filter){
        glBindTexture(GL_TEXTURE_2D,id);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,wrap);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,wrap);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,filter);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,filter);
    };
    glEnable(GL_TEXTURE_2D);glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_REPLACE);
    glViewport(0,0,32,32);glReadBuffer(GL_BACK);glDrawBuffer(GL_BACK);
    auto draw=[&](GLuint id,GLint wrap,GLint filter){
        glBindTexture(GL_TEXTURE_2D,id);
        const GLuint copy=td::hd_direct_page(id,&info);
        assert(copy&&copy!=id);
        const auto params=texture_parameters();
        assert(params.wrap_s==wrap&&params.wrap_t==wrap&&params.mag_filter==filter);
        if(filter==GL_NEAREST)assert(params.min_filter==GL_NEAREST);
        glTexCoord2f(1.25f,.25f);glRectf(-1,-1,1,1);
        BYTE c[4];glReadPixels(16,16,1,1,GL_RGBA,GL_UNSIGNED_BYTE,c);
        if(wrap==GL_REPEAT)assert(c[0]==255&&c[1]==0);
        else assert(c[0]==0&&c[1]==255);
        assert(glGetError()==GL_NO_ERROR);return copy;
    };
    upload(ids[0]);set(ids[0],GL_REPEAT,GL_LINEAR);
    const GLuint first=draw(ids[0],GL_REPEAT,GL_LINEAR);
    upload(ids[1]);set(ids[1],GL_CLAMP_TO_EDGE,GL_NEAREST);
    for(int i=0;i<6;++i){
        assert(draw(ids[1],GL_CLAMP_TO_EDGE,GL_NEAREST)==first);
        assert(draw(ids[0],GL_REPEAT,GL_LINEAR)==first);
    }
    assert(td::hd_direct_updates==0);
    // Dirty a tile under nearest filtering, then switch the same name to
    // smooth sampling. The old lower-resolution levels must not reappear.
    for(int y=16;y<32;++y)for(int x=16;x<32;++x){
        BYTE* p=&image[(256*y+x)*4];p[0]=255;p[2]=0;
    }
    upload(ids[1]);assert(draw(ids[1],GL_CLAMP_TO_EDGE,GL_NEAREST)==first);
    set(ids[1],GL_REPEAT,GL_LINEAR);assert(draw(ids[1],GL_REPEAT,GL_LINEAR)==first);
    assert(td::hd_direct_updates==1&&td::hd_direct_made==1);
    if(td::mipmap_proc()){
        assert(td::hd_direct.at(info.layout).levels);
        std::vector<BYTE> mip(512*512*4);
        glGetTexImage(GL_TEXTURE_2D,1,GL_RGBA,GL_UNSIGNED_BYTE,mip.data());
        assert(mip[(48*512+48)*4+2]==255&&mip[(48*512+48)*4]==0);
    }
    assert(glGetError()==GL_NO_ERROR);
    glDisable(GL_TEXTURE_2D);
}

static void check_attachment(){
    GLuint fbo=0,ids[2];pGenFramebuffers(1,&fbo);glGenTextures(2,ids);
    pBindFramebuffer(GL_FRAMEBUFFER,fbo);
    auto attach=[&](GLuint id){
        glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,32,32,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,id,0);
        assert(color_attachment(fbo)==GLint(id)&&attachment_cache.known);
    };
    attach(ids[0]);
    delete_textures_hook(1,&ids[0]); // GL implicitly detaches from the bound FBO
    assert(!attachment_cache.known);
    attach(ids[1]);forget_target_shapes();
    assert(!attachment_cache.known);
    pBindFramebuffer(GL_FRAMEBUFFER,0);pDeleteFramebuffers(1,&fbo);
    glDeleteTextures(1,&ids[1]);assert(glGetError()==GL_NO_ERROR);
}
int main(){
    HWND window=CreateWindowA("STATIC","World texture reuse",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(dc,ChoosePixelFormat(dc,&fmt),&fmt)&&wglMakeCurrent(dc,wglCreateContext(dc))&&initialize_gl());
    check_edges();check_attachment();
    puts("World texture sampling, dirty mipmaps, GL pixels and attachment lifetime passed.");
}
