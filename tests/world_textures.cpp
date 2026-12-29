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

static GLuint queued=0;
static BOOL outcome=FALSE;
static BOOL WINAPI observe_swap(HDC){
    assert(page_retirement.pending(queued)&&glIsTexture(queued));
    return outcome;
}

// The game streams a page and a filter target through four texture units.
// Check the driver's state independently of the renderer's tracking.
static void check_world_deletes(){
    binding_tracking=own_texture_state=parameter_cache_enabled=glew_state::installed=true;
    hd_pack_installed=true;td::hd_state=0; // retain uploads without a pack on disk
    page_retirement={};page_retirement.in_world=true;
    auto bind=[](int unit,GLuint id){
        pActiveTexture(GL_TEXTURE0+unit);bind_texture_hook(GL_TEXTURE_2D,id);
    };
    for(int unit=0;unit<4;++unit)bind(unit,0);
    auto check=[](int unit,GLuint id){
        pActiveTexture(GL_TEXTURE0+unit);
        GLint actual=-1;glGetIntegerv(GL_TEXTURE_BINDING_2D,&actual);
        assert(actual==GLint(id)&&active_binding()==actual);
    };
    std::vector<BYTE> page(256*256*4,87);
    auto make=[&](int side){
        GLuint id=0;gen_textures_hook(1,&id);assert(id);
        bind(0,id);
        tex_image_hook(GL_TEXTURE_2D,0,GL_RGBA8,side,side,0,GL_BGRA,GL_UNSIGNED_BYTE,
                       side==256?page.data():nullptr);
        return id;
    };
    const GLuint other=make(16),target=make(512),source=make(256);
    bound_texture_parameters(source);
    assert(parameter_cache.count(source)&&td::hd_last.count(source));
    bind(1,target);bind(3,source);bind(2,other);
    GLuint sparse[256]{};
    delete_textures_hook(256,sparse);
    assert(!page_retirement.pending(0)&&texture_exists(source)&&texture_exists(target));
    sparse[37]=source;sparse[255]=target;
    delete_textures_hook(256,sparse);
    GLint active=0;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    assert(active==GL_TEXTURE2);
    check(0,0);check(1,0);check(2,other);check(3,0);
    assert(!parameter_cache.count(source)&&!td::hd_last.count(source));
    for(GLuint id:{source,target}){
        assert(page_retirement.pending(id)&&glIsTexture(id));
        assert(!texture_exists(id)&&!engine_is_texture(id));
    }

    // A missing context must leave the pending names intact for the owner.
    HDC old_dc=wglGetCurrentDC();
    HGLRC old_context=wglGetCurrentContext();
    assert(wglMakeCurrent(nullptr,nullptr));
    page_retirement.flush();
    assert(page_retirement.pending(source)&&page_retirement.pending(target));
    assert(wglMakeCurrent(old_dc,old_context));

    // Rebinding an explicitly chosen name must create a fresh texture.
    // The old queued delete must never destroy the replacement.
    bind(0,source);
    GLint width=-1;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
    assert(width==0&&!page_retirement.pending(source));
    const BYTE marker[4]={19,73,118,255};
    tex_image_hook(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,marker);
    page_retirement.flush();check(0,source);
    assert(texture_exists(source)&&!glIsTexture(target));
    BYTE pixel[4]{};glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    assert(!memcmp(marker,pixel,sizeof(pixel)));
    delete_textures_hook(1,&source);delete_textures_hook(1,&other);
    assert(!glIsTexture(source)&&!glIsTexture(other)); // non-world sizes

    // A new base image can repurpose a page while the menu is open.
    const GLuint repurposed=make(256);
    page_retirement.in_world=false;
    tex_image_hook(GL_TEXTURE_2D,0,GL_RGBA8,16,16,0,GL_BGRA,GL_UNSIGNED_BYTE,nullptr);
    page_retirement.in_world=true;
    delete_textures_hook(1,&repurposed);
    assert(!page_retirement.pending(repurposed)&&!glIsTexture(repurposed));
    const GLuint copied=make(512);
    copy_tex_hook(GL_TEXTURE_2D,0,GL_RGBA8,0,0,16,16,0);
    delete_textures_hook(1,&copied);
    assert(!page_retirement.pending(copied)&&!glIsTexture(copied));

    const GLuint repeated=make(256);
    const GLuint twice[2]={repeated,repeated};
    delete_textures_hook(2,twice);delete_textures_hook(1,&repeated);
    assert(!texture_exists(repeated));
    page_retirement.flush();assert(!glIsTexture(repeated));

    // Deletion has to detach the active target before any later swap.
    GLuint fbo=0;pGenFramebuffers(1,&fbo);pBindFramebuffer(GL_FRAMEBUFFER,fbo);
    const GLuint attached=make(512);
    pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,attached,0);
    assert(color_attachment(fbo)==GLint(attached));
    delete_textures_hook(1,&attached);
    assert(!page_retirement.pending(attached)&&!glIsTexture(attached));
    assert(color_attachment(fbo)==0);

    // A delete while this FBO is dormant leaves its attachment intact.
    // Rebinding it for drawing before the flush must not change that rule.
    const GLuint dormant=make(512);
    pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,dormant,0);
    assert(pCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    pBindFramebuffer(GL_FRAMEBUFFER,0);
    delete_textures_hook(1,&dormant);assert(page_retirement.pending(dormant));
    pBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
    page_retirement.flush();
    GLint draw=-1,read=-1;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&read);
    assert(draw==GLint(fbo)&&read==0&&!glIsTexture(dormant));
    assert(pCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    const GLuint split=make(256);
    delete_textures_hook(1,&split);assert(!glIsTexture(split));
    pBindFramebuffer(GL_FRAMEBUFFER,0);pDeleteFramebuffers(1,&fbo);

    // A driver stall deleting pages should happen after the actual swap.
    // A failed swap must also release the batch, as must a skipped swap.
    const auto saved_swap=real_swap;
    real_swap=observe_swap;
    for(BOOL result:{FALSE,TRUE}){
        outcome=result;
        queued=make(256);delete_textures_hook(1,&queued);
        page_retirement.in_world=false;
        assert(timed_swap(old_dc)==result);
        assert(!page_retirement.pending(queued)&&!glIsTexture(queued));
        page_retirement.in_world=true;
    }
    real_swap=saved_swap;
    queued=make(256);delete_textures_hook(1,&queued);
    assert(page_retirement.pending(queued));
    page_retirement.in_world=false;
    {PageRetirement::Update next;}
    assert(!page_retirement.pending(queued)&&!glIsTexture(queued));
    page_retirement.in_world=true;

    // Cross the 128-name limit in one frame, then drain the batch.
    GLuint retired[129]{};
    for(auto& id:retired){
        id=make(256);delete_textures_hook(1,&id);
        assert(!texture_exists(id));
    }
    page_retirement.flush();
    for(GLuint id:retired)assert(!page_retirement.pending(id)&&!glIsTexture(id));
    assert(glGetError()==GL_NO_ERROR);
}
int main(){
    HWND window=CreateWindowA("STATIC","World texture reuse",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC dc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(dc,ChoosePixelFormat(dc,&fmt),&fmt)&&wglMakeCurrent(dc,wglCreateContext(dc))&&initialize_gl());
    check_edges();check_attachment();check_world_deletes();
    puts("World texture sampling, dirty mipmaps, GL pixels, attachments and batched deletion passed.");
}
