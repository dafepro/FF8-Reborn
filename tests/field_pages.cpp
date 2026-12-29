#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>
using namespace geo;

static GLuint queued=0;
static BOOL WINAPI observe_swap(HDC){
    assert(page_retirement.field_batch&&page_retirement.pending(queued)&&glIsTexture(queued));
    return TRUE;
}

int main(){
    HWND window=CreateWindowA("STATIC","Field page retirement",WS_POPUP,0,0,64,64,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC hdc=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(hdc,ChoosePixelFormat(hdc,&fmt),&fmt)&&wglMakeCurrent(hdc,wglCreateContext(hdc))&&initialize_gl());
    std::vector<BYTE> module(engine_layout->image_size);
    BYTE* mode=static_cast<BYTE*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    assert(mode);BYTE obj[4096]{};
    engine=world_bindings::observed_engine=reinterpret_cast<HMODULE>(module.data());
    auto table=reinterpret_cast<DWORD*>(module.data()+engine_layout->guest_pages);
    table[engine_layout->mode>>12]=DWORD(uintptr_t(mode));
    table[engine_layout->main_object>>12]=DWORD(uintptr_t(obj));
    auto scene=[&](unsigned short n){
        memcpy(mode+(engine_layout->mode&4095),&n,2);
        page_retirement.presented_mode=game_mode();
        assert(page_retirement.presented_mode==n);
    };
    auto bind=world_bindings::bind; auto erase=world_bindings::erase;
    memcpy(module.data()+engine_layout->framebuffer_bind,&bind,sizeof(bind));
    memcpy(module.data()+engine_layout->framebuffer_delete,&erase,sizeof(erase));
    binding_tracking=own_texture_state=parameter_cache_enabled=glew_state::installed=true;
    world_bindings::installed=engine_pushes_observed=true;
    hd_pack_installed=true;texture_dump::hd_state=0;

    auto use=[](int unit,GLuint id){pActiveTexture(GL_TEXTURE0+unit);bind_texture_hook(GL_TEXTURE_2D,id);};
    for(int j=0;j<4;++j)use(j,0);
    std::vector<BYTE> pixels(256*256*4,127);
    auto make=[&](int size){
        GLuint id=0;gen_textures_hook(1,&id);assert(id);
        use(0,id);
        tex_image_hook(GL_TEXTURE_2D,0,GL_RGBA8,size,size,0,GL_BGRA,GL_UNSIGNED_BYTE,
                       size==256?pixels.data():nullptr);
        assert(glIsTexture(id));
        return id;
    };
    auto immediate=[](GLuint id){
        delete_textures_hook(1,&id);
        assert(!page_retirement.pending(id)&&!glIsTexture(id));
    };

    for(auto mode:{2,3,6}){
        scene(mode);assert(!page_retirement.in_field());immediate(make(256));immediate(make(512));
    }
    scene(1);assert(page_retirement.in_field()&&!page_retirement.in_world);
    for(bool* observed:{&engine_pushes_observed,&world_bindings::installed,&binding_tracking,&own_texture_state,&parameter_cache_enabled}){
        GLuint id=make(256);*observed=false;
        assert(!page_retirement.in_field());immediate(id);
        id=make(512);*observed=true;immediate(id);
    }
    immediate(make(768));
    GLuint f=make(256);scene(3);immediate(f);
    GLuint battle=make(256);scene(1);immediate(battle);
    f=make(256);page_retirement.in_world=true;immediate(f);
    GLuint map=make(512);page_retirement.in_world=false;immediate(map);

    const GLuint page=make(256),target=make(512);
    use(1,page);use(2,target);use(3,page);
    GLuint names[256]{};names[1]=page;names[54]=target;
    delete_textures_hook(256,names);
    assert(page_retirement.field_batch&&page_retirement.count==2);
    for(auto id:{page,target}){
        assert(page_retirement.pending(id)&&glIsTexture(id)&&!texture_exists(id)&&!engine_is_texture(id));
    }
    GLint active=0;glGetIntegerv(GL_ACTIVE_TEXTURE,&active);assert(active==GL_TEXTURE3);
    for(int j=0;j<4;++j){
        pActiveTexture(GL_TEXTURE0+j);GLint actual=-1;glGetIntegerv(GL_TEXTURE_BINDING_2D,&actual);
        assert(actual==0&&active_binding()==0);
    }
    use(0,page);
    GLint width=-1;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
    assert(width==0&&!page_retirement.count&&!page_retirement.field_batch&&!glIsTexture(target));
    immediate(page);

    GLuint fbo=0;pGenFramebuffers(1,&fbo);pBindFramebuffer(GL_FRAMEBUFFER,fbo);
    GLuint attached=make(512);
    pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,attached,0);
    assert(color_attachment(fbo)==GLint(attached));immediate(attached);assert(color_attachment(fbo)==0);
    pBindFramebuffer(GL_READ_FRAMEBUFFER,0);
    immediate(make(256));
    pBindFramebuffer(GL_FRAMEBUFFER,0);pDeleteFramebuffers(1,&fbo);

    queued=make(256);delete_textures_hook(1,&queued);
    const auto saved=real_swap;real_swap=observe_swap;
    engine=nullptr;
    assert(timed_swap(hdc)&&!page_retirement.field_batch&&!page_retirement.pending(queued)&&!glIsTexture(queued));
    real_swap=saved;
    // Exit to title can unmap the guest page between the final menu
    // presentation and GL teardown. Even a cached region check is stale.
    engine=reinterpret_cast<HMODULE>(module.data());
    ++memory_frame;scene(1);
    GLuint last=make(256);
    scene(6);
    DWORD old=0;
    assert(VirtualProtect(mode,4096,PAGE_NOACCESS,&old));
    immediate(last);
    assert(VirtualFree(mode,0,MEM_RELEASE));
    engine=nullptr;
    assert(glGetError()==GL_NO_ERROR);
    puts("Field page retirement, observer fallback, bindings, name reuse, FBO ownership, mode isolation and post-swap deletion passed.");
}
