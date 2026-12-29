// Exercise the real GL paths across in-process Exit, without any game assets.
#define GEO_TEST
#undef NDEBUG
#include "../src/geometry.cpp"
#include <cassert>

using namespace geo;
namespace td=texture_dump;
namespace bg=td::bg;

static GLuint copy_shader(){
    const auto shader=(PFNGLCREATESHADERPROC)wglGetProcAddress("glCreateShader");
    const auto source=(PFNGLSHADERSOURCEPROC)wglGetProcAddress("glShaderSource");
    const auto compile=(PFNGLCOMPILESHADERPROC)wglGetProcAddress("glCompileShader");
    const auto program=(PFNGLCREATEPROGRAMPROC)wglGetProcAddress("glCreateProgram");
    const auto attach=(PFNGLATTACHSHADERPROC)wglGetProcAddress("glAttachShader");
    const auto link=(PFNGLLINKPROGRAMPROC)wglGetProcAddress("glLinkProgram");
    const char* fragment="#version 120\nuniform sampler2D tex; uniform vec4 params;\n"
        "void main(){gl_FragColor=texture2D(tex,gl_TexCoord[0].xy)+vec4(params.w);}";
    const GLuint fs=shader(GL_FRAGMENT_SHADER),result=program();
    source(fs,1,&fragment,nullptr);compile(fs);attach(result,fs);link(result);
    GLint linked=0;pGetProgramiv(result,GL_LINK_STATUS,&linked);assert(linked);
    recognized[result]=true;
    return result;
}
static void texture(GLuint id,int side,const BYTE* pixels=nullptr){
    glBindTexture(GL_TEXTURE_2D,id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,side,side,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels);
}
static void check(GLuint id,int side,BYTE value){
    glBindTexture(GL_TEXTURE_2D,id);
    GLint w=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&w);assert(w==side);
    std::vector<BYTE> pixels(size_t(side)*side*4);
    glGetTexImage(GL_TEXTURE_2D,0,GL_BGRA,GL_UNSIGNED_BYTE,pixels.data());
    assert(glGetError()==GL_NO_ERROR);
    assert(pixels[0]==value&&pixels[pixels.size()-4]==value);
}
static void pages(GLuint fbo,GLuint source,GLuint target,std::vector<BYTE> page){
    // Mark the page as recognized without providing a pack. All its tiles use
    // the same base interpolation as the uncovered part of a mixed HD page.
    td::hd_state=1;
    const uint64_t key=td::hd_content(page.data(),256*4);
    auto& info=td::hd_seen[key];info.content=key;info.pasted=td::HD_FEWEST;
    std::fill_n(info.tiles,256,0xffffffffu);
    std::vector<BYTE> padded(264*256*4,13);
    for(int y=0;y<256;++y)memcpy(padded.data()+y*264*4,page.data()+y*256*4,256*4);
    glBindTexture(GL_TEXTURE_2D,source);glPixelStorei(GL_UNPACK_ROW_LENGTH,264);
    const auto upload=[&]{
        tex_image_hook(GL_TEXTURE_2D,0,GL_RGBA8,256,256,0,GL_BGRA,GL_UNSIGNED_BYTE,padded.data());
    };
    upload();const auto saved=td::hd_last.at(source).bytes;
    const auto repeats=world_cost.tick.repeats;
    padded[256*4]^=1;upload(); // padding is not part of the image
    assert(td::hd_last.at(source).bytes==saved&&*saved==page);
    assert(world_cost.tick.repeats==repeats+1&&td::hd_last.at(source).content==key);
    pBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
    pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,target,0);
    pUseProgram(td::hd_filter_program);glViewport(0,0,512,512);
    const unsigned before=td::hd_readbacks,reused=td::hd_reused_uploads;
    {td::FilterPass pass;assert(pass.resized&&!pass.skip);}
    assert(td::hd_readbacks==before&&td::hd_reused_uploads==reused+1);
    check(td::hd_cache.at(key).texture,td::HD,page[0]);
    glBindTexture(GL_TEXTURE_2D,source);
    padded[0]=BYTE(page[0]+1);upload();
    assert(td::hd_last.at(source).bytes!=saved&&td::hd_last.at(source).bytes->front()==padded[0]);
    assert(td::hd_last.at(source).content!=key);
    assert(*td::hd_pairs.at(target).page==page);
    assert(!td::hd_uploaded_page(source,key));
    const auto interleaved=world_cost.tick.interleaved;
    padded[0]=page[0];upload();
    assert(world_cost.tick.interleaved==interleaved+1&&td::hd_last.at(source).bytes==saved);
    padded[0]++;upload();
    glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
    // A partial write invalidates the snapshot. A one-off fallback read must
    // preserve the game's pack state and obtain the current pixels.
    td::changed();
    glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1,1,GL_BGRA,GL_UNSIGNED_BYTE,page.data());
    assert(!td::hd_last.count(source)&&!td::hd_known.count(source));
    glPixelStorei(GL_PACK_SKIP_ROWS,3);glPixelStorei(GL_PACK_SKIP_PIXELS,2);
    {td::FilterPass pass;assert(pass.skip);}
    GLint rows=0,pixels=0;
    glGetIntegerv(GL_PACK_SKIP_ROWS,&rows);glGetIntegerv(GL_PACK_SKIP_PIXELS,&pixels);
    assert(rows==3&&pixels==2&&td::hd_readbacks==before+1&&td::hd_known.at(source)==&info);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    upload();
    td::hd_known.clear();td::hd_seen.clear();
    const unsigned analysed=td::hd_analysed;
    upload();
    assert(td::hd_analysed==analysed+1&&td::hd_known.at(source)->content==td::hd_content(padded.data(),256*4));
    padded[256*256*4-1]^=1;upload();
    assert(td::hd_last.at(source).bytes->back()==padded[256*256*4-1]);
    assert(td::hd_last.at(source).content==td::hd_content(padded.data(),256*4));
    // Force hint collisions and wrap the ring with an outstanding snapshot.
    for(int i=0;i<21;++i){
        padded[127*1024+11]=BYTE(i);upload();
        assert(!memcmp(td::hd_last.at(source).bytes->data(),padded.data(),256*256*4));
    }
    assert(*saved==page);
    pUseProgram(0);pBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    assert(glGetError()==GL_NO_ERROR);
}
static void run(int round){
    assert(!td::hd_refresh_fbo&&!td::hd_scratch&&!td::hd_levels&&!bg::page_fbo&&!bg::difference&&!bg::active);
    assert(td::hd_pairs.empty()&&td::hd_last.empty()&&td::hd_targets.empty()&&bg::sharps.empty());
    // Allocate unrelated resources in a different order so stale names can collide.
    const int padding=round*8;
    GLuint names[20]{},handles[20]{};
    glGenTextures(padding+2,names);pGenFramebuffers(padding+1,handles);
    for(int i=0;i<padding;++i){
        const BYTE marker[4]={77,77,77,255};texture(names[i],1,marker);
        pBindFramebuffer(GL_DRAW_FRAMEBUFFER,handles[i]);
        pFramebufferTexture2D(GL_DRAW_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,names[i],0);
    }
    pBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
    const GLuint source=names[padding],target=names[padding+1];
    const BYTE colour=BYTE(40+round);
    auto page=std::make_shared<std::vector<BYTE>>(256*256*4,colour);
    for(size_t i=3;i<page->size();i+=4)(*page)[i]=255;
    texture(source,256,page->data());
    hd_pack_installed=true;display_settings.hd_backgrounds=true;
    static bg::Field field{};
    bg::state=1;bg::field=&field;bg::field_now=7;bg::groups.resize(1);bg::slots.assign(256,0xffffffffu);
    bg::known[source]={7,0,0,0};bg::wanted.push_back(source);
    bg::frame(7);assert(bg::page_fbo&&bg::difference&&bg::sharps.at(source).built);
    check(bg::sharps.at(source).texture,td::HD,colour);

    // Turning textures off re-filters the original 256px page through the scratch texture.
    texture(target,td::HD);
    td::hd_state=0;td::hd_flip=0;td::hd_filter_program=copy_shader();
    td::hd_pairs[target]={GLint(source),page,{}};
    td::hd_targets[target]={td::HD,td::HD,512,512,GL_RGBA8,1};
    td::hd_again_pages();assert(td::hd_refresh_fbo&&td::hd_scratch&&td::hd_targets.empty());
    check(td::hd_scratch,256,colour);check(target,512,colour);
    pages(handles[padding],source,target,*page);
    for(int i=0;i<padding;++i){
        check(names[i],1,77);pBindFramebuffer(GL_DRAW_FRAMEBUFFER,handles[i]);
        assert(pCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    }
}
int main(){
    HWND window=CreateWindowA("STATIC","HD reset",WS_POPUP,0,0,128,128,nullptr,nullptr,GetModuleHandleA(nullptr),nullptr);
    HDC drawable=GetDC(window);
    PIXELFORMATDESCRIPTOR fmt{sizeof(fmt),1,PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER,PFD_TYPE_RGBA,32};
    assert(SetPixelFormat(drawable,ChoosePixelFormat(drawable,&fmt),&fmt));
    for(int round=0;round<3;++round){
        HGLRC rc=wglCreateContext(drawable);assert(rc&&wglMakeCurrent(drawable,rc)&&initialize_gl());
        run(round);
        assert(wglMakeCurrent(nullptr,nullptr)&&delete_context_hook(rc)&&!loaded);
    }
    ReleaseDC(window,drawable);DestroyWindow(window);
    puts("HD background and texture refresh verified across three different GL contexts.");
}
